// MIT License, see ../../../LICENSE
// A libjvm.so without HotSpot. The java of any JDK loads it (java -XXaltjvm=DIR ...), and asks it for a virtual machine as it
// asks HotSpot. This one has no interpreter, and no code of OpenJDK's: it has ftlc compile the application, with all that it
// uses of OpenJDK's library, ahead of time to a library, which it keeps for the next start, and runs main in that. Classes
// that come later are compiled as they come, and are in the library from the next start on. Memory, threads and exceptions
// are those of the java plugin's runtime: see ../../../docs/plugins.md.
//
// In its directory are the compiler, ftlc-plugins, and if the JDK has no jmods, java.base.jmod.

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <dirent.h>
#include <unistd.h>
#include <algorithm>
#include <string>
#include <vector>

extern "C" void* dlopen(const char*, int);
extern "C" void* dlsym(void*, const char*);
extern "C" char* dlerror();
#define OUT extern "C" __attribute__((visibility("default")))

namespace {

using std::string;
using std::vector;

// ---- what the command line said

string class_path = ".", module_path, options;  // (-D options, one on each line)
string home, self_dir;
bool trace = false;
string learn_file;    // where the program notes classes that it did not have
int main_mode = 0;    // as the starter counts: 1 a class, 2 a jar, 3 a module

string real(const string& p) { char b[4096]; return realpath(p.c_str(), b) ? b : p; }
string dir_of(const string& p) { const size_t i = p.rfind('/'); return i == string::npos ? "." : p.substr(0, i); }
bool is_dir(const string& p) { struct stat st{}; return stat(p.c_str(), &st) == 0 && (st.st_mode & 0170000) == 0040000; }
bool is_file(const string& p) { struct stat st{}; return stat(p.c_str(), &st) == 0 && (st.st_mode & 0170000) == 0100000; }
string read_all(const string& p) {
    string s;
    const int f = open(p.c_str(), 0);
    if (f < 0) return s;
    struct stat st{};
    if (fstat(f, &st) == 0 && st.st_size > 0) s.reserve(size_t(st.st_size));
    char b[65536];
    for (ssize_t n; (n = read(f, b, sizeof b)) > 0;) s.append(b, size_t(n));
    close(f);
    return s;
}
vector<string> split(const string& s, char c) {
    vector<string> v;
    for (size_t i = 0; i <= s.size();) { const size_t e = std::min(s.find(c, i), s.size()); if (e > i) v.push_back(s.substr(i, e - i)); i = e + 1; }
    return v;
}
vector<string> names_in(const string& d) {
    vector<string> v;
    if (DIR* p = opendir(d.c_str())) { while (dirent* e = readdir(p)) if (e->d_name[0] != '.') v.push_back(e->d_name); closedir(p); }
    std::sort(v.begin(), v.end());
    return v;
}
// The entries of a class path: the starter has already put jars in the place of "dir/*".
vector<string> entries(const string& path, bool modules) {
    vector<string> v;
    for (const string& e : split(path, ':')) {
        if (!modules || !is_dir(e) || is_file(e + "/module-info.class")) { v.push_back(real(e)); continue; }
        for (const string& n : names_in(e)) v.push_back(real(e + "/" + n));
    }
    return v;
}

// ---- the program, as a library

struct Hash {
    uint64_t h = 0xcbf29ce484222325;
    void add(const string& s) { for (unsigned char c : s) h = (h ^ c) * 0x100000001b3; h = (h ^ 255) * 0x100000001b3; }
    void file(const string& p) { struct stat st{}; if (stat(p.c_str(), &st) == 0) add(p + " " + std::to_string(st.st_size) + " " + std::to_string(st.st_mtim.tv_sec) + "." + std::to_string(st.st_mtim.tv_nsec)); }
    void tree(const string& p, int deep = 0) {
        if (!is_dir(p)) return file(p);
        if (deep > 40) return;
        for (const string& n : names_in(p))
            if (const string q = p + "/" + n; is_dir(q)) tree(q, deep + 1);
            else if (n.ends_with(".class") || n.ends_with(".java")) file(q);
    }
    string text() const { char b[20]; snprintf(b, sizeof b, "%016llx", (unsigned long long)h); return b; }
};
string cache_dir() {
    string d;
    if (const char* e = getenv("FTLC_JVM_CACHE")) d = e;
    else { const char* x = getenv("XDG_CACHE_HOME"); const char* h = getenv("HOME"); d = x ? string(x) : string(h ? h : "/tmp") + "/.cache"; mkdir(d.c_str(), 0700); d += "/ftlc-jvm"; }
    mkdir(d.c_str(), 0700);
    return d;
}
bool say(const string& s) { fprintf(stderr, "ftlc-jvm: %s\n", s.c_str()); fflush(stderr); return false; }

// Where the class is: a class file, a jar that has it, or a source
bool find_main(const string& name, const vector<string>& path, string& input) {
    string rel = name;
    std::replace(rel.begin(), rel.end(), '.', '/');
    for (const string& e : path) {
        if (is_dir(e)) { for (const char* end : {".class", ".java"}) if (is_file(e + "/" + rel + end)) { input = e + "/" + rel + end; return true; } continue; }
        if (read_all(e).contains(rel + ".class")) { input = e; return true; }
    }
    return false;
}

typedef int (*Main)(int, char**);

// The program that begins at that class: from the cache, or compiled now
Main program(const string& what, const string& input, const vector<string>& path) {
    const string cache = cache_dir(), tool = getenv("FTLC_JAVA_COMPILER") ? getenv("FTLC_JAVA_COMPILER") : self_dir + "/ftlc-plugins";
    string java_base = home + "/jmods/java.base.jmod";
    if (!is_file(java_base)) java_base = self_dir + "/java.base.jmod";
    if (!is_file(java_base)) return say("there is neither " + home + "/jmods nor " + java_base), nullptr;
    if (!is_file(tool)) return say("there is no compiler: " + tool), nullptr;
    const char* const level = getenv("FTLC_JAVA_LEVEL") ? getenv("FTLC_JAVA_LEVEL") : "-O2";
    Hash key;
    key.add(what), key.add(input), key.add(level), key.file(tool), key.file(java_base), key.file(self_dir + "/libjvm.so");
    for (const string& e : path) key.tree(e);
    if (is_file(input)) key.file(input);
    // Classes that earlier runs have asked for by name
    const string names = cache + "/" + key.text() + ".names", learned = read_all(names);
    vector<string> known = split(learned, '\n');
    std::sort(known.begin(), known.end());
    known.erase(std::unique(known.begin(), known.end()), known.end());
    std::erase_if(known, [&](const string& n) { string at; return !n.starts_with("java.") && !find_main(n.substr(0, n.find(' ')), path, at); });  // (some look for what is not there)
    for (const string& n : known) key.add(n);
    const string base = cache + "/" + key.text(), so = base + ".so";
    if (!is_file(so)) {
        say("compiling " + what + (known.empty() ? "" : " with " + std::to_string(known.size()) + " classes that it loads by name") + ", once");
        const string mine = base + "." + std::to_string(getpid()), log = mine + ".log", list = mine + ".java";
        string all;
        for (const string& e : path) all += e + ":";
        all += java_base;
        string hints = input.ends_with(".jar") && main_mode == 2 ? "" : "//// reflect " + what + "\n";
        for (const string& n : known) hints += "//// reflect " + n + "\n";
        if (const int f = open(list.c_str(), 01101, 0600); f >= 0) { (void)!write(f, hints.data(), hints.size()); close(f); }
        fflush(stdout);
        const pid_t pid = fork();
        if (!pid) {
            const int f = open(log.c_str(), 01101, 0600);
            dup2(f, 1), dup2(f, 2);
            unsetenv("LD_PRELOAD");
            setenv("FTLC_JAVA_PATH", all.c_str(), 1), setenv("FTLC_JAVA_SHARED", "1", 1), setenv("FTLC_JAVA_OPEN", "1", 1);
            string libraries = list;
            if (const char* more = getenv("FTLC_JAVA_LIBRARY")) libraries = string(more) + ":" + libraries;
            setenv("FTLC_JAVA_LIBRARY", libraries.c_str(), 1);
            if (input.ends_with(".jar") && main_mode != 2) setenv("FTLC_JAVA_MAIN", what.c_str(), 1);
            const string name = "-Wl,-soname," + key.text() + ".so", to = mine + ".so";
            const char* argv[] = {tool.c_str(), level, "-w", "-shared", name.c_str(), input.c_str(), "-o", to.c_str(), nullptr};
            execv(argv[0], (char* const*)argv);
            dprintf(2, "%s cannot be started\n", argv[0]);
            _exit(127);
        }
        int st = -1;
        while (waitpid(pid, &st, 0) < 0 && errno == 4) {}
        const string said = read_all(log);
        unlink(log.c_str()), unlink(list.c_str());
        if (st != 0 || rename((mine + ".so").c_str(), so.c_str()) != 0) {
            unlink((mine + ".so").c_str());
            return say(what + " could not be compiled:\n" + said.substr(0, 4000)), nullptr;
        }
    }
    setenv("FTLC_JAVA_COMPILER", tool.c_str(), 1);
    setenv("FTLC_JAVA_LEARN", names.c_str(), 1), learn_file = names;
    string cp;
    for (const string& e : path) cp += (cp.empty() ? "" : ":") + e;
    options += "-Djava.class.path=" + cp + "\n-Djava.home=" + home + "\n";
    setenv("JAVA_OPTIONS", options.c_str(), 1);
    void* const lib = dlopen(so.c_str(), 2);
    if (!lib) return say(dlerror()), nullptr;
    void* const f = dlsym(lib, "ftlc_java_main");
    if (!f) return say(so + " has no main"), nullptr;
    if (trace) say("running " + so);
    return (Main)f;
}

// ---- what the starter needs of the JNI before main: strings, an array of them, and a helper class with four methods

struct Thing { enum Kind { Class, Text, Bytes, Array, Method, Field } kind; string s; vector<Thing*> items; };
Thing* made(Thing::Kind k, const string& s) { return new Thing{k, s, {}}; }
Thing* const no_problem = nullptr;
Thing* problem = nullptr;  // an exception
string main_what;

Thing* raise(const string& s) { say(s); problem = made(Thing::Text, s); return nullptr; }

void run_main(Thing* args) {
    vector<string> a;
    for (Thing* t : args ? args->items : vector<Thing*>()) a.push_back(t ? t->s : "");
    string what = main_what, input;
    vector<string> path = entries(class_path, false), modules = entries(module_path, true);
    path.insert(path.end(), modules.begin(), modules.end());
    if (what.contains("SourceLauncher")) {  // java Main.java
        if (a.empty()) { raise("which source?"); return; }
        input = real(a[0]), what = a[0], a.erase(a.begin());
    } else if (main_mode == 2) {  // java -jar
        input = real(what), what = "";
        if (path.empty() || path[0] != input) path.insert(path.begin(), input);
    } else {
        if (const size_t i = what.find('/'); i != string::npos && main_mode == 3) what = what.substr(i + 1);
        else std::replace(what.begin(), what.end(), '/', '.');
        if (!find_main(what, path, input)) { raise("Error: Could not find or load main class " + what); return; }
    }
    const Main m = program(what.empty() ? input : what, input, path);
    if (!m) { problem = made(Thing::Text, "no program"); return; }
    vector<char*> argv = {(char*)"java"};
    for (string& s : a) argv.push_back((char*)s.c_str());
    argv.push_back(nullptr);
    struct stat before{}, after{};
    stat(learn_file.c_str(), &before);
    const int rc = m(int(argv.size()) - 1, argv.data());
    if (stat(learn_file.c_str(), &after) == 0 && after.st_size != before.st_size && rc) say("it asked for classes by name that it did not have: they are there when it is started again");
    if (rc) problem = made(Thing::Text, "main ended by an exception");
}
Thing* call(Thing* m, va_list ap) {
    if (m->s == "makePlatformString") { (void)va_arg(ap, int); Thing* b = va_arg(ap, Thing*); return made(Thing::Text, b->s); }
    if (m->s == "checkAndLoadMain") {
        (void)va_arg(ap, int);
        main_mode = va_arg(ap, int);
        main_what = va_arg(ap, Thing*)->s;
        return made(Thing::Class, main_what);
    }
    if (m->s == "getApplicationClass") return made(Thing::Class, main_what);
    if (m->s == "main") { run_main(va_arg(ap, Thing*)); return nullptr; }
    if (m->s == "print" || m->s == "println") {
        FILE* const to = va_arg(ap, int) ? stderr : stdout;
        fprintf(to, "ftlc-jvm, for OpenJDK 25: compiles applications by FTLC, and has a collector of its own\nthe JDK is %s\n", home.c_str());
        fflush(to);
        return nullptr;
    }
    return raise("ftlc-jvm does not have " + m->s + " of the starter");
}

int32_t GetVersion(void*) { return 0x00180000; }
Thing* FindClass(void*, const char* n) { return made(Thing::Class, n); }
Thing* Occurred(void*) { return problem; }
void Describe(void*) {}
void Clear(void*) { problem = nullptr; }
uint8_t Check(void*) { return problem != nullptr; }
Thing* Same(void*, Thing* t) { return t; }
void Drop(void*, Thing*) {}
int32_t Room(void*, int32_t) { return 0; }
Thing* GetMethod(void*, Thing*, const char* n, const char*) { return made(Thing::Method, n); }
Thing* GetField(void*, Thing*, const char* n, const char*) { return made(Thing::Field, n); }
uint8_t GetBoolean(void*, Thing*, Thing* f) { return f->s == "isStaticMain"; }  // (the program knows itself how main is to be called)
Thing* CallObject(void*, Thing*, Thing* m, ...) { va_list ap; va_start(ap, m); Thing* r = call(m, ap); va_end(ap); return r; }
void CallVoid(void*, Thing*, Thing* m, ...) { va_list ap; va_start(ap, m); call(m, ap); va_end(ap); }
Thing* NewText(void*, const char* s) { return made(Thing::Text, s); }
Thing* NewArray(void*, int32_t n, Thing*, Thing* v) { Thing* a = made(Thing::Array, ""); a->items.assign(size_t(n), v); return a; }
void SetItem(void*, Thing* a, int32_t i, Thing* v) { a->items[size_t(i)] = v; }
Thing* NewBytes(void*, int32_t n) { return made(Thing::Bytes, string(size_t(n), 0)); }
void SetBytes(void*, Thing* b, int32_t at, int32_t n, const char* p) { memcpy(b->s.data() + at, p, size_t(n)); }
void Missing() { say("only the java starter can use this virtual machine so far: what it was asked for is not here"); _exit(1); }

void* env_table[240];
void* env = env_table;
void* vm_table[8];
void* vm = vm_table;
bool created = false;

int32_t Destroy(void*) { return 0; }
int32_t Attach(void*, void** e, void*) { *e = &env; return 0; }
int32_t Detach(void*) { return 0; }
int32_t GetEnv(void*, void** e, int32_t) { *e = &env; return 0; }
void GetVM(void*, void** v) { *v = &vm; }

struct Option { const char* text; [[maybe_unused]] void* more; };
struct InitArgs { [[maybe_unused]] int32_t version; int32_t n; Option* options; [[maybe_unused]] uint8_t ignore; };

void option(const string& s) {
    auto value = [&](const char* k) { return s.substr(strlen(k)); };
    if (s.starts_with("-Djava.class.path=")) class_path = value("-Djava.class.path=");
    else if (s.starts_with("-Djdk.module.path=")) module_path = value("-Djdk.module.path=");
    else if (s.starts_with("-Djdk.module.")) {}
    else if (s.starts_with("-D")) options += s + "\n";
    else if (s.starts_with("-Xmx")) {
        char* end = nullptr;
        double n = strtod(s.c_str() + 4, &end);
        n *= *end == 'g' || *end == 'G' ? 1024 : *end == 'm' || *end == 'M' ? 1 : *end == 'k' || *end == 'K' ? 1.0 / 1024 : 1.0 / (1 << 20);
        setenv("JAVA_MAX_HEAP_MB", std::to_string(std::max(1, int(n))).c_str(), 1);
    } else if (s.starts_with("-Xlog") || s.starts_with("-verbose")) trace = true;
    else if (s.starts_with("-agent") || s.starts_with("-javaagent")) say("there are no agents here: " + s);
}

}

