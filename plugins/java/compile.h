// MIT License, see LICENSE
// Java source in, one C++ file out.
#pragma once
#include <cmath>
#include "program.h"
#include "runtime.h"

namespace JavaAot {

inline const char library_text[] = {
#embed "library.java"
    , 0};

struct Library {
    std::unordered_map<string, string> files, patches;
    Library() {
        string t = library_text;
        for (size_t at = t.find("//// "); at != string::npos;) {
            size_t e = t.find('\n', at), n = t.find("\n//// ", e);
            string name = t.substr(at + 5, e - at - 5);
            string text = t.substr(e + 1, (n == string::npos ? t.size() : n + 1) - e - 1);
            if (name.starts_with("patch ")) patches[name.substr(6)] = text;
            else files[name] = text;
            at = n == string::npos ? n : n + 1;
        }
    }
};

struct Problem {
    string file, text;
    int pos, len, line;
};
struct Result {
    string code;
    vector<Problem> problems;  // why there is no code
    vector<string> read;  // the files it is made from
    size_t classes = 0, methods = 0;
};

// extra: directories with more source, OpenJDK's java.base among them, separated by ':'.
inline Result compile(const string& path, const string& text, const string& extra, bool arm64) {
    static const Library lib;
    Result r;
    Program* p = new Program;  // (the trees live as long as the compiler)
    Source* s = new Source;
    s->path = path, s->text = text, s->user = s->main = true;
    try {
        auto get = [](const std::unordered_map<string, string>& m, const string& k) { auto i = m.find(k); return i == m.end() ? nullptr : &i->second; };
        p->embedded = [&](const string& k) { return get(lib.files, k); };
        p->patch = [&](const string& k) { return get(lib.patches, k); };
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
        auto swap = [&](const char* a, const char* b, bool keep) {
            size_t x = r.code.find(a), y = r.code.find(b);
            string in = r.code.substr(x + strlen(a), y - x - strlen(a));
            r.code.replace(x, y - x, keep ? in : "");
        };
        if (!p->failures.empty()) throw p->failures[0];
        swap("#AR64#", "#X64#", arm64), swap("#X64#", "#END#", !arm64);
        r.code.erase(r.code.find("#END#"), 5);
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
    for (Source* q : p->sources) if (q->path[0] == '/' || q->user) r.read.push_back(q->path);
    return r;
}

}
