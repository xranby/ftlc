// MIT License, see LICENSE
// The classes of a Java program: finding and loading them, their types and members, and what calls mean.
#pragma once
#include <algorithm>
#include <fstream>
#include <sstream>
#include "parse.h"

namespace JavaAot {

struct Cls;
struct Meth;
struct Fn;
// A type. Equal types are one object.
struct T {
    char k;  // Z B S C I J F D: primitive; V void, N null, L class, A array, T variable, W wildcard, & intersection
    char w = 0;  // of a wildcard: e(xtends), s(uper) or 0
    bool infer = false;  // a variable that stands for what a call's type argument will be
    Cls* c = nullptr;
    T* e = nullptr;  // an array's element, a wildcard's bound
    vector<T*> a;
    string name;
    vector<T*> bounds;
};
struct Const {
    char t = 0;  // 0 none, else as T::k, or 's'
    int64_t i = 0;
    double d = 0;
    Ustr s;
};
struct Var {
    string name, c;
    T* t;
    Fn* fn;
    Const cv{};
};
struct Scope {
    Scope* up = nullptr;
    Fn* fn = nullptr;
    std::map<string, Var*> v;
    std::map<string, Cls*> cls;
    std::map<string, T*> tv;
};
struct Fld {
    string name, c;
    Cls* cls;
    FieldDecl* d;
    uint32_t mods;
    int order;
    T* t = nullptr;
    bool used = false, folding = false, folded = false;
    Const cv{};
};
struct Meth {
    string name, c;
    Cls* cls;
    MethodDecl* d;
    uint32_t mods;
    bool resolved = false, reached = false, virt = false;
    vector<T*> tp, ps;
    T* ret = nullptr;
    bool is(uint32_t m) const { return mods & m; }
};
struct Cls {
    string full, simple, c, binary;  // java.util.Map.Entry, Entry, java_util_Map_Entry, java.util.Map$Entry
    Cls* outer = nullptr;
    ClassDecl* d = nullptr;
    Source* src = nullptr;
    uint32_t mods = 0;
    bool iface = false, local = false, anon = false, lambda = false;
    bool inner = false;  // has an instance of the enclosing class
    int header = 0;
    vector<T*> tp;
    T* sup = nullptr;
    vector<T*> ifs;
    std::map<string, Fld*> fields;
    vector<Fld*> field_list;
    std::map<string, vector<Meth*>> meths;
    vector<Meth*> ctors;
    std::map<string, Cls*> types;
    Scope* scope = nullptr;  // where a local class is declared
    vector<Var*> caps;       // the variables it uses from there
    T* anon_super = nullptr;
    // What the program does with it.
    bool made = false, used = false, inited = false, tested = false;
    vector<Cls*> subs;
    Meth* fi = nullptr;
    bool fi_done = false;
    std::unordered_map<Meth*, Meth*> impl;
    std::unordered_set<Cls*> above;  // it and all its supertypes
    string lambda_fn;
    string cname() const { return "C_" + c; }
};

struct World {
    bool wasm = false;
    unsigned allocates = 0;  // what taking memory does besides, where the collector only runs at some places
    static constexpr const char* path_hint = "FTLC_JAVA_PATH names the directories with Java source, such as OpenJDK's src/java.base/share/classes";
    vector<string> roots;  // directories with Java source
    std::function<const string*(const string&)> embedded;  // a library class of ours, by path
    std::function<const string*(const string&)> patch;     // members of ours for one of the JDK's
    std::unordered_map<string, Cls*> all;
    std::unordered_set<string> missing;
    vector<Source*> sources;
    std::map<std::tuple<char, Cls*, T*, char, vector<T*>>, T*> types;
    T *Z, *B, *S, *C, *I, *J, *F, *D, *V, *Null, *Object_, *String_;
    int dry = 0, uid = 0;
    const Source* at_src = nullptr;
    int at_pos = 0;

    [[noreturn]] void err(const string& s) { fail(at_src, at_pos, s); }
    [[noreturn]] void err(N* n, const string& s) { fail(at_src, n ? n->pos : at_pos, s); }

