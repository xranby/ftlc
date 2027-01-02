// MIT License, see LICENSE
// Java's modules: what module-info says, as source or as a class file, and which one a class is of.
#pragma once
#include "classfile.h"

namespace JavaAot {

struct Module {
    struct Needs { string name; bool transitive = false, optional = false; };
    struct Gives { string package; vector<string> to; };
    string name, version, root, main;
    bool open = false, resolved = false;
    vector<Needs> needs;
    vector<Gives> exports, opens;
    vector<string> uses;
    vector<std::pair<string, vector<string>>> provides;
    std::set<string> packages;
    bool exported(const string& p, const string& to) const {
        for (const Gives& g : exports) if (g.package == p && (g.to.empty() || std::find(g.to.begin(), g.to.end(), to) != g.to.end())) return true;
        return false;
    }

    static bool from_source(const Source* s, Module& m) {
        Lexer x(s);
        x.run();
        const vector<Tok>& t = x.out;
        size_t i = 0;
        std::map<string, string> imported;
        auto word = [&](size_t k) { return k < t.size() ? t[k].s : string(); };
        auto name_ = [&] { string n = word(i++); while (word(i) == ".") n += "." + word(i + 1), i += 2; return n; };
        auto type_ = [&] { string n = name_(); auto k = imported.find(n); return k == imported.end() ? n : k->second; };
        auto need = [&](const char* w) { if (word(i) != w) fail(s, i < t.size() ? t[i].pos : 0, string("expected '") + w + "' in module-info"); ++i; };
        while (i < t.size() && t[i].k != Tok::End && word(i) != "module" && !(word(i) == "open" && word(i + 1) == "module")) {
            if (word(i) == "import") { ++i; const string n = name_(); imported[n.substr(n.rfind('.') + 1)] = n; need(";"); }
            else if (word(i) == "@") { ++i, name_(); if (word(i) == "(") for (int d = 0; i < t.size(); ) { if (word(i) == "(") ++d; if (word(i++) == ")" && !--d) break; } }
            else fail(s, t[i].pos, "expected a module");
        }
        if (word(i) == "open") m.open = true, ++i;
        need("module"), m.name = name_(), need("{");
        while (word(i) != "}") {
            const int at = i < t.size() ? t[i].pos : 0;
            const string k = word(i++);
            if (k == "requires") {
                Needs n;
                for (;; ++i) if (word(i) == "transitive" && word(i + 1) != ";") n.transitive = true; else if (word(i) == "static") n.optional = true; else break;
                n.name = name_(), m.needs.push_back(n);
            } else if (k == "exports" || k == "opens") {
                Gives g{name_(), {}};
                if (word(i) == "to") do ++i, g.to.push_back(name_()); while (word(i) == ",");
                (k == "opens" ? m.opens : m.exports).push_back(g);
            } else if (k == "uses") m.uses.push_back(type_());
            else if (k == "provides") {
                const string n = type_();
                vector<string> by;
                if (word(i) != "with") need("with");
                do ++i, by.push_back(type_()); while (word(i) == ",");
                m.provides.push_back({n, by});
            } else fail(s, at, "expected requires, exports, opens, uses, provides or '}'");
            need(";");
        }
        return true;
    }
    static bool from_class(const string& bytes, const Source* s, Module& m) {
        ClassFile f;
        f.b = bytes;
        if (bytes.size() < 24 || f.u(0, 4) != 0xcafebabe) return false;
        ClassReader::pool(f, s);
        auto dots = [](string n) { std::replace(n.begin(), n.end(), '/', '.'); std::replace(n.begin(), n.end(), '$', '.'); return n; };
        size_t p = f.end + 6;
        p += 2 + 2 * f.u(p, 2) + 4;  // (no interfaces, fields and methods)
        bool is = false;
        for (uint32_t k = f.u(p, 2), i = (p += 2, 0); i < k; ++i) {
            const string a = f.utf(int(f.u(p, 2)));
            size_t q = p + 6;
            if (a == "ModuleMainClass") m.main = f.str(int(f.u(q, 2)));
            if (a == "Module") {
                is = true;
                auto u2 = [&] { const uint32_t v = f.u(q, 2); q += 2; return int(v); };
                auto named = [&](int c) { return c ? dots(f.str(c)) : string(); };
                m.name = named(u2()), m.open = u2() & 0x20;
                if (const int v = u2()) m.version = f.utf(v);
                for (int n = u2(); n--;) { Needs d; d.name = named(u2()); const int w = u2(); d.transitive = w & 0x20, d.optional = w & 0x40; u2(); m.needs.push_back(d); }
                for (auto* l : {&m.exports, &m.opens}) for (int n = u2(); n--;) { Gives g{named(u2()), {}}; u2(); for (int o = u2(); o--;) g.to.push_back(named(u2())); l->push_back(g); }
                for (int n = u2(); n--;) m.uses.push_back(named(u2()));
                for (int n = u2(); n--;) { const string v = named(u2()); vector<string> by; for (int o = u2(); o--;) by.push_back(named(u2())); m.provides.push_back({v, by}); }
            }
            p += 6 + f.u(p + 2, 4);
        }
        return is;
    }
};

}
