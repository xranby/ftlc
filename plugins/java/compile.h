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
    const bool wasm = arch == "wasm";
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
    s->path = path, s->text = text, s->user = s->main = true;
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
        {
            Parser pre(s);  // (only for the package)
            int q = pre.skip_annotation(0);
            if (pre.t[q].s == "package")
                for (size_t k = size_t(q) + 1; pre.t[k].k != Tok::End && pre.t[k].s != ";"; ++k)
                    if (pre.t[k].s != ".") { string& root = p->roots[0]; size_t c = root.rfind('/'); root = c == string::npos ? "." : root.substr(0, c); }
        }
        namespace fs = std::filesystem;
        for (const Library& l : libs) {
            for (const vector<string>& w : l.reflect) {
                const vector<string> ms(w.begin() + 1, w.end());
                if (!w[0].ends_with("*")) { p->mirrors.push_back({w[0], ms}); continue; }
                const string head = w[0].substr(0, w[0].size() - 1), pkg = head.substr(0, head.rfind('.')), start = head.substr(head.rfind('.') + 1);
                string dir = pkg;
                std::replace(dir.begin(), dir.end(), '.', '/');
                std::set<string> names;
                for (const string& root : p->roots) {
                    std::error_code ec;
                    for (const auto& f : fs::directory_iterator(root + "/" + dir, ec))
                        if (string n = f.path().filename().string(); n.ends_with(".java") && n.starts_with(start)) names.insert(n.substr(0, n.size() - 5));
                }
                for (const string& n : names) p->mirrors.push_back({pkg + "." + n, ms});
            }
            for (const vector<string>& w : l.resource)
                for (const string& root : p->roots) {
                    std::error_code ec;
                    auto one = [&](const fs::path& f) {
                        string n = f.string().substr(root.size() + 1), bytes;
                        if (n.ends_with(".java") || std::any_of(p->resources.begin(), p->resources.end(), [&](auto& q) { return q.first == n; })) return;
                        if (World::read(f.string(), bytes)) p->resources.push_back({n, bytes}), r.read.push_back(f.string());
                    };
                    const string at = root + "/" + w[0];
                    if (fs::is_regular_file(at, ec)) one(at);
                    else if (fs::is_directory(at, ec)) for (const auto& f : fs::recursive_directory_iterator(at, ec)) if (f.is_regular_file(ec)) one(f.path());
                }
        }
        p->start();
        Cls* c = p->load(s);
        if (!c) fail(s, 0, "this file has no class");
        for (Cls* k = c;;) {  // (the class with main, if the first has none)
            if (!p->methods(k, "main").empty()) { c = k; break; }
            bool found = false;
            for (auto& [n, q] : p->all) if (q->src == s && !q->outer && !p->methods(q, "main").empty()) c = q, found = true;
            (void)found;
            break;
        }
        r.code = p->build(c);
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
            if (r.code[x + 1] == 'I') on.push_back(r.code.compare(x + 4, n - x - 4, arch) == 0);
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
    for (Source* q : p->sources) if (q->path[0] == '/' || q->user) r.read.push_back(q->path);
    return r;
}

}