    // ---- types
    T* mk(char k, Cls* c = nullptr, vector<T*> a = {}, T* e = nullptr, char w = 0) {
        T*& t = types[{k, c, e, w, a}];
        if (!t) t = new T{k, w, false, c, e, std::move(a), {}, {}};
        return t;
    }
    T* arr(T* e) { return mk('A', nullptr, {}, e); }
    T* wild(char w, T* b) { return mk('W', nullptr, {}, b, w); }
    T* cls_t(const string& n) { return mk('L', need(n)); }
    static bool prim(const T* t) { return t && strchr("ZBSCIJFD", t->k); }
    static bool num(const T* t) { return t && strchr("BSCIJFD", t->k); }
    static bool integral(const T* t) { return t && strchr("BSCIJ", t->k); }
    static bool ref(const T* t) { return !prim(t) && t->k != 'V'; }
    T* self_t(Cls* c) { header(c); return mk('L', c, c->tp); }
    T* bound(T* v) { return v->bounds.empty() ? Object_ : v->bounds[0]; }
    T* erase(T* t) {
        switch (t->k) {
            case 'L': return t->a.empty() && !t->e ? t : mk('L', t->c);
            case 'A': return arr(erase(t->e));
            case 'T': return erase(bound(t));
            case 'W': return t->w == 'e' ? erase(t->e) : Object_;
            case '&': return erase(t->a[0]);
            case 'N': return Object_;
            default: return t;
        }
    }
    T* up(T* t) {  // what a value of the type is seen as
        if (t->k != 'W') return t;
        return t->w == 'e' ? up(t->e) : Object_;
    }
    using Sub = std::unordered_map<T*, T*>;
    T* subst(T* t, const Sub& m) {
        if (m.empty()) return t;
        switch (t->k) {
            case 'T': { auto i = m.find(t); return i == m.end() ? t : i->second; }
            case 'L': {
                // (an inner class of a generic one: e is its outer type, when that is not the one around here)
                T* outer = t->e;
                if (outer) outer = subst(outer, m);
                else if (t->c->inner && t->c->outer && !t->c->outer->tp.empty() && m.contains(t->c->outer->tp[0])) outer = subst(self_t(t->c->outer), m);
                if (t->a.empty() && outer == t->e) return t;
                vector<T*> a;
                bool same = outer == t->e;
                for (T* x : t->a) a.push_back(subst(x, m)), same &= a.back() == x;
                return same ? t : mk('L', t->c, a, outer);
            }
            case 'A': { T* e = subst(t->e, m); return e->k == 'W' ? arr(up(e)) : arr(e); }
            case 'W': {
                if (!t->e) return t;
                T* e = subst(t->e, m);
                if (e->k != 'W') return wild(t->w, e);
                return t->w == 's' ? (e->w == 's' ? e : wild(0, nullptr)) : e->w == 's' ? wild(0, nullptr) : e;
            }
            case '&': {
                vector<T*> a;
                for (T* x : t->a) a.push_back(subst(x, m));
                return mk('&', nullptr, a);
            }
            default: return t;
        }
    }
    bool has_infer(T* t) {
        if (!t) return false;
        if (t->k == 'T') return t->infer;
        for (T* x : t->a) if (has_infer(x)) return true;
        return t->e && has_infer(t->e);
    }
    string show(T* t) {
        switch (t->k) {
            case 'Z': return "boolean"; case 'B': return "byte"; case 'S': return "short"; case 'C': return "char";
            case 'I': return "int"; case 'J': return "long"; case 'F': return "float"; case 'D': return "double";
            case 'V': return "void"; case 'N': return "null"; case 'A': return show(t->e) + "[]"; case 'T': return t->name;
            case 'W': return t->w ? string("? ") + (t->w == 'e' ? "extends " : "super ") + show(t->e) : "?";
            case '&': { string s; for (T* x : t->a) s += (s.empty() ? "" : " & ") + show(x); return s; }
            default: {
                string s = t->c->simple.empty() ? "<anonymous class>" : t->c->simple;
                for (size_t i = 0; i < t->a.size(); ++i) s += (i ? "," : "<") + show(t->a[i]);
                return s + (t->a.empty() ? "" : ">");
            }
        }
    }
    // Of a variable. WebAssembly keeps values where the collector cannot see them: there, references are told to stay in memory.
    static string vty(const T* t) { const string s = cty(t); return s == "O*" ? "Ref" : s; }
    static string cty(const T* t) {
        switch (t->k) {
            case 'Z': return "bool"; case 'B': return "int8_t"; case 'S': return "int16_t"; case 'C': return "char16_t";
            case 'I': return "int32_t"; case 'J': return "int64_t"; case 'F': return "float"; case 'D': return "double";
            case 'V': return "void"; default: return "O*";
        }
    }