OUT int32_t JNI_GetDefaultJavaVMInitArgs(InitArgs*) { return 0; }
OUT int32_t JNI_GetCreatedJavaVMs(void** v, int32_t n, int32_t* there) { if (there) *there = created; if (created && n > 0) v[0] = &vm; return 0; }
OUT int32_t JNI_CreateJavaVM(void** v, void** e, InitArgs* args) {
    if (created) return -5;
    created = true;
    for (int i = 0; i < args->n; ++i) option(args->options[i].text);
    string maps = read_all("/proc/self/maps");
    if (const size_t i = maps.find("/libjvm.so"); i != string::npos) { const size_t b = maps.rfind(' ', i) + 1; self_dir = maps.substr(b, i - b); }
    char exe[4096];
    const ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    home = dir_of(dir_of(string(exe, size_t(std::max(ssize_t(0), n)))));
    for (void*& p : env_table) p = (void*)Missing;
    auto put = [](int i, auto f) { env_table[i] = (void*)f; };
    put(4, GetVersion), put(6, FindClass), put(15, Occurred), put(16, Describe), put(17, Clear), put(21, Same), put(22, Drop), put(23, Drop), put(25, Same), put(26, Room);
    put(33, GetMethod), put(61, CallVoid), put(113, GetMethod), put(114, CallObject), put(141, CallVoid), put(144, GetField), put(146, GetBoolean);
    put(167, NewText), put(172, NewArray), put(174, SetItem), put(176, NewBytes), put(208, SetBytes), put(219, GetVM), put(228, Check);
    vm_table[3] = (void*)Destroy, vm_table[4] = (void*)Attach, vm_table[5] = (void*)Detach, vm_table[6] = (void*)GetEnv, vm_table[7] = (void*)Attach;
    *v = &vm, *e = &env;
    return 0;
}
OUT void* JVM_FindClassFromBootLoader(void* e, const char* n) { return FindClass(e, n); }
