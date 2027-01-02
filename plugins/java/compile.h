// MIT License, see LICENSE
// Java source in, one C++ file out.
#pragma once
#include <cmath>
#include <filesystem>
#include "program.h"
#include "runtime.h"

namespace JavaAot {

inline const char library_text[] = {
#embed "library.java"
    , 0};

// Classes of ours, in one file, each after a line with its path: "//// java/lang/Object". "//// patch PATH" has members that
// take the place of those in the class of that name. And what a program cannot see by itself:
//   //// reflect CLASS [METHOD|<init>]...   a class, or a package with .*, that is found by its name at run time
//   //// resource PREFIX                    files for getResource, from the directories with source
//   //// blocking CLASS METHOD...           native methods that take time: other threads run meanwhile
struct Library {
    std::unordered_map<string, string> files, patches;
    vector<vector<string>> reflect, resource, blocking;
    explicit Library(const string& t) {
        for (size_t at = t.starts_with("//// ") ? 0 : t.find("\n//// ") + 1; at != string::npos && at < t.size();) {
            const size_t e = std::min(t.find('\n', at), t.size()), n = t.find("\n//// ", e - 1);
            vector<string> w;
            std::stringstream ss(t.substr(at + 5, e - at - 5));
            for (string x; ss >> x;) w.push_back(x);
            string text = e < t.size() ? t.substr(e + 1, n == string::npos ? n : n > e ? n - e : 0) : "";
            if (w.size() > 1 && w[0] != "patch") (w[0] == "reflect" ? reflect : w[0] == "resource" ? resource : blocking).push_back({w.begin() + 1, w.end()});
            else if (w.size() > 1) patches[w[1]] += text;
            else if (!w.empty()) files[w[0]] = text;
            at = n == string::npos ? n : n + 1;
        }
    }
};

struct Problem {
    string file, text;
    int pos, len, line;
};
struct Result {
    string code;                                // with #RESOURCES# where they go
    vector<std::pair<string, string>> resources;
    vector<string> skips;                       // library methods that could not be compiled
    vector<Problem> problems;  // why there is no code
    vector<string> read;  // the files it is made from
    size_t classes = 0, methods = 0;
};

// extra: directories with more source, OpenJDK's java.base among them, separated by ':'.
inline Result compile(const string& path, const string& text, const string& extra, const string& libraries, const string& natives, const string& arch) {
    const bool wasm = arch == "wasm", module = path.ends_with(".javamodule");
    if (module && libraries.empty())  // (the same library as the program had)
        if (const size_t i = text.find("\nB "); i != string::npos && text[i + 3] != '\n') return compile(path, text, extra, text.substr(i + 3, text.find('\n', i + 1) - i - 3), natives, arch);
    static const Library own{string(library_text)};
    vector<Library> libs;
    vector<string> lib_files;
    for (size_t i = 0; i < libraries.size();) {
        const size_t e = std::min(libraries.find(':', i), libraries.size());
        string t;
        if (World::read(libraries.substr(i, e - i), t)) libs.emplace_back(t), lib_files.push_back(libraries.substr(i, e - i));
        i = e + 1;
    }
    libs.push_back(own);
    Result r;
    Program* p = new Program;  // (the trees live as long as the compiler)
    Source* s = new Source;
    const bool jar = Archive::is(path), bin = jar || module || path.ends_with(".class");
    s->path = path, s->text = bin ? "" : text, s->user = s->main = true;
    try {
        auto get = [](const std::unordered_map<string, string>& m, const string& k) { auto i = m.find(k); return i == m.end() ? nullptr : &i->second; };
        p->embedded = [&](const string& k) -> const string* { for (const Library& l : libs) if (auto* q = get(l.files, k)) return q; return nullptr; };
        p->patch = [&](const string& k) -> const string* { for (const Library& l : libs) if (auto* q = get(l.patches, k)) return q; return nullptr; };
        p->strict = getenv("FTLC_JAVA_STRICT") != nullptr;
        p->wasm = wasm, p->allocates = wasm ? unsigned(WH) : 0u;
        for (size_t i = 0; i < natives.size();) {  // what the C and C++ files beside it define
            const size_t e = std::min(natives.find(':', i), natives.size());
            string t;
            if (World::read(natives.substr(i, e - i), t))
                for (size_t k = t.find("Java_"); k != string::npos;) { size_t q = k; while (q < t.size() && (isalnum((unsigned char)t[q]) || t[q] == '_')) ++q; p->natives.insert(t.substr(k, q - k)); k = t.find("Java_", q); }
            i = e + 1;
        }
        // A jar may say itself what it finds by name, and have classes for this.
        for (size_t i = 0; i < extra.size();) {
            const size_t e = std::min(extra.find(':', i), extra.size());
            if (string q = extra.substr(i, e - i), t; Archive::is(q) && p->fetch(q, "META-INF/ftlc/library.java", t)) libs.insert(libs.end() - 1, Library(t));
            i = e + 1;
        }
        for (const Library& l : libs)
            for (const vector<string>& w : l.blocking) for (size_t i = 1; i < w.size(); ++i) p->blocking.insert({w[0], w[i]});
        p->at_src = s;
        // The root of the program's own classes, from its package.
        size_t d = path.rfind('/');
        p->roots = {d == string::npos ? "." : path.substr(0, d)};
        for (size_t i = 0; i <= extra.size();) {
            size_t e = std::min(extra.find(':', i), extra.size());
            if (e > i) p->roots.push_back(extra.substr(i, e - i));
            i = e + 1;
        }
        string main_class;  // of a jar or a class file: a/b/C
        p->open = !wasm && !module && getenv("FTLC_JAVA_OPEN");
        p->shared = !wasm && !module && getenv("FTLC_JAVA_SHARED");
        if (module) {
            p->roots = {"/-"};
            std::stringstream ls(text);
            for (string l; std::getline(ls, l);) {
                if (l.starts_with("L ")) main_class = l.substr(2);
                if (l.starts_with("P ")) for (size_t a = 2; a < l.size();) { const size_t e = std::min(l.find(':', a), l.size()); if (e > a) p->roots.push_back(l.substr(a, e - a)); a = e + 1; }
            }
        } else if (jar) {
            p->roots[0] = path;
            string m;
            p->fetch(path, "META-INF/MANIFEST.MF", m);
            for (const char* fold : {"\r\n ", "\n "}) for (size_t k; (k = m.find(fold)) != string::npos;) m.erase(k, strlen(fold));
            auto entry = [&](const string& k) { size_t i = ("\n" + m).find("\n" + k + ": "); if (i == string::npos) return string(); i += k.size() + 2; string v = m.substr(i, m.find_first_of("\r\n", i) - i); while (v.ends_with(" ")) v.pop_back(); return v; };
            main_class = entry("Main-Class");
            std::stringstream more(entry("Class-Path"));  // (jars beside it)
            for (string x; more >> x;) if (x.find(':') == string::npos) p->roots.push_back((d == string::npos ? "" : path.substr(0, d + 1)) + x);
            if (const char* e = getenv("FTLC_JAVA_MAIN")) main_class = e;
            if (const size_t i = main_class.find('/'); i != string::npos && main_class.find('.', i) != string::npos) main_class = main_class.substr(i + 1);  // module/package.Class
            if (string t; main_class.empty() && p->fetch(path, "module-info.class", t)) { Module q; if (Module::from_class(t, s, q)) main_class = q.main; }
            if (main_class.empty()) fail(s, 0, "this jar does not say which class has main: FTLC_JAVA_MAIN can name it");
            std::replace(main_class.begin(), main_class.end(), '.', '/');
            for (const auto& [n, e] : p->archives[path]->entries)
                if (string bytes; !n.ends_with(".class") && !n.ends_with(".java") && !n.starts_with("META-INF/MANIFEST") && p->fetch(path, n, bytes)) p->resources.push_back({n, bytes});
            std::sort(p->resources.begin(), p->resources.end());
        } else if (bin) {
            main_class = ClassReader::name_of(text, s);
            for (char x : main_class) if (x == '/') { string& root = p->roots[0]; size_t c = root.rfind('/'); root = c == string::npos ? "." : root.substr(0, c); }
        } else {
            Parser pre(s);  // (only for the package)
            int q = pre.skip_annotation(0);
            if (pre.t[q].s == "package")
                for (size_t k = size_t(q) + 1; pre.t[k].k != Tok::End && pre.t[k].s != ";"; ++k)
                    if (pre.t[k].s != ".") { string& root = p->roots[0]; size_t c = root.rfind('/'); root = c == string::npos ? "." : root.substr(0, c); }
        }
        namespace fs = std::filesystem;
        p->find_modules();
        if (auto m = p->module_at.find(p->roots[0]); m != p->module_at.end()) {
            s->mod = p->main_module = m->second;
            p->resolve_modules(p->main_module, "");
        }
        p->bind_services();
        if (p->open) {  // where the classes are, for when others come
            std::error_code ec;
            p->state_head = {"B " + libraries};
            // "all": the program has the compiler and the library's archives in itself
            if (string(getenv("FTLC_JAVA_OPEN")) == "all") {
                string b;
                if (World::read("/proc/self/exe", b)) p->resources.push_back({"META-INF/ftlc/compiler", b});
                int n = 0;
                vector<string> rest;
                for (const string& q : p->roots) if (Archive::is(q) && World::read(q, b)) p->resources.push_back({"META-INF/ftlc/path/" + std::to_string(n++) + "-" + q.substr(q.rfind('/') + 1), b}); else rest.push_back(q);
                for (const string& q : rest) if (!q.empty()) p->state_head.push_back("P " + fs::absolute(q, ec).string());
            } else
            for (const string& q : p->roots) if (!q.empty()) p->state_head.push_back("P " + fs::absolute(q, ec).string());
        }
        for (const Library& l : libs) {
            for (const vector<string>& w : l.reflect) {
                const vector<string> ms(w.begin() + 1, w.end());
                if (!w[0].ends_with("*")) { p->mirrors.push_back({w[0], ms}); continue; }
                const string head = w[0].substr(0, w[0].size() - 1), pkg = head.substr(0, head.rfind('.')), start = head.substr(head.rfind('.') + 1);
                string dir = pkg;
                std::replace(dir.begin(), dir.end(), '.', '/');
                std::set<string> names;
                auto one = [&](const string& n) {
                    const size_t dot = n.rfind('.');
                    if (n.starts_with(start) && dot != string::npos && (n.ends_with(".java") || (n.ends_with(".class") && n.find('$') == string::npos))) names.insert(n.substr(0, dot));
                };
                for (const string& root : p->roots) {
                    std::error_code ec;
                    if (Archive::is(root)) {
                        string t;
                        p->fetch(root, "", t);
                        for (const auto& [n, e] : p->archives[root]->entries) if (n.starts_with(dir + "/") && n.find('/', dir.size() + 1) == string::npos) one(n.substr(dir.size() + 1));
                    } else for (const auto& f : fs::directory_iterator(root + "/" + dir, ec)) one(f.path().filename().string());
                }
                for (const string& n : names) p->mirrors.push_back({pkg + "." + n, ms});
            }
            for (const vector<string>& w : l.resource)
                for (const string& root : p->roots) {
                    std::error_code ec;
                    if (Archive::is(root)) {
                        string t;
                        p->fetch(root, "", t);
                        for (const auto& [n, e] : p->archives[root]->entries)
                            if ((n == w[0] || n.starts_with(w[0] + "/")) && !n.ends_with(".java") && !n.ends_with(".class") && std::none_of(p->resources.begin(), p->resources.end(), [&](auto& q) { return q.first == n; }) && p->fetch(root, n, t))
                                p->resources.push_back({n, t});
                        continue;
                    }
                    auto one = [&](const fs::path& f) {
                        string n = f.string().substr(root.size() + 1), bytes;
                        if (n.ends_with(".java") || n.ends_with(".class") || std::any_of(p->resources.begin(), p->resources.end(), [&](auto& q) { return q.first == n; })) return;
                        if (World::read(f.string(), bytes)) p->resources.push_back({n, bytes}), r.read.push_back(f.string());
                    };
                    const string at = root + "/" + w[0];
                    if (fs::is_regular_file(at, ec)) one(at);
                    else if (fs::is_directory(at, ec)) for (const auto& f : fs::recursive_directory_iterator(at, ec)) if (f.is_regular_file(ec)) one(f.path());
                }
        }
        p->start();
        if (module) r.code = p->build_module(text, main_class);
        else {
        Cls* c = bin ? p->binary(main_class) : p->load(s);
        if (!c) fail(s, 0, bin ? "the class " + main_class + " is not found" : "this file has no class");
        for (Cls* k = c;;) {  // (the class with main, if the first has none)
            if (!p->methods(k, "main").empty()) { c = k; break; }
            bool found = false;
            for (auto& [n, q] : p->all) if (q->src == (bin ? c->src : s) && !q->outer && !p->methods(q, "main").empty()) c = q, found = true;
            (void)found;
            break;
        }
        r.code = p->build(c);
        }
        if (!module) p->tell_modules();
        r.classes = p->used_list.size(), r.methods = p->reached_list.size();
        if (!p->failures.empty()) throw p->failures[0];
        // "#IF name#", "#ELSE#", "#END#": for one processor or system.
        string o;
        vector<bool> on;
        auto wanted = [&] { return std::all_of(on.begin(), on.end(), [](bool v) { return v; }); };
        for (size_t at = 0;;) {
            size_t x = at;
            while ((x = r.code.find('#', x)) != string::npos && r.code.compare(x, 4, "#IF ") != 0 && r.code.compare(x, 6, "#ELSE#") != 0 && r.code.compare(x, 5, "#END#") != 0) ++x;
            if (wanted()) o += r.code.substr(at, x == string::npos ? x : x - at);
            if (x == string::npos) break;
            const size_t n = r.code.find('#', x + 1);
            if (r.code[x + 1] == 'I') on.push_back(r.code.compare(x + 4, n - x - 4, arch) == 0 || (p->open && r.code.compare(x + 4, n - x - 4, "open") == 0));
            else if (r.code[x + 2] == 'L') on.back() = !on.back();
            else on.pop_back();
            at = n + 1;
        }
        r.code = std::move(o);
    } catch (const Failure& f) {
        string t = f.text;
        if (f.src && !f.src->user && p->at_meth && t.find("(called by") == string::npos)
            t += " (in " + p->at_meth->cls->simple + "." + p->at_meth->name + ", called by " + p->reached_by(p->at_meth) + ")";
        p->failures.push_back({f.src, f.pos, t});
    }
    for (const Failure& f : p->failures) {
        Problem q{f.src ? f.src->path : path, f.text, f.pos, 1, 1};
        if (f.src) {
            const string& t2 = f.src->text;
            for (int i = 0; i < f.pos && i < int(t2.size()); ++i) q.line += t2[i] == '\n';
            while (f.pos + q.len < int(t2.size()) && Lexer::id_start(t2[f.pos]) && (Lexer::id_start(t2[f.pos + q.len]) || isdigit((unsigned char)t2[f.pos + q.len]))) ++q.len;
        }
        if (std::none_of(r.problems.begin(), r.problems.end(), [&](const Problem& o) { return o.pos == q.pos && o.file == q.file; })) r.problems.push_back(q);
    }
    r.resources = std::move(p->resources), r.skips = p->skips;
    r.read.insert(r.read.end(), lib_files.begin(), lib_files.end());
    for (auto& [n, a] : p->archives) if (n != path) r.read.push_back(n);
    for (Source* q : p->sources) if ((q->path[0] == '/' || q->user) && q->path.find(".jar") == string::npos && q->path.find(".zip:") == string::npos && q->path.find(".jmod") == string::npos) r.read.push_back(q->path);
    return r;
}

}