    // ---- finding classes
    static string mangle(const string& s) {
        string o;
        for (char c : s)
            if (c == '.' || c == '$') o += '_';
            else if (c == '_') o += "_1";
            else if (isalnum((unsigned char)c)) o += c;
            else o += "x" + std::to_string((unsigned char)c);
        return o;
    }
    Cls* add(ClassDecl* d, Cls* outer, const string& pkg, Scope* sc = nullptr) {
        Cls* c = new Cls;
        c->d = d, c->src = d->src, c->outer = outer, c->mods = d->mods, c->simple = d->name;
        c->iface = d->kind == ClassDecl::Interface || d->kind == ClassDecl::Annotation;
        c->scope = sc, c->local = sc != nullptr, c->anon = d->name.empty();
        if (sc) {
            c->full = outer->full + "." + (d->name.empty() ? "" : d->name) + "$" + std::to_string(++uid);
            c->binary = outer->binary + "$" + std::to_string(local_no[d]) + d->name;
        } else {
            c->full = outer ? outer->full + "." + d->name : pkg.empty() ? d->name : pkg + "." + d->name;
            c->binary = outer ? outer->binary + "$" + d->name : c->full;
        }
        c->c = mangle(c->full);
        if (d->kind == ClassDecl::Enum || d->kind == ClassDecl::Record || c->iface) c->mods |= Static;
        c->inner = outer && !(c->mods & Static);
        if (!sc) all[c->full] = c;
        if (d->kind == ClassDecl::Enum) {
            const size_t had = d->members.size();
            string v;
            for (const string& k : d->consts) v += (v.empty() ? "" : ",") + k;
            const string& n = d->name;
            Parser::add_members(d, "private static final " + n + "[] $VALUES = {" + v + "}; public static " + n
                                + "[] values() { return (" + n + "[]) $VALUES.clone(); } public static " + n
                                + " valueOf(String name) { for (" + n + " e : $VALUES) if (e.name().equals(name)) return e;"
                                  " throw new IllegalArgumentException(\"No enum constant " + c->full + ".\" + name); }");
            // ($VALUES is set right after the constants: static initializers may ask for it)
            std::rotate(d->members.begin() + long(d->consts.size()), d->members.begin() + long(had), d->members.begin() + long(had) + 1);
        }
        if (d->kind == ClassDecl::Record) record_members(d);
        std::map<string, int> locals;
        for (Member& m : d->members) {
            if (m.f) number_locals(m.f->init, locals);
            if (m.m) number_locals(m.m->body, locals);
            number_locals(m.init, locals);
        }
        int order = 0;
        for (Member& m : d->members) {
            ++order;
            switch (m.kind) {
                case Member::Field: {
                    Fld* f = new Fld{m.f->name, "", c, m.f, m.f->mods, order, nullptr};
                    f->c = (m.f->mods & Static ? "S_" + c->c + "_" : "f_") + mangle(m.f->name);
                    c->fields[f->name] = f, c->field_list.push_back(f);
                    break;
                }
                case Member::Method:
                case Member::Ctor: {
                    Meth* x = new Meth{m.m->name, "", c, m.m, m.m->mods};
                    auto& v = m.kind == Member::Ctor ? c->ctors : c->meths[x->name];
                    x->c = (m.m->mods & Native ? "N_" + c->c + "_" + mangle(x->name)
                                               : "M_" + c->c + "_" + (m.kind == Member::Ctor ? "new" : mangle(x->name)) + (v.empty() ? "" : "_" + std::to_string(v.size())));
                    v.push_back(x);
                    break;
                }
                case Member::Class: c->types[m.c->name] = add(m.c, c, pkg); break;
                case Member::Init: break;
            }
        }
        return c;
    }
    std::unordered_map<const ClassDecl*, int> local_no;  // the 1 of Outer$1
    void number_locals(N* n, std::map<string, int>& k) {
        if (!n) return;
        if (n->cls) local_no[n->cls] = ++k[n->cls->name];
        for (N* q : {n->l, n->r, n->x}) number_locals(q, k);
        for (N* q : n->c) number_locals(q, k);
        for (N* q : n->d) number_locals(q, k);
    }
    static void record_members(ClassDecl* d) {
        std::set<string> has;
        bool canonical = false, eq = false, hash = false, str = false;
        for (Member& m : d->members) {
            if (m.kind == Member::Method && m.m->params.empty()) has.insert(m.m->name);
            if (m.kind == Member::Method && m.m->name == "equals" && m.m->params.size() == 1) eq = true;
            if (m.kind == Member::Ctor) {
                if (m.m->mods & Compact) {
                    canonical = true;
                    for (N* q : d->comps) {  // (the fields are set from the parameters at its end)
                        N* f = new N{K::Field}; f->s = q->s, f->l = new N{K::Name}, f->l->s = "this", f->pos = f->l->pos = q->pos;
                        N* v = new N{K::Name}; v->s = q->s, v->pos = q->pos;
                        N* a = new N{K::Assign}; a->l = f, a->r = v, a->pos = q->pos;
                        N* s = new N{K::ExprS}; s->l = a, s->pos = q->pos;
                        m.m->body->c.push_back(s);
                    }
                } else if (m.m->params.size() == d->comps.size()) {
                    bool same = true;
                    for (size_t i = 0; i < d->comps.size(); ++i)
                        same &= m.m->params[i]->ty->k == d->comps[i]->ty->k && m.m->params[i]->ty->s == d->comps[i]->ty->s;
                    canonical |= same;
                }
            }
        }
        hash = has.contains("hashCode"), str = has.contains("toString");
        vector<Member> fs;
        for (N* q : d->comps) {
            Parser::fields.push_back({q->s, q->ty, nullptr, Private | Final, q->pos});
            fs.push_back({Member::Field, &Parser::fields.back(), nullptr, nullptr, nullptr, Private | Final});
            if (!has.contains(q->s)) {
                Parser::methods.emplace_back();
                MethodDecl* m = &Parser::methods.back();
                m->name = q->s, m->ret = q->ty, m->mods = Public | Final, m->pos = q->pos;
                N* v = new N{K::Name}; v->s = q->s, v->pos = q->pos;
                N* r = new N{K::Return}; r->l = v, r->pos = q->pos;
                m->body = new N{K::Block}, m->body->c = {r};
                fs.push_back({Member::Method, nullptr, m, nullptr, nullptr, m->mods});
            }
        }
        d->members.insert(d->members.begin(), fs.begin(), fs.end());
        if (!canonical) {
            Parser::methods.emplace_back();
            MethodDecl* m = &Parser::methods.back();
            m->name = "<init>", m->params = d->comps, m->pos = d->pos, m->body = new N{K::Block};
            if (!d->comps.empty() && d->comps.back()->mods & Varargs) m->mods |= Varargs;
            for (N* q : d->comps) {
                N* f = new N{K::Field}; f->s = q->s, f->l = new N{K::Name}, f->l->s = "this", f->pos = f->l->pos = q->pos;
                N* v = new N{K::Name}; v->s = q->s, v->pos = q->pos;
                N* a = new N{K::Assign}; a->l = f, a->r = v, a->pos = q->pos;
                N* s = new N{K::ExprS}; s->l = a, s->pos = q->pos;
                m->body->c.push_back(s);
            }
            d->members.push_back({Member::Ctor, nullptr, m, nullptr, nullptr, m->mods});
        }
        auto prim_kind = [](N* ty) { return ty->k == K::TPrim ? ty->s : string(); };
        auto boxed = [](const string& p) {
            return p == "int" ? string("Integer") : p == "char" ? string("Character") : string(1, char(p[0] - 32)) + p.substr(1);
        };
        string e = "public final boolean equals(Object $o) { return $o instanceof " + d->name + " $r", h = "public final int hashCode() { int $h = 0;",
               s = "public final String toString() { return \"" + d->name + "[\"";
        bool first = true;
        for (N* q : d->comps) {
            string p = prim_kind(q->ty), &n = q->s;
            e += " && " + (p.empty() ? "java.util.Objects.equals(this." + n + ", $r." + n + ")"
                           : p == "float" || p == "double" ? "java.lang." + boxed(p) + ".compare(this." + n + ", $r." + n + ") == 0" : "this." + n + " == $r." + n);
            h += " $h = $h * 31 + " + (p.empty() ? "java.util.Objects.hashCode(this." + n + ");" : "java.lang." + boxed(p) + ".hashCode(this." + n + ");");
            s += string(" + \"") + (first ? "" : ", ") + n + "=\" + this." + n, first = false;
        }
        string text;
        if (!eq) text += e + "; }";
        if (!hash) text += h + " return $h; }";
        if (!str) text += s + " + \"]\"; }";
        Parser::add_members(d, text);
    }
    Cls* load(Source* s) {
        sources.push_back(s);
        Parser p(s);
        Cls* first = nullptr;
        for (ClassDecl* d : p.file()) {
            string full = s->pkg.empty() ? d->name : s->pkg + "." + d->name;
            if (all.contains(full)) continue;
            string path = full;
            std::replace(path.begin(), path.end(), '.', '/');
            if (const string* q = s->user ? nullptr : patch(path)) apply_patch(d, *q);
            Cls* c = add(d, nullptr, s->pkg);
            if (!first) first = c;
        }
        return first;
    }
    void apply_patch(ClassDecl* d, const string& text) {
        size_t n = d->members.size();
        Parser::add_members(d, text);
        vector<Member> added(d->members.begin() + n, d->members.end());
        d->members.resize(n);
        for (Member& a : added) {
            bool done = false;
            for (Member& m : d->members)
                if (m.kind == a.kind && ((m.kind == Member::Method && m.m->name == a.m->name && same_params(m.m, a.m))
                        || (m.kind == Member::Ctor && same_params(m.m, a.m)) || (m.kind == Member::Field && m.f->name == a.f->name)
                        || (m.kind == Member::Class && m.c->name == a.c->name)))
                    m = a, done = true;
            if (!done) d->members.push_back(a);
        }
        for (Member& m : d->members) m.mods &= ~uint32_t(Synthetic);
    }
    static bool same_params(MethodDecl* a, MethodDecl* b) {
        if (a->params.size() != b->params.size()) return false;
        for (size_t i = 0; i < a->params.size(); ++i)
            if (a->params[i]->ty->k != b->params[i]->ty->k || a->params[i]->ty->s != b->params[i]->ty->s) return false;
        return true;
    }
    static bool read(const string& path, string& out) {
        std::ifstream f(path, std::ios::binary);
        if (!f) return false;
        std::stringstream ss;
        ss << f.rdbuf();
        out = ss.str();
        return true;
    }
    Cls* find(const string& full) {
        if (auto i = all.find(full); i != all.end()) return i->second;
        if (missing.contains(full)) return nullptr;
        string path = full;
        std::replace(path.begin(), path.end(), '.', '/');
        Source* s = new Source;
        s->path = path + ".java";
        auto user = [&](const string& r) { return r == roots[0]; };
        if (const string* t = embedded(path)) s->text = *t;
        else {
            bool ok = false;
            for (const string& r : roots)
                if (read(r + "/" + s->path, s->text)) { s->path = r + "/" + s->path, s->user = user(r), ok = true; break; }
            if (!ok) {
                delete s;
                size_t d = full.rfind('.');
                if (d != string::npos)
                    if (Cls* o = find(full.substr(0, d)))
                        if (Cls* m = member_type(o, full.substr(d + 1))) return all[full] = m;
                missing.insert(full);
                return nullptr;
            }
        }
        load(s);
        auto i = all.find(full);
        if (i == all.end()) { missing.insert(full); return nullptr; }
        return i->second;
    }
    Cls* need(const string& full) {
        Cls* c = find(full);
        if (!c) err("the class " + full + " is not found: " + path_hint);
        return c;
    }
    Cls* member_type(Cls* c, const string& n) {
        if (auto i = c->types.find(n); i != c->types.end()) return i->second;
        if (c->header == 1) return nullptr;
        header(c);
        if (c->sup) if (Cls* r = member_type(c->sup->c, n)) return r;
        for (T* i : c->ifs) if (Cls* r = member_type(i->c, n)) return r;
        return nullptr;
    }
    // A simple type name, seen from scope and class.
    T* type_named(const string& n, Scope* sc, Cls* c) {
        for (; c || sc;) {
            for (Scope* s = sc; s; s = s->up) {
                if (auto i = s->tv.find(n); i != s->tv.end()) return i->second;
                if (auto i = s->cls.find(n); i != s->cls.end()) return mk('L', i->second);
            }
            if (!c) break;
            for (T* v : c->tp) if (v->name == n) return v;
            if (c->simple == n) return mk('L', c);
            if (Cls* m = member_type(c, n)) return mk('L', m);
            sc = c->scope, c = c->outer;
        }
        return nullptr;
    }
    Cls* global_type(const string& n, const Source* s) {
        for (auto& [i, star] : s->imports)
            if (!star && i.size() > n.size() && i.compare(i.size() - n.size(), n.size(), n) == 0 && i[i.size() - n.size() - 1] == '.') return find(i);
        for (auto& [i, star] : s->static_imports)
            if (!star && i.size() > n.size() && i.compare(i.size() - n.size(), n.size(), n) == 0 && i[i.size() - n.size() - 1] == '.')
                if (Cls* o = find(i.substr(0, i.size() - n.size() - 1)); o) if (Cls* m = member_type(o, n)) return m;
        if (Cls* r = find(s->pkg.empty() ? n : s->pkg + "." + n)) return r;
        if (Cls* r = find("java.lang." + n)) return r;
        for (auto& [i, star] : s->imports)
            if (star) if (Cls* r = find(i + "." + n)) return r;
        for (auto& [i, star] : s->static_imports)
            if (star) if (Cls* o = find(i)) if (Cls* m = member_type(o, n)) return m;
        return nullptr;
    }
    T* try_type(N* n, Scope* sc, Cls* c, const Source* src) {  // a TName without its arguments
        if (!n->l) {
            if (T* t = type_named(n->s, sc, c)) return t;
            Cls* g = global_type(n->s, src);
            return g ? mk('L', g) : nullptr;
        }
        if (T* q = try_type(n->l, sc, c, src); q && q->k == 'L') {
            Cls* m = member_type(q->c, n->s);
            return m ? mk('L', m) : nullptr;
        }
        string full;
        for (N* q = n; q; q = q->l) full = q->s + (full.empty() ? "" : "." + full);
        Cls* g = find(full);
        return g ? mk('L', g) : nullptr;
    }
    std::unordered_map<const N*, T*> preset;  // types of nodes made here
    T* type(N* n, Scope* sc, Cls* c, const Source* src) {
        if (!preset.empty()) if (auto i = preset.find(n); i != preset.end()) return i->second;
        switch (n->k) {
            case K::TPrim:
                switch (n->s[0]) {
                    case 'b': return n->s == "boolean" ? Z : B;
                    case 's': return S; case 'c': return C; case 'i': return I; case 'l': return J; case 'f': return F; case 'd': return D;
                    default: return V;
                }
            case K::TArr: return arr(type(n->l, sc, c, src));
            case K::TWild: return n->l ? wild(n->s[0], type(n->l, sc, c, src)) : wild(0, nullptr);
            case K::TInter: {
                vector<T*> v;
                for (N* q : n->c) v.push_back(type(q, sc, c, src));
                return mk('&', nullptr, v);
            }
            default: {
                T* t = try_type(n, sc, c, src);
                if (!t) {
                    string full;
                    for (N* q = n; q; q = q->l) full = q->s + (full.empty() ? "" : "." + full);
                    fail(src, n->pos, "the class " + full + " is not found" + (roots.size() > 1 ? "" : string(": ") + path_hint));
                }
                vector<T*> a;
                for (N* q : n->c) a.push_back(type(q, sc, c, src));
                T* outer = nullptr;
                if (n->l && t->k == 'L' && t->c->inner && !t->e) if (T* q = try_type(n->l, sc, c, src); q && q->k == 'L') outer = type(n->l, sc, c, src), outer = outer->a.empty() ? nullptr : outer;
                return (a.empty() && !outer) || t->k != 'L' ? t : mk('L', t->c, a, outer);
            }
        }
    }
    vector<T*> type_vars(const vector<N*>& tp, Scope* sc) {  // and into the scope
        vector<T*> v;
        for (N* n : tp) {
            T* t = new T{'T'};
            t->name = n->s;
            v.push_back(t), sc->tv[n->s] = t;
        }
        return v;
    }
    // In a library's declarations a class that is not here is an Object: what uses it may never be reached.
    T* soft(N* n, Scope* sc, Cls* c, const Source* src) {
        if (src->user) return type(n, sc, c, src);
        try { return type(n, sc, c, src); } catch (const Failure&) { T* t = Object_; for (; n->k == K::TArr; n = n->l) t = arr(t); return t; }
    }
    void header(Cls* c) {
        if (c->header) return;
        c->header = 1;
        if (c->lambda) { c->header = 2; return; }
        Scope* sc = new Scope;
        sc->up = c->scope;
        c->tp = type_vars(c->d->tparams, sc);
        // (in a header the class's own members are not in scope, but the enclosing classes' are)
        for (size_t i = 0; i < c->tp.size(); ++i)
            for (N* b : c->d->tparams[i]->c) c->tp[i]->bounds.push_back(soft(b, sc, c->outer, c->src));
        sc->cls[c->simple] = c;
        if (c->anon_super) {
            if (c->anon_super->c->iface) c->sup = Object_, c->ifs.push_back(c->anon_super);
            else c->sup = c->anon_super;
        } else {
            if (c->d->ext) c->sup = soft(c->d->ext, sc, c->outer, c->src);
            else if (c->d->kind == ClassDecl::Enum) c->sup = mk('L', need("java.lang.Enum"), {mk('L', c)});
            else if (c->d->kind == ClassDecl::Record) c->sup = cls_t("java.lang.Record");
            else if (c->full != "java.lang.Object" && !c->iface) c->sup = Object_;
            for (N* i : c->d->impls) if (T* t = soft(i, sc, c->outer, c->src); t != Object_) c->ifs.push_back(t);
        }
        if (c->sup && c->sup->k != 'L') fail(c->src, c->d->pos, "the superclass is not a class");
        c->header = 2;
        if (c->sup) header(c->sup->c);
        for (T* i : c->ifs) header(i->c);
    }
    void sig(Meth* m) {
        if (m->resolved) return;
        m->resolved = true;
        header(m->cls);
        Scope* sc = new Scope;
        m->tp = type_vars(m->d->tparams, sc);
        for (size_t i = 0; i < m->tp.size(); ++i)
            for (N* b : m->d->tparams[i]->c) m->tp[i]->bounds.push_back(soft(b, sc, m->cls, m->cls->src));
        for (N* q : m->d->params) m->ps.push_back(soft(q->ty, sc, m->cls, m->cls->src));
        m->ret = m->d->ret ? soft(m->d->ret, sc, m->cls, m->cls->src) : V;
    }
    T* field_t(Fld* f) {
        if (!f->t) header(f->cls), f->t = soft(f->d->ty, nullptr, f->cls, f->cls->src);
        return f->t;
    }

    // ---- relations
    T* as_super(T* t, Cls* c) {
        switch (t->k) {
            case 'L': {
                if (t->c == c) return t;
                header(t->c);
                Sub m;
                const bool raw = t->a.size() != t->c->tp.size();
                if (!raw) args_of(t, m);
                auto see = [&](T* s) { return as_super(raw && !t->c->tp.empty() ? erase(s) : subst_top(s, m), c); };
                if (t->c->sup) if (T* r = see(t->c->sup)) return r;
                for (T* i : t->c->ifs) if (T* r = see(i)) return r;
                return c == Object_->c ? Object_ : nullptr;
            }
            case 'T':
                for (T* b : t->bounds) if (T* r = as_super(b, c)) return r;
                return c == Object_->c ? Object_ : nullptr;
            case 'W': return as_super(up(t), c);
            case '&':
                for (T* b : t->a) if (T* r = as_super(b, c)) return r;
                return nullptr;
            case 'A': return c == Object_->c || c->full == "java.lang.Cloneable" || c->full == "java.io.Serializable" ? mk('L', c) : nullptr;
            default: return nullptr;
        }
    }
    T* subst_top(T* t, const Sub& m) { return subst(t, m); }
    bool sub(T* a, T* b) {  // by their classes, without arguments
        if (a == b) return true;
        if (prim(a) || prim(b) || a->k == 'V' || b->k == 'V') return false;
        if (a->k == 'N') return true;
        if (b->k == 'W') return b->w == 's' ? true : !b->e || sub(a, b->e);
        if (b->k == 'T') return b->infer || (a->k == 'T' && a == b) || (a->k == 'T' && std::any_of(a->bounds.begin(), a->bounds.end(), [&](T* x) { return sub(x, b); }));
        if (b->k == '&') return std::all_of(b->a.begin(), b->a.end(), [&](T* x) { return sub(a, x); });
        if (b->k == 'A') {
            a = a->k == 'T' || a->k == 'W' ? erase(a) : a;
            return a->k == 'A' && (prim(a->e) || prim(b->e) ? a->e == b->e : sub(a->e, erase(b->e)));
        }
        return as_super(a, b->c) != nullptr;
    }
    const std::unordered_set<Cls*>& above(Cls* c) {
        if (!c->above.empty()) return c->above;
        header(c);
        std::unordered_set<Cls*> all_ = {c, Object_->c};
        if (c->sup) all_.insert(above(c->sup->c).begin(), above(c->sup->c).end());
        for (T* i : c->ifs) all_.insert(above(i->c).begin(), above(i->c).end());
        return c->above = std::move(all_);
    }
    bool is_a(Cls* a, Cls* b) { return a == b || b == Object_->c || above(a).contains(b); }
    bool widens(const T* a, const T* b) {  // primitive a to primitive b
        if (a == b) return true;
        static const string order = "BSIJFD";
        if (a->k == 'C') return strchr("IJFD", b->k);
        size_t i = order.find(a->k), j = order.find(b->k);
        return i != string::npos && j != string::npos && i <= j;
    }
    static constexpr std::pair<char, const char*> boxes[] = {{'Z', "Boolean"}, {'B', "Byte"}, {'S', "Short"}, {'C', "Character"},
                                                             {'I', "Integer"}, {'J', "Long"}, {'F', "Float"}, {'D', "Double"}};
    T* prim_t(char k) {
        switch (k) { case 'Z': return Z; case 'B': return B; case 'S': return S; case 'C': return C; case 'I': return I; case 'J': return J; case 'F': return F; default: return D; }
    }
    T* box(T* t) {
        for (auto& [k, n] : boxes) if (t->k == k) return cls_t(string("java.lang.") + n);
        return t;
    }
    T* unbox(T* t) {
        if (prim(t)) return t;
        if (t->k == 'T' || t->k == 'W' || t->k == '&') t = erase(t);
        if (t->k == 'L' && t->c->src && !t->c->outer && t->c->full.starts_with("java.lang."))
            for (auto& [k, n] : boxes) if (t->c->simple == n) return prim_t(k);
        return nullptr;
    }
    T* member_of(T* site, Cls* decl, T* t) {  // a member's type, seen in an object of type site
        if (!site || (decl->tp.empty() && !(decl->inner && site->k == 'L' && site->e))) return t;
        T* s = as_super(site, decl);
        if (!s || s->a.size() != decl->tp.size()) return erase(t);
        Sub m;
        args_of(s, m);
        for (T* v : decl->tp)  // (a '?' is at least what the class asks for)
            if (T*& a = m[v]; a->k == 'W' && !a->e && !v->bounds.empty()) a = wild('e', erase(bound(v)));
        return subst(t, m);
    }
    void args_of(T* t, Sub& m) {
        for (; t && t->k == 'L'; t = t->e)
            if (t->a.size() == t->c->tp.size()) for (size_t i = 0; i < t->a.size(); ++i) m.try_emplace(t->c->tp[i], t->a[i]);
    }
    T* param_of(T* site, Meth* m, T* t) { return m->is(Static) ? t : member_of(site, m->cls, t); }
    Fld* field(Cls* c, const string& n) {
        if (auto i = c->fields.find(n); i != c->fields.end()) return i->second;
        header(c);
        if (c->sup) if (Fld* f = field(c->sup->c, n)) return f;
        for (T* i : c->ifs) if (Fld* f = field(i->c, n)) return f;
        return nullptr;
    }
    static Cls* top(Cls* c) { while (c->outer) c = c->outer; return c; }

    bool same_params(Meth* a, Meth* b, Cls* in) {
        sig(a), sig(b);
        if (a->ps.size() != b->ps.size()) return false;
        T* s = self_t(in);
        for (size_t i = 0; i < a->ps.size(); ++i) {
            T *x = a->ps[i], *y = b->ps[i];
            if (prim(x) || prim(y)) { if (x != y) return false; continue; }
            T *ex = erase(x), *ey = erase(y);
            if (ex == ey) continue;
            T *mx = erase(member_of(s, a->cls, x)), *my = erase(member_of(s, b->cls, y));
            if (mx != my && mx != ey && ex != my) return false;
        }
        return true;
    }
    void collect(Cls* c, const string& n, Cls* in, vector<Meth*>& out, std::unordered_set<Cls*>& seen) {
        if (!seen.insert(c).second) return;
        header(c);
        if (auto i = c->meths.find(n); i != c->meths.end())
            for (Meth* m : i->second) {
                if (m->is(Private) && top(c) != top(in) && c != in) continue;
                if (m->is(Static) && c->iface && c != in) continue;
                bool hidden = false;
                for (Meth* o : out) if (!hidden && o->cls != c && o->d->params.size() == m->d->params.size() && same_params(o, m, in)) {
                    hidden = !(o->is(Abstract) && !m->is(Abstract) && !sub(mk('L', o->cls), mk('L', c)));
                    if (!hidden) { out.erase(std::find(out.begin(), out.end(), o)); break; }
                }
                if (!hidden) out.push_back(m);
            }
        if (c->sup) collect(c->sup->c, n, in, out, seen);
        for (T* i : c->ifs) collect(i->c, n, in, out, seen);
        if (c->iface) collect(Object_->c, n, in, out, seen);
    }
    std::map<std::pair<Cls*, string>, vector<Meth*>> collected;
    const vector<Meth*>& methods(Cls* c, const string& n) {
        auto [i, fresh] = collected.try_emplace({c, n});
        if (fresh) {
            std::unordered_set<Cls*> seen;
            vector<Meth*> v;
            collect(c, n, c, v, seen);
            collected[{c, n}] = v;
            return collected[{c, n}];
        }
        return i->second;
    }
    // Whether x, of a subclass, can override m: one without a modifier is only known in its package.
    static bool overrides(Meth* x, Meth* m) { return x == m || m->cls->iface || m->mods & (Public | Protected) || (m->cls->src && x->cls->src && m->cls->src->pkg == x->cls->src->pkg); }
    // The method an object of class c runs when m is called.
    Meth* implementation(Cls* c, Meth* m) {
        if (auto i = c->impl.find(m); i != c->impl.end()) return i->second;
        Meth*& r = c->impl[m];
        r = nullptr;
        if (m->is(Private | Static)) return c->impl[m] = m;
        for (Cls* k = c; k; header(k), k = k->sup ? k->sup->c : nullptr) {
            if (k->iface) continue;
            if (auto i = k->meths.find(m->name); i != k->meths.end())
                for (Meth* x : i->second)
                    if (x == m || (!x->is(Static) && !x->is(Private) && x->d->params.size() == m->d->params.size() && overrides(x, m) && same_params(x, m, c)))
                        if (!x->is(Abstract)) return c->impl[m] = x;
        }
        // The default method of the most special interface.
        Meth* best = nullptr;
        std::unordered_set<Cls*> seen;
        std::function<void(Cls*)> walk = [&](Cls* k) {
            header(k);
            if (k->iface) {
                if (!seen.insert(k).second) return;
                if (auto i = k->meths.find(m->name); i != k->meths.end())
                    for (Meth* x : i->second)
                        if (!x->is(Static) && !x->is(Abstract) && x->d->params.size() == m->d->params.size() && same_params(x, m, c))
                            if (!best || sub(mk('L', k), mk('L', best->cls))) best = x;
            }
            if (k->sup) walk(k->sup->c);
            for (T* i : k->ifs) walk(i->c);
        };
        walk(c);
        return c->impl[m] = best;
    }
    // The one abstract method of a functional interface.
    Meth* function(Cls* c) {
        if (c->fi_done) return c->fi;
        c->fi_done = true;
        if (!c->iface) return nullptr;
        vector<Meth*> found;
        std::unordered_set<Cls*> seen;
        std::function<void(Cls*)> walk = [&](Cls* k) {
            if (!seen.insert(k).second) return;
            header(k);
            for (auto& [n, v] : k->meths)
                for (Meth* m : v) {
                    if (!m->is(Abstract)) continue;
                    if (auto o = Object_->c->meths.find(n); o != Object_->c->meths.end()
                        && std::any_of(o->second.begin(), o->second.end(), [&](Meth* x) { return x->d->params.size() == m->d->params.size() && x->is(Public); })) continue;
                    bool dup = false;
                    for (Meth* f : found) dup |= f->name == n && f->d->params.size() == m->d->params.size() && same_params(f, m, c);
                    const vector<Meth*>& all_named = methods(c, n);
                    bool live = std::any_of(all_named.begin(), all_named.end(), [&](Meth* x) { return x == m || (x->is(Abstract) && x->d->params.size() == m->d->params.size() && same_params(x, m, c)); });
                    if (!dup && live) found.push_back(m);
                }
            for (T* i : k->ifs) walk(i->c);
        };
        walk(c);
        return c->fi = found.size() == 1 ? found[0] : nullptr;
    }
    struct FnT { Meth* m = nullptr; vector<T*> ps; T* ret = nullptr; T* site = nullptr; };
    FnT fn_type(T* t) {
        FnT r;
        if (t->k == '&') {
            for (T* x : t->a) if (r = fn_type(x); r.m) return r;
            return r;
        }
        if (t->k != 'L' || !(r.m = function(t->c))) return r;
        vector<T*> a;
        for (size_t i = 0; i < t->a.size(); ++i) a.push_back(t->a[i]->k != 'W' ? t->a[i] : t->a[i]->e ? t->a[i]->e : erase(t->c->tp[i]));
        r.site = t->a.empty() ? t : mk('L', t->c, a);
        sig(r.m);
        for (T* p : r.m->ps) r.ps.push_back(up(member_of(r.site, r.m->cls, p)));
        r.ret = up(member_of(r.site, r.m->cls, r.m->ret));
        return r;
    }
    T* lub(vector<T*> v, int depth = 0) {
        vector<T*> u;
        for (T* t : v) if (t->k != 'N' && std::find(u.begin(), u.end(), t) == u.end()) u.push_back(t);
        if (u.empty()) return v.empty() ? Object_ : v[0];
        if (u.size() == 1) return u[0];
        for (T* t : u)
            if (std::all_of(u.begin(), u.end(), [&](T* x) { return sub(x, t); })) {
                if (t->k != 'L' || t->a.empty()) return t;
                vector<T*> a = t->a;
                for (T* x : u) {
                    T* s = as_super(x, t->c);
                    if (!s || s->a.size() != a.size()) return erase(t);
                    for (size_t i = 0; i < a.size(); ++i)
                        if (s->a[i] != a[i]) a[i] = depth > 1 ? wild(0, nullptr) : wild('e', lub({up(a[i]), up(s->a[i])}, depth + 1));
                }
                return mk('L', t->c, a);
            }
        T *f = u[0], *common = nullptr;  // the superclass they share
        for (T* s = erase(f)->k == 'L' ? f : nullptr; s;) {
            T* e = s->k == 'L' ? s : bound(s);
            if (e->k != 'L') break;
            header(e->c);
            T* q = e->c->sup ? as_super(f, e->c->sup->c) : nullptr;
            if (!q || q == Object_) break;
            if (std::all_of(u.begin(), u.end(), [&](T* x) { return sub(x, q); })) { u.push_back(q), common = depth > 2 ? erase(q) : lub(u, depth + 1), u.pop_back(); break; }
            s = q;
        }
        // The interfaces they share, those that declare something before the markers.
        vector<Cls*> todo;
        if (erase(f)->k == 'L') todo.push_back(erase(f)->c);
        vector<T*> shared;
        for (size_t i = 0; i < todo.size(); ++i) {
            header(todo[i]);
            for (T* x : todo[i]->ifs) {
                todo.push_back(x->c);
                T* k = erase(x);
                if (!std::all_of(u.begin(), u.end(), [&](T* y) { return sub(y, k); }) || (common && sub(common, k))) continue;
                if (std::any_of(shared.begin(), shared.end(), [&](T* o) { return sub(o, k); })) continue;
                std::erase_if(shared, [&](T* o) { return sub(k, o); });
                shared.push_back(k);
            }
            if (todo[i]->sup) todo.push_back(todo[i]->sup->c);
        }
        std::stable_sort(shared.begin(), shared.end(), [](T* a, T* b) { return !a->c->meths.empty() && b->c->meths.empty(); });
        for (T*& k : shared)
            if (depth < 2 && !k->c->tp.empty()) u.push_back(as_super(f, k->c)), k = lub(u, depth + 2), u.pop_back();
        if (common) shared.insert(shared.begin(), common);
        return shared.empty() ? Object_ : shared.size() == 1 ? shared[0] : mk('&', nullptr, shared);
    }

    // ---- inference
    struct Bounds { vector<T*> eq, lo, up; };
    struct Inference {
        vector<T*> vars;
        std::unordered_map<T*, Bounds> b;
        bool probing = false;
    };
    static void note(vector<T*>& v, T* t) { if (std::find(v.begin(), v.end(), t) == v.end()) v.push_back(t); }
    void sub_to(Inference& in, T* a, T* f, int d = 0) {  // a <: f
        if (d > 8 || !a || a->k == 'V') return;
        if (f->k == 'T') {
            if (auto i = in.b.find(f); i != in.b.end() && a->k != 'N' && a != f) note(i->second.lo, box(up(a)));
            return;
        }
        if (f->k == 'W') { if (f->e && f->w == 'e') sub_to(in, a, f->e, d + 1); return; }
        if (a->k == 'N' || prim(a)) { if (prim(a) && ref(f)) sub_to(in, box(a), f, d + 1); return; }
        if (f->k == 'A') {
            if (a->k == 'T' || a->k == 'W') a = up(a)->k == 'T' ? bound(up(a)) : up(a);
            if (a->k == 'A' && ref(a->e) && ref(f->e)) sub_to(in, a->e, f->e, d + 1);
            return;
        }
        if (f->k == '&') { for (T* x : f->a) sub_to(in, a, x, d + 1); return; }
        if (f->k != 'L' || f->a.empty()) return;
        T* s = as_super(a, f->c);
        if (!s || s->a.size() != f->a.size()) return;
        for (size_t i = 0; i < s->a.size(); ++i) contained(in, s->a[i], f->a[i], d + 1);
    }
    void contained(Inference& in, T* a, T* f, int d) {  // the argument a in the formal f
        if (f->k == 'W') {
            if (!f->e) return;
            if (f->w == 'e') sub_to(in, up(a), f->e, d);
            else super_of(in, a->k == 'W' ? (a->e ? a->e : Object_) : a, f->e, d);
        } else equal(in, a, f, d);
    }
    void super_of(Inference& in, T* a, T* f, int d = 0) {  // f <: a, f with the variables
        if (d > 8 || !a || a->k == 'V') return;
        if (f->k == 'T') {
            if (auto i = in.b.find(f); i != in.b.end() && a != f) note(i->second.up, box(a->k == 'W' ? up(a) : a));
            return;
        }
        if (prim(a) || a->k == 'N') return;
        if (f->k == 'A') { if (a->k == 'A' && ref(a->e) && ref(f->e)) super_of(in, a->e, f->e, d + 1); return; }
        if (f->k != 'L' || a->k != 'L' || a->a.empty()) return;
        T* s = as_super(f, a->c);
        if (!s || s->a.size() != a->a.size()) return;
        for (size_t i = 0; i < s->a.size(); ++i) {
            T *x = a->a[i], *y = s->a[i];
            if (x->k == 'W') {
                if (!x->e) continue;
                if (y->k == 'W') y = y->e;
                if (!y) continue;
                if (x->w == 'e') super_of(in, x->e, y, d + 1);
                else sub_to(in, x->e, y, d + 1);
            } else equal(in, x, y, d + 1);
        }
    }
    void equal(Inference& in, T* a, T* f, int d = 0) {
        if (d > 8 || a == f || !a) return;
        if (f->k == 'T') {
            if (auto i = in.b.find(f); i != in.b.end()) note(i->second.eq, a->k == 'W' ? a : box(a));
            return;
        }
        if (f->k == 'A' && a->k == 'A') return equal(in, a->e, f->e, d + 1);
        if (f->k == 'W') { if (f->e) equal(in, a->k == 'W' ? (a->e ? a->e : Object_) : a, f->e, d + 1); return; }
        if (f->k == 'L' && a->k == 'L' && a->c == f->c && a->a.size() == f->a.size())
            for (size_t i = 0; i < a->a.size(); ++i) equal(in, a->a[i], f->a[i], d + 1);
    }
    T* solve(Inference& in, T* v, bool force) {
        Bounds& b = in.b[v];
        auto proper = [&](const vector<T*>& l) { vector<T*> r; for (T* t : l) if (!has_infer(t)) r.push_back(t); return r; };
        if (auto e = proper(b.eq); !e.empty()) return e[0];
        if (auto l = proper(b.lo); !l.empty()) return lub(l);
        if (auto u = proper(b.up); !u.empty() && (force || !in.probing)) {
            T* r = u[0];
            for (T* t : u) if (sub(t, r)) r = t;
            return r;
        }
        if (!force) return nullptr;
        for (T* t : v->bounds) return has_infer(t) ? erase_infer(t, in) : t;
        return Object_;
    }
    T* erase_infer(T* t, Inference&) { return t->k == 'T' ? Object_ : t->k == 'L' ? mk('L', t->c) : erase(t); }
    void propagate(Inference& in) {  // what a solved variable says of those in its bound
        for (int round = 0; round < 2; ++round)
            for (T* v : in.vars) {
                T* s = solve(in, v, false);
                if (!s) continue;
                for (T* q : v->bounds) if (has_infer(q) && q->k == 'L') sub_to(in, s, q);
                Bounds& b = in.b[v];
                for (T* q : b.eq) if (has_infer(q)) equal(in, s, q);
            }
    }
    T* solved(Inference& in, T* t, bool force = false) {
        if (!has_infer(t)) return t;
        Sub m;
        for (T* v : in.vars) if (T* s = solve(in, v, force)) m[v] = s;
        return subst(t, m);
    }
    Inference fresh(const vector<T*>& tp, Sub& m) {
        Inference in;
        for (T* v : tp) {
            T* f = new T{'T'};
            f->name = v->name, f->infer = true;
            in.vars.push_back(f), in.b[f], m[v] = f;
        }
        for (size_t i = 0; i < tp.size(); ++i)
            for (T* b : tp[i]->bounds) in.vars[i]->bounds.push_back(subst(b, m));
        return in;
    }
    void start() {
        Z = mk('Z'), B = mk('B'), S = mk('S'), C = mk('C'), I = mk('I'), J = mk('J'), F = mk('F'), D = mk('D'), V = mk('V'), Null = mk('N');
        Object_ = cls_t("java.lang.Object"), String_ = cls_t("java.lang.String");
    }
};

}
