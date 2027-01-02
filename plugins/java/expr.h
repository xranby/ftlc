// MIT License, see LICENSE
// Java expressions as C++. Every reference is an O* in C++; Java's types are known here only.
#pragma once
#include "world.h"

namespace JavaAot {

// What evaluating an expression reads and writes: locals, and everything else. Java evaluates from left to right, C++
// does not say, so operands that could notice go into temporaries.
enum Fx : unsigned { RL = 1, WL = 2, RH = 4, WH = 8 };
struct X {
    string c;
    T* t = nullptr;
    unsigned fx = 0;
    Const cv{};
    char kind = 'v';  // v(alue), t(ype), p(ackage)
    bool nn = false;  // not null for sure
    string pkg;
    vector<X> parts;  // of a string that is being joined
    string raw;       // the code without the cast that only generics ask for,
    T* raw_t = nullptr;  // and its type
};
struct Jump {
    char kind;  // L(oop), S(witch), B(lock with a label), X: a switch expression, F(inally)
    int id;
    vector<string> labels;
    bool brk = false, cnt = false;
    vector<std::pair<char, string>> exits;  // of a finally: what leaves through it
    T* t = nullptr;
    vector<X>* yields = nullptr;
};
struct Fn {
    Fn* parent = nullptr;
    Cls* cls = nullptr;
    bool stat = false, lambda = false, self_used = false, rv = false;
    T* ret = nullptr;       // null: a lambda whose result type is being found out
    vector<X>* rets = nullptr;
    string decls;
    vector<Var*> caps;
    vector<Jump> jumps;
};

struct Gen : World {
    Fn* fn = nullptr;
    Scope* sc = nullptr;
    Cls* cls = nullptr;
    string* out = nullptr;
    vector<Failure> failures;  // of the user's source: the others are looked for too
    std::unordered_set<string> unknown;  // names whose declaration failed
    int epoch = 0;
    std::map<std::tuple<N*, vector<T*>, int>, int> epochs;
    std::map<std::tuple<N*, T*, int, bool>, X> memo;
    bool probe_ = false;  // an argument is looked at before its parameter's type is known: what is missing will be said there
    struct Probe { bool& p; bool was; Probe(bool& x, bool v) : p(x), was(x) { p = v; } ~Probe() { p = was; } };
    std::map<Ustr, int> literals;
    std::unordered_map<const N*, Cls*> anon_of;

    struct Saved {
        Gen& g; Fn* fn; Scope* sc; Cls* cls; string* out; int epoch; const Source* src; int pos;
        explicit Saved(Gen& x) : g(x), fn(x.fn), sc(x.sc), cls(x.cls), out(x.out), epoch(x.epoch), src(x.at_src), pos(x.at_pos) {}
        ~Saved() { g.fn = fn, g.sc = sc, g.cls = cls, g.out = out, g.epoch = epoch, g.at_src = src, g.at_pos = pos; }
    };
    struct Dry { Gen& g; explicit Dry(Gen& x) : g(x) { ++g.dry; } ~Dry() { --g.dry; } };

    // ---- what the program uses
    vector<Meth*> work, reached_list, virt_list;
    Meth* at_meth = nullptr;              // the method being written
    string reached_by(Meth* m) {
        string by;
        int n = 0;
        for (auto i = why.find(m); i != why.end() && n < 12; i = why.find(i->second), ++n) by += (n ? " < " : "") + i->second->cls->simple + "." + i->second->name;
        return by;
    }
    std::unordered_map<Meth*, Meth*> why;  // what first reached a method
    vector<Cls*> made_list, used_list, init_list;
    std::map<Meth*, string> skipped;  // library methods that cannot be compiled, and why: they throw
    std::set<std::pair<string, string>> blocking;  // native methods during which others may run
    vector<Fld*> static_work;
    std::map<T*, string> tests, arrays;
    std::set<Meth*> factories;
    // A module is made for a program that runs already: what that has is not made again, but asked for by its name.
    struct Base {
        bool on = false;
        std::unordered_set<string> names;             // functions, fields and initializers, as they are called in C++
        std::unordered_map<string, int> ids, virts;   // classes and arrays, and methods that are called virtually, by number
        int next = 10, next_virt = 0;
        bool has(const string& n) const { return on && names.contains(n); }
    } base;
    bool open = false;                 // classes may come later
    bool shared = false;               // a library, which a virtual machine loads and runs
    vector<Meth*> imported;
    vector<Fld*> imported_statics;
    bool user_src(Cls* c) { return c->src && c->src->user; }
    void use(Cls* c) {
        if (c->used || dry) return;
        c->used = true;
        header(c);
        used_list.push_back(c);
        if (c->sup) use(c->sup->c);
        for (Fld* f : c->field_list) if (!(f->mods & Static)) field_t(f);
    }
    void reach(Meth* m) {
        if (m->reached || dry) return;
        m->reached = true;
        if (at_meth) why[m] = at_meth;
        use(m->cls);
        if (base.has(m->c)) { imported.push_back(m); return; }
        work.push_back(m);
    }
    Meth* impl(Cls* c, Meth* m) {
        Meth* r = implementation(c, m);
        if (c->lambda && (!r || r->is(Abstract))) {
            if (c->ctors.empty()) return nullptr;
            if (Meth* q = c->ctors[0]; !q->resolved) { sig(m), q->ps = m->ps, q->ret = m->ret, q->resolved = true; }  // (one of the program's)
            return c->ctors[0];
        }
        return r;
    }
    void make(Cls* c) {
        if (c->made || dry) return;
        c->made = true;
        use(c);
        made_list.push_back(c);
        for (Meth* m : virt_list) if (is_a(c, m->cls)) if (Meth* r = impl(c, m)) reach(r);
    }
    virtual void note_virtual(Meth*) {}
    void virt(Meth* m) {
        if (base.on && !dry) note_virtual(m);
        if (m->virt || dry) return;
        m->virt = true;
        use(m->cls);
        sig(m);
        virt_list.push_back(m);
        for (size_t i = 0; i < made_list.size(); ++i) if (is_a(made_list[i], m->cls)) if (Meth* r = impl(made_list[i], m)) reach(r);
    }
    string init_class(Cls* c) {  // code that initializes the class, followed by a comma
        for (Cls* k = cls; k; k = k->sup ? k->sup->c : nullptr) { if (k == c) return ""; header(k); }
        if (!has_statics(c)) return "";
        want_init(c);
        return "ci_" + c->c + "(),";
    }
    bool has_statics(Cls* c) {
        header(c);
        for (Cls* k = c; k; k = k->sup ? k->sup->c : nullptr) {
            header(k);
            for (Member& m : k->d ? k->d->members : vector<Member>())
                if ((m.kind == Member::Init && m.mods & Static) || (m.kind == Member::Field && m.f->mods & Static && m.f->init)) return true;
        }
        return false;
    }
    void want_init(Cls* c) {
        if (c->inited || dry) return;
        c->inited = true;
        use(c);
        init_list.push_back(c);
        if (c->sup) want_init(c->sup->c);
    }
    void use_static(Fld* f) {
        if (f->used || dry) return;
        f->used = true;
        field_t(f);
        if (base.has(f->c)) { use(f->cls), imported_statics.push_back(f), f->c = "(*h_" + f->c + ")", want_init(f->cls); return; }
        static_work.push_back(f);
        want_init(f->cls);
    }
    string type_id(T* t) {  // of an erased type
        t = erase(t);
        if (t->k == 'A') return array_id(t);
        if (t->k == 'L') { if (!dry) { use(t->c); t->c->tested = true; } return "ID_" + t->c->c; }
        return string("ID_P_") + t->k;
    }
    string array_id(T* a) {
        string n = a->e->k == 'A' ? "A" + array_id(a->e).substr(3) : a->e->k == 'L' ? "A_" + a->e->c->c : string("A_P") + a->e->k;
        if (!dry && arrays.emplace(a, n).second && ref(a->e)) { type_id(a->e); if (a->e != Object_) test(a->e); }
        return "ID_" + n;
    }
    string test(T* t) {
        t = erase(t);
        string n = type_id(t).substr(3);
        if (!dry) tests[t] = n;
        return n;
    }
    string literal(const Ustr& s) {
        if (dry) return "L";
        make(String_->c);
        auto [i, fresh] = literals.try_emplace(s, int(literals.size()));
        return "((O*)&LO" + std::to_string(i->second) + ")";
    }

    // ---- small helpers
    N* node(K k, N* at, const string& s = {}) { N* n = new N{k}; n->pos = at ? at->pos : 0, n->s = s; return n; }
    N* type_node(T* t, N* at) { N* n = node(K::TVar, at); preset[n] = t; return n; }
    Scope* push() { Scope* s = new Scope; s->up = sc, s->fn = fn; return sc = s; }
    Var* declare(const string& name, T* t) {
        Var* v = new Var{name, mangle(name) + "_" + std::to_string(++uid), t, fn};
        fn->decls += "[[maybe_unused]] " + vty(t) + " " + v->c + "{};\n";
        if (name != "_") sc->v[name] = v;
        return v;
    }
    string temp(T* t, const char* base = "t") {
        string n = string(base) + std::to_string(++uid);
        fn->decls += "[[maybe_unused]] " + vty(t) + " " + n + "{};\n";
        return n;
    }
    static bool clash(unsigned a, unsigned b) {
        return ((a & WH) && (b & (RH | WH))) || ((a & RH) && (b & WH)) || ((a & WL) && (b & (RL | WL))) || ((a & RL) && (b & WL));
    }
    X seq(const vector<X>& v, T* t, unsigned fx, const std::function<string(const vector<string>&)>& build) {
        bool need = false;
        X r;
        r.t = t, r.fx = fx;
        vector<string> c;
        for (size_t i = 0; i < v.size(); ++i) {
            r.fx |= v[i].fx, c.push_back(v[i].c);
            for (size_t j = i + 1; j < v.size(); ++j) need |= clash(v[i].fx, v[j].fx);
        }
        if (!need) { r.c = build(c); return r; }
        r.c = "({";
        for (size_t i = 0; i < v.size(); ++i) {
            if (!v[i].fx) continue;
            string n = "e" + std::to_string(++uid);
            r.c += vty(v[i].t) + " " + n + "=" + v[i].c + ";", c[i] = n;
        }
        r.c += build(c) + ";})";
        return r;
    }
    string nn(const X& x) { return x.nn ? x.c : "nn(" + x.c + ")"; }
    string nnc(const X& x, const string& c) { return x.nn ? c : "nn(" + c + ")"; }
    string obj(Cls* c, const string& p) { return "((" + c->cname() + "*)" + p + ")"; }

    // ---- constants
    static string int_code(int64_t v) { return v == INT32_MIN ? "(-2147483647-1)" : v < 0 ? "(" + std::to_string(v) + ")" : std::to_string(v); }
    string const_code(const Const& k) {
        char b[64];
        switch (k.t) {
            case 'Z': return k.i ? "true" : "false";
            case 'B': case 'S': case 'I': return int_code(k.i);
            case 'C': return "char16_t(" + std::to_string(k.i) + ")";
            case 'J': return k.i == INT64_MIN ? "(-9223372036854775807LL-1)" : k.i < 0 ? "(" + std::to_string(k.i) + "LL)" : std::to_string(k.i) + "LL";
            case 's': return literal(k.s);
            default: {
                const bool f = k.t == 'F';
                if (k.d != k.d) return f ? "__builtin_nanf(\"\")" : "__builtin_nan(\"\")";
                if (k.d - k.d != 0) return string(k.d < 0 ? "(-" : "(") + (f ? "__builtin_inff())" : "__builtin_inf())");
                snprintf(b, sizeof b, "(%a%s)", k.d, f ? "f" : "");
                return b;
            }
        }
    }
    X konst(Const k) {
        X x;
        x.t = k.t == 's' ? String_ : prim_t(k.t), x.cv = k, x.c = const_code(k), x.nn = true;
        return x;
    }
    static Const int_const(int64_t v, char t = 'I') { Const k; k.t = t, k.i = v, k.d = double(v); return k; }
    static Const convert(Const k, char t) {
        if (k.t == t || k.t == 's' || k.t == 'Z') return k;
        const bool from_float = k.t == 'F' || k.t == 'D';
        Const r;
        r.t = t;
        if (t == 'F' || t == 'D') { r.d = from_float ? k.d : double(k.i); if (t == 'F') r.d = from_float ? double(float(k.d)) : double(float(k.i)); return r; }
        int64_t v = k.i;
        if (from_float) {
            const double lo = t == 'J' ? -9223372036854775808.0 : -2147483648.0, hi = t == 'J' ? 9223372036854775808.0 : 2147483648.0;
            v = k.d != k.d ? 0 : k.d <= lo ? (t == 'J' ? INT64_MIN : INT32_MIN) : k.d >= hi ? (t == 'J' ? INT64_MAX : INT32_MAX) : int64_t(k.d);
        }
        switch (t) { case 'B': v = int8_t(v); break; case 'S': v = int16_t(v); break; case 'C': v = uint16_t(v); break; case 'I': v = int32_t(v); break; default: break; }
        r.i = v;
        return r;
    }
    static Ustr utf16(const string& s) { Ustr u; for (char c : s) u += char16_t((unsigned char)c); return u; }
    static string java_double(double d, bool f);
    Ustr const_str(const Const& k) {
        switch (k.t) {
            case 's': return k.s;
            case 'Z': return k.i ? u"true" : u"false";
            case 'C': return Ustr(1, char16_t(k.i));
            case 'F': return utf16(java_double(k.d, true));
            case 'D': return utf16(java_double(k.d, false));
            default: return utf16(std::to_string(k.i));
        }
    }
    bool const_shape(N* n) {
        switch (n->k) {
            case K::Lit: case K::Name: return n->lit != 'n';
            case K::Field: return const_shape(n->l);
            case K::Un: return n->s != "++" && n->s != "--" && const_shape(n->l);
            case K::Bin: return const_shape(n->l) && const_shape(n->r);
            case K::Cond: return const_shape(n->l) && const_shape(n->r) && const_shape(n->x);
            case K::Cast: return (n->ty->k == K::TPrim || (n->ty->k == K::TName && n->ty->s == "String")) && const_shape(n->l);
            default: return false;
        }
    }
    const Const& field_const(Fld* f) {
        if (f->folded || f->folding) return f->cv;
        if (!(f->mods & Final) || !f->d->init || !const_shape(f->d->init)) { f->folded = true; return f->cv; }
        T* t = field_t(f);
        if (!prim(t) && t != String_) { f->folded = true; return f->cv; }
        f->folding = true;
        Saved s(*this);
        Dry d(*this);
        Fn tmp;
        tmp.cls = f->cls, tmp.stat = true;
        fn = &tmp, sc = nullptr, cls = f->cls, at_src = f->cls->src;
        try {
            X x = ex(f->d->init);
            if (x.cv.t && (x.cv.t == 's') == (t == String_)) f->cv = t == String_ ? x.cv : convert(x.cv, t->k);
        } catch (Failure&) {}
        f->folding = false, f->folded = true;
        return f->cv;
    }

    // ---- conversions
    Meth* static_method(const string& c, const string& n, const vector<T*>& ps) {
        for (Meth* m : need(c)->meths[n]) { sig(m); if (m->ps == ps) return m; }
        err("internal: no " + c + "." + n);
    }
    X boxed(const X& x, T* p) {
        Meth* m = static_method(box(p)->c->full, "valueOf", {p});
        reach(m);
        X r;
        r.c = m->c + "(" + x.c + ")", r.t = box(p), r.fx = x.fx | RH | allocates, r.nn = true;
        string i = init_class(m->cls);
        if (!i.empty()) r.c = "(" + i + r.c + ")";
        return r;
    }
    X unboxed(const X& x) {
        T* p = unbox(x.t);
        if (!p) err("a " + show(x.t) + " is not a number or a boolean");
        if (x.t == p) return x;
        Cls* b = box(p)->c;
        use(b);
        X r;
        r.c = obj(b, nn(x)) + "->f_value", r.t = p, r.fx = x.fx | RH;
        return r;
    }
    X num_to(const X& x, T* to) {
        if (x.t == to) return x;
        if (x.cv.t) return konst(convert(x.cv, to->k));
        if (x.t->k == 'Z' || to->k == 'Z') err("incompatible types: " + show(x.t) + " cannot be converted to " + show(to));
        X r = x;
        r.t = to;
        const bool ff = x.t->k == 'F' || x.t->k == 'D', tf = to->k == 'F' || to->k == 'D';
        if (ff && !tf) {
            r.c = string(to->k == 'J' ? "d2l(" : "d2i(") + x.c + ")";
            if (to->k != 'J' && to->k != 'I') r.c = cty(to) + "(" + r.c + ")";
        } else r.c = cty(to) + "(" + x.c + ")";
        return r;
    }
    X conv(const X& x, T* to, bool cast = false) {
        if (x.kind != 'v') err("expected a value, not " + (x.kind == 't' ? "the type " + show(x.t) : "'" + x.pkg + "'"));
        if (!to || x.t == to) return x;
        if (x.t->k == 'V') err("this has no value (void)");
        if (prim(to)) {
            X v = x;
            if (!prim(x.t)) {
                if (!unbox(x.t)) {
                    if (!cast) err("incompatible types: " + show(x.t) + " cannot be converted to " + show(to));
                    v = conv(x, box(to), true);
                }
                v = unboxed(v);
            }
            if (v.t != to && !cast && !widens(v.t, to)) {
                const bool fits = v.cv.t && strchr("BSCI", v.cv.t) && strchr("BSC", to->k) && convert(v.cv, to->k).i == v.cv.i;
                if (!fits) err("incompatible types: possible lossy conversion from " + show(v.t) + " to " + show(to));
            }
            return num_to(v, to);
        }
        if (prim(x.t)) {
            T* p = unbox(to);
            if (p && p != x.t && !(x.cv.t && strchr("BSC", p->k)) && !cast) {
                if (to->k == 'L') err("incompatible types: " + show(x.t) + " cannot be converted to " + show(to));
            }
            if (!p && !cast && to->k != 'T' && !sub(box(x.t), to)) err("incompatible types: " + show(x.t) + " cannot be converted to " + show(to));
            X v = p && p != x.t ? num_to(x, p) : x;
            v = boxed(v, p ? p : x.t);
            return v;
        }
        T* e = erase(to);
        X r = !x.raw.empty() && (cast || sub(x.raw_t, e)) ? unchecked(x) : x;
        if (cast && !sub(r.c != x.c ? x.raw_t : erase(x.t), e)) {
            if (to->k == '&') { for (T* q : to->a) r = conv(r, q, true); r.t = to; return r; }
            r.c = "cast_" + test(e) + "(" + r.c + ")", r.fx |= RH, r.raw.clear();
        } else if (!cast && fn && user_src(cls) && !sub(x.t, to) && simple(x.t) && simple(to))
            err("incompatible types: " + show(x.t) + " cannot be converted to " + show(to));
        if (x.t->k != 'N' || cast) r.t = to;
        return r;
    }
    bool simple(T* t) { return t->k == 'L' ? std::all_of(t->a.begin(), t->a.end(), [&](T* x) { return simple(x); }) : t->k == 'A' ? prim(t->e) || simple(t->e) : false; }
    X generic_result(X x, T* declared) {  // where erasure lost the type, check it
        if (prim(x.t) || x.t->k == 'V') return x;
        T *d = erase(declared), *a = erase(x.t);
        if (d == a || sub(d, a) || a == Object_ || x.t->k == 'N') return x;
        x.raw = x.c, x.raw_t = d;
        x.c = "cast_" + test(a) + "(" + x.c + ")";
        return x;
    }
    // Without that cast, where any object will do, or where another follows.
    static X unchecked(X x) {
        if (x.raw.empty() || !x.c.starts_with("cast_") || x.c.size() < x.raw.size() + 2 || x.c.compare(x.c.size() - x.raw.size() - 2, string::npos, "(" + x.raw + ")") != 0) return x;
        x.c = x.raw, x.raw.clear();
        return x;
    }

    // ---- this, variables and fields
    string self(N* at = nullptr) {
        if (fn->stat) err(at, "'this' is not available here: the code is static");
        for (Fn* f = fn; f; f = f->parent) f->self_used = true;
        return "self";
    }
    string capture(Fn* f, Var* v) {
        if (v->fn == f) return v->c;
        if (!f->parent) err("internal: the variable " + v->name + " is out of reach");
        if (std::find(f->caps.begin(), f->caps.end(), v) == f->caps.end()) capture(f->parent, v), f->caps.push_back(v);
        return v->c;
    }
    string var_code(Var* v) {
        for (Fn* f = fn; f; f = f->parent) if (v->fn == f) return capture(fn, v);
        string p = "self";
        for (Cls* c = cls; c; c = c->outer) {
            if (std::find(c->caps.begin(), c->caps.end(), v) != c->caps.end()) { self(); return obj(c, p) + "->c_" + v->c; }
            if (!c->inner) break;
            p = obj(c, p) + "->o0";
        }
        err("internal: the variable " + v->name + " is out of reach");
    }
    string level(Cls* target, N* at) {  // the code for the instance of an enclosing class
        string p = self(at);
        for (Cls* c = cls; c; c = c->outer) {
            if (c == target) return p;
            if (!c->inner) err(at, "an instance of " + target->simple + " is not available here");
            p = obj(c, p) + "->o0";
        }
        err(at, "an instance of " + target->simple + " is not available here");
    }
    X read_var(Var* v) {
        if (v->cv.t) return konst(v->cv);
        X x;
        x.t = v->t, x.c = var_code(v), x.fx = RL;
        return x;
    }
    struct Found { Var* v = nullptr; Fld* f = nullptr; Cls* at = nullptr; };
    Found find_name(const string& n) {
        Scope* s = sc;
        for (Cls* c = cls;; c = c->outer) {
            for (; s; s = s->up) if (auto i = s->v.find(n); i != s->v.end()) return {i->second};
            if (!c) return {};
            // (a superclass's private one is not seen)
            if (Fld* f = field(c, n); f && !(f->mods & Private && top(f->cls) != top(c))) return {nullptr, f, c};
            s = c->scope;
        }
    }
    X field_x(Fld* f, const X* o, T* site, N* at) {  // o: the object, or null for a static field
        X x;
        T* d = field_t(f);
        if (f->mods & Static) {
            if (const Const& k = field_const(f); k.t) return konst(k);
            x.t = d, x.fx = RH;
            use_static(f);
            string i = init_class(f->cls);
            x.c = i.empty() ? f->c : "(" + i + f->c + ")";
            if (!i.empty()) x.fx |= WH;
            if (o && o->fx & (WL | WH)) x.c = "(" + o->c + "," + x.c + ")", x.fx |= o->fx;
            return x;
        }
        if (!o) err(at, "the field " + f->name + " needs an object: it is not static");
        use(f->cls);
        x.c = obj(f->cls, nn(*o)) + "->" + f->c, x.fx = o->fx | RH;
        x.t = up(member_of(site, f->cls, d));
        return x;
    }
    X name_x(N* n) {
        if (n->s == "this") {
            X x;
            x.c = self(n), x.t = self_t(cls), x.nn = true;
            return x;
        }
        Found f = find_name(n->s);
        if (f.v) return read_var(f.v);
        if (!f.f)
            for (auto& [i, star] : cls->src->static_imports) {
                string c = i;
                if (!star) {
                    size_t d = i.rfind('.');
                    if (i.substr(d + 1) != n->s) continue;
                    c = i.substr(0, d);
                }
                if (Cls* k = find(c)) if (Fld* q = field(k, n->s); q && q->mods & Static) return field_x(q, nullptr, nullptr, n);
            }
        if (f.f) {
            if (f.f->mods & Static) return field_x(f.f, nullptr, nullptr, n);
            X o;
            o.c = level(f.at, n), o.t = self_t(f.at), o.nn = true;
            return generic_result(field_x(f.f, &o, o.t, n), field_t(f.f));
        }
        X x;
        if (T* t = type_named(n->s, sc, cls)) { x.kind = 't', x.t = t; return x; }
        if (Cls* g = global_type(n->s, cls->src)) { may_use(cls->src, g, n->pos); x.kind = 't', x.t = mk('L', g); return x; }
        x.kind = 'p', x.pkg = n->s;
        return x;
    }
    X value(N* n, T* want = nullptr) {
        X x = ex(n, want);
        if (x.kind == 'p') err(n, "cannot find '" + x.pkg + "'");
        if (x.kind == 't') err(n, "expected a value, not the type " + show(x.t));
        return x;
    }
    X field_ex(N* n) {
        if (n->l->k == K::Name || n->l->k == K::Field) {
            X l = ex(n->l);
            if (l.kind == 'p') {
                X x;
                if (Cls* c = find(l.pkg + "." + n->s)) { may_use(cls->src, c, n->pos); x.kind = 't', x.t = mk('L', c); return x; }
                x.kind = 'p', x.pkg = l.pkg + "." + n->s;
                return x;
            }
            if (l.kind == 't') {
                X x;
                if (n->s == "this") { x.c = level(l.t->c, n), x.t = self_t(l.t->c), x.nn = true; return x; }
                if (l.t->k == 'L') {
                    if (Fld* f = field(l.t->c, n->s)) return field_x(f, nullptr, nullptr, n);
                    if (Cls* c = member_type(l.t->c, n->s)) { x.kind = 't', x.t = mk('L', c); return x; }
                }
                err(n, "the class " + show(l.t) + " has no static field or class " + n->s);
            }
        }
        if (n->l->k == K::Name && n->l->s == "super") {
            X o;
            o.c = self(n), o.t = cls->sup, o.nn = true;
            Fld* f = field(cls->sup->c, n->s);
            if (!f) err(n, "the superclass has no field " + n->s);
            return field_x(f, &o, o.t, n);
        }
        X l;
        { Probe p(probe_, false); l = value(n->l); }
        if (l.t->k == 'A' && n->s == "length") {
            X x;
            x.c = "len(" + l.c + ")", x.t = I, x.fx = l.fx;  // (an array's length never changes)
            return x;
        }
        T* e = l.t->k == 'L' ? l.t : erase(l.t);
        Fld* f = e->k == 'L' ? field(e->c, n->s) : nullptr;
        if (!f) err(n, "a " + show(l.t) + " has no field " + n->s);
        return generic_result(field_x(f, &l, l.t, n), field_t(f));
    }

    // ---- the type of an expression, without its code
    X type_x(N* n, T* want = nullptr) {
        auto key = std::make_tuple(n, want, epoch, probe_);
        if (auto i = memo.find(key); i != memo.end()) return i->second;
        Dry d(*this);
        Saved s(*this);
        string sink;
        out = &sink;
        X x = ex(n, want);
        x.c.clear();
        memo[key] = x;
        return x;
    }
    T* type_of(N* n, T* want = nullptr) {
        X x = type_x(n, want);
        return x.t;
    }
    static bool functional(N* n) {
        return n->k == K::Lambda || n->k == K::MRef || (n->k == K::Cond && (functional(n->r) || functional(n->x)));
    }

    // ---- choosing a method
    static bool gives_value(N* s) {  // whether a block returns a value
        if (!s) return false;
        if (s->k == K::Return) return s->l != nullptr;
        if (s->k == K::Lambda || s->k == K::LocalClass || s->k == K::New) return false;
        for (N* q : {s->l, s->r, s->x}) if (q && gives_value(q)) return true;
        for (N* q : s->c) if (gives_value(q)) return true;
        for (N* q : s->d) if (gives_value(q)) return true;
        return false;
    }
    bool ends(N* s) {  // whether a statement never completes normally
        if (!s) return false;
        switch (s->k) {
            case K::Return: case K::Throw: case K::Break: case K::Continue: case K::Yield: return true;
            case K::Block: return !s->c.empty() && ends(s->c.back());
            case K::If: return s->x && ends(s->r) && ends(s->x);
            case K::While: return s->l->k == K::Lit && s->l->s == "true";
            case K::Try: return s->x && ends(s->x) ? true : ends(s->l) && std::all_of(s->d.begin(), s->d.end(), [&](N* c) { return ends(c->l); });
            case K::Sync: return ends(s->r);
            default: return false;
        }
    }
    bool refers(N* r, size_t n) {  // whether X::m can be a function of n parameters
        if (r->s == "new") return true;
        T* t = nullptr;
        try { t = ref_type(r); if (!t) t = r->l->k == K::Name && r->l->s == "super" ? cls->sup : type_x(r->l).t; else n += 1000; } catch (Failure&) { return true; }
        const bool by_type = n >= 1000;
        if (by_type) n -= 1000;
        t = t ? erase(t) : nullptr;
        if (!t || t->k != 'L') return true;
        const auto& ms = methods(t->c, r->s);
        return ms.empty() || std::any_of(ms.begin(), ms.end(), [&](Meth* m) { const size_t k = m->d->params.size(); return m->is(Varargs) || k == n || (by_type && !m->is(Static) && k + 1 == n); });
    }
    bool fits(T* a, N* n, T* f, int phase) {
        if (n && n->k == K::Cond && functional(n)) return fits(nullptr, n->r, f, phase) && fits(nullptr, n->x, f, phase);
        if (n && (n->k == K::Lambda || n->k == K::MRef)) {
            if (f->k == 'T') return true;
            T* e = erase(f);
            Meth* m = e->k == 'L' ? function(e->c) : nullptr;
            if (!m) return false;
            if (n->k == K::MRef) return refers(n, m->d->params.size());
            if (m->d->params.size() != n->c.size()) return false;
            sig(m);
            if (std::any_of(n->c.begin(), n->c.end(), [](N* p) { return p->ty != nullptr; })) {  // (what is written has to match)
                const FnT ft = fn_type(f);
                for (size_t i = 0; i < n->c.size() && i < ft.ps.size(); ++i) {
                    if (!n->c[i]->ty) continue;
                    T *w = type(n->c[i]->ty, sc, cls, cls->src), *g = ft.ps[i];
                    if (prim(w) || prim(g) ? w != g : !has_infer(g) && g->k != 'T' && erase(w) != erase(g)) return false;
                }
            }
            if (n->mods & BlockBody) {
                const bool v = gives_value(n->l);
                return m->ret->k == 'V' ? !v : v || ends(n->l);
            }
            if (m->ret->k == 'V') return n->l->k == K::Call || n->l->k == K::New || n->l->k == K::Assign || n->l->k == K::Post || (n->l->k == K::Un && (n->l->s == "++" || n->l->s == "--"));
            if (n->l->k == K::Call && n->c.empty())  // (one that gives nothing is no value)
                try { T* r = lambda_result(n, {}, nullptr); return !r || r->k != 'V'; } catch (Failure&) {}
            return true;
        }
        if (!a) return true;
        if (a->k == 'V') return false;
        if (prim(f)) {
            if (prim(a)) return a == f || widens(a, f);
            T* u = phase > 1 ? unbox(a) : nullptr;
            return u && widens(u, f);
        }
        if (prim(a)) return phase > 1 && sub(box(a), erase(f));
        return sub(a, erase(f)) || sub(erase(a), erase(f));
    }
    bool better(Meth* a, Meth* b, T* site, const vector<T*>& at, const vector<N*>& an, int phase) {
        for (size_t i = 0; i < at.size(); ++i) {
            auto pt = [&](Meth* m) {
                T* p = m->ps[std::min(i, m->ps.size() - 1)];
                if (phase == 3 && i + 1 >= m->ps.size() && p->k == 'A') p = p->e;
                return erase(param_of(site, m, p));
            };
            T *x = pt(a), *y = pt(b);
            if (x == y) continue;
            if (an[i] && functional(an[i])) {
                if (sub(x, y)) continue;
                if (sub(y, x)) return false;
                if (an[i]->k == K::Lambda && !(an[i]->mods & BlockBody)) {
                    FnT fx = fn_type(x), fy = fn_type(y);
                    if (fx.m && fy.m && prim(fx.m->ret) != prim(fy.m->ret)) {
                        Meth* q = prim(fx.m->ret) ? a : b;
                        FnT f = fn_type(member_of(site, q->cls, q->ps[std::min(i, q->ps.size() - 1)]));
                        T* r = nullptr;
                        try { r = lambda_result(an[i], f.ps, nullptr); } catch (Failure&) {}
                        if (prim(fx.m->ret) == (r && prim(r))) continue;
                        return false;
                    }
                    if (fx.m && fy.m && fy.m->ret->k == 'V' && fx.m->ret->k != 'V') continue;
                }
                return false;
            }
            if (prim(x) && prim(y)) { if (!widens(x, y)) return false; continue; }
            if (prim(x) != prim(y)) {
                if (at[i] && prim(at[i]) != prim(x)) return false;
                continue;
            }
            if (!sub(x, y)) return false;
        }
        return true;
    }
    Meth* pick(const vector<Meth*>& cands, T* site, const vector<T*>& at, const vector<N*>& an, int& phase) {
        for (phase = 1; phase <= 3; ++phase) {
            vector<Meth*> ok;
            for (Meth* m : cands) {
                sig(m);
                const size_t n = m->ps.size();
                if (phase < 3 ? n != at.size() : !m->is(Varargs) || at.size() + 1 < n) continue;
                bool good = true;
                for (size_t i = 0; i < at.size() && good; ++i) {
                    T* f = m->ps[std::min(i, n - 1)];
                    if (phase == 3 && i + 1 >= n) f = f->e;
                    good = fits(at[i], an[i], param_of(site, m, f), phase);
                }
                if (good) ok.push_back(m);
            }
            if (ok.empty()) continue;
            if (ok.size() == 1) return ok[0];
            Meth* best = nullptr;
            for (Meth* a : ok) {
                bool all_ = true;
                for (Meth* b : ok) all_ &= a == b || better(a, b, site, at, an, phase);
                if (all_ && (!best || (best->is(Abstract) && !a->is(Abstract)) || (best->is(Abstract) == a->is(Abstract) && best->cls != a->cls && sub(mk('L', a->cls), mk('L', best->cls))))) best = a;
            }
            return best ? best : ok[0];
        }
        return nullptr;
    }
    struct Call {
        Meth* m = nullptr;
        T* site = nullptr;
        bool spread = false;     // the last arguments go into an array
        vector<T*> formals;      // one per argument
        T *ret = nullptr, *last = nullptr;
    };
    string shown_args(const vector<T*>& at) {
        string s;
        for (T* t : at) s += (s.empty() ? "" : ", ") + (t ? show(t) : string("a lambda"));
        return "(" + s + ")";
    }
    vector<T*> arg_types(const vector<N*>& args) {
        vector<T*> at;
        for (N* a : args) {
            if (functional(a)) { at.push_back(nullptr); continue; }
            Probe p(probe_, true);
            X x = type_x(a);
            if (x.kind != 'v') value(a);
            at.push_back(x.t);
        }
        return at;
    }
    // extra: the type parameters of the class, for a 'new C<>(...)'
    Call resolve(N* n, const vector<Meth*>& cands, T* site, const vector<N*>& args, T* want, const vector<N*>& targs, const string& what, T* made = nullptr) {
        Call r;
        vector<T*> at = arg_types(args);
        int phase;
        r.m = pick(cands, site, at, args, phase);
        if (!r.m) {
            string s = what + shown_args(at) + " does not match ";
            if (cands.size() == 1) {
                sig(cands[0]);
                vector<T*> f;
                for (T* p : cands[0]->ps) f.push_back(param_of(site, cands[0], p));
                s += "its parameters " + shown_args(f);
            } else s += "any of the " + std::to_string(cands.size()) + " of that name";
            err(n, s);
        }
        r.site = site, r.spread = phase == 3;
        Meth* m = r.m;
        vector<T*> fs;
        for (size_t i = 0; i < args.size(); ++i) {
            T* f = m->ps[std::min(i, m->ps.size() - 1)];
            if (r.spread && i + 1 >= m->ps.size()) f = f->e;
            fs.push_back(param_of(site, m, f));
        }
        if (r.spread) r.last = param_of(site, m, m->ps.back());
        T* ret = made ? made : param_of(site, m, m->ret);
        vector<T*> tp = m->tp;
        if (made) tp.insert(tp.end(), made->c->tp.begin(), made->c->tp.end());
        if (!targs.empty()) {
            Sub sm;
            for (size_t i = 0; i < tp.size() && i < targs.size(); ++i) sm[tp[i]] = type(targs[i], sc, cls, cls->src);
            for (T*& f : fs) f = subst(f, sm);
            if (r.last) r.last = subst(r.last, sm);
            r.formals = fs, r.ret = up(subst(ret, sm));
            return r;
        }
        if (tp.empty()) {
            r.formals = fs, r.ret = up(ret);
            return r;
        }
        Sub sm;
        Inference in = fresh(tp, sm);
        for (T*& f : fs) f = subst(f, sm);
        ret = subst(ret, sm);
        if (r.last) r.last = subst(r.last, sm);
        infer(in, fs, args, at, ret, want);
        // (what could not be found stays open where the caller can still say it)
        const bool open = want && has_infer(want);
        for (T*& f : fs) f = solved(in, f, true);
        if (r.last) r.last = solved(in, r.last, true);
        r.formals = fs;
        r.ret = up(solved(in, ret, !open || true));
        return r;
    }
    bool open_call(N* a) {  // a call or 'new C<>()' whose type depends on what is wanted
        if (a->k == K::New) return a->ty && a->ty->mods & Diamond;
        if (a->k == K::Cond) return open_call(a->r) || open_call(a->x);
        if (a->k == K::Switch) return true;
        if (a->k != K::Call || !a->d.empty()) return false;
        Probe p(probe_, true);
        X x = type_x(a);
        return x.pkg == "generic";
    }
    void infer(Inference& in, const vector<T*>& fs, const vector<N*>& args, const vector<T*>& at, T* ret, T* want) {
        vector<int> todo;
        const bool probing = dry && probe_ && (!want || has_infer(want));
        in.probing = probing;
        for (size_t i = 0; i < fs.size(); ++i) {
            if (!has_infer(fs[i])) continue;
            if (functional(args[i]) || open_call(args[i])) todo.push_back(int(i));
            else sub_to(in, at[i], fs[i]);
        }
        propagate(in);
        auto from_want = [&] {
            if (!want || want->k == 'V') return;
            bool need = false;
            for (T* v : in.vars) { Bounds& b = in.b[v]; need |= b.eq.empty() && b.lo.empty(); }
            if (!need) return;
            Inference w = in;
            super_of(w, prim(want) ? box(want) : want, ret);
            for (T* v : in.vars) { Bounds& b = in.b[v]; if (b.eq.empty() && b.lo.empty()) b = w.b[v]; }
            propagate(in);
        };
        bool wanted = false;
        if (!todo.empty()) wanted = true, from_want();
        while (!todo.empty()) {
            int best = -1;
            bool force = false;
            for (int round = 0; best < 0; ++round) {
                for (size_t k = 0; k < todo.size() && best < 0; ++k) {
                    N* a = args[todo[k]];
                    T* f = solved(in, fs[todo[k]]);
                    if (!functional(a)) {
                        // One that says something by itself goes first; any goes before a lambda that waits.
                        best = int(k);
                        break;
                    }
                    FnT ft = f->k == 'T' ? FnT{} : fn_type(f);
                    bool ready = ft.m != nullptr;
                    for (T* p : ft.ps) ready &= !has_infer(p);
                    if (a->k == K::Lambda && std::all_of(a->c.begin(), a->c.end(), [](N* p) { return p->ty != nullptr; })) ready = ft.m != nullptr;
                    if (a->k == K::MRef && !ready && ft.m && !ft.ps.empty() && ref_type(a)) ready = true;
                    // (an empty 'new C<>()' says nothing of its arguments: what the others say comes first)
                    if (!force && todo.size() > 1 && round == 0 && ((a->k == K::MRef && a->s == "new") || (a->k == K::Lambda && a->l->k == K::New && a->l->ty->mods & Diamond))) continue;
                    if (ready || force) best = int(k);
                }
                if (best >= 0) break;
                if (round > 0) {
                    if (probing) return;  // (asked for its type alone: where it is used will say more)
                    force = true;
                }
            }
            int i = todo[best];
            todo.erase(todo.begin() + best);
            N* a = args[i];
            T* f = solved(in, fs[i]);
            if (!functional(a)) {
                Probe p(probe_, probing && has_infer(f));
                T* t = type_of(a, f);
                sub_to(in, t, fs[i]);
            } else learn(in, a, fs[i], force);
            propagate(in);
        }
        if (!wanted) from_want();
    }
    T* ref_type(N* a) {  // the type before '::', if it is one
        if (a->ty) return type(a->ty, sc, cls, cls->src);
        if (a->l->k != K::Name && a->l->k != K::Field) return nullptr;
        if (a->l->k == K::Name && a->l->s == "super") return nullptr;
        X l = type_x(a->l);
        return l.kind == 't' ? l.t : nullptr;
    }
    void learn(Inference& in, N* a, T* formal, bool force) {  // from a lambda or a method reference
        if (a->k == K::Cond) { learn(in, a->r, formal, force), learn(in, a->x, formal, force); return; }
        T* f = solved(in, formal);
        if (f->k == 'T') return;
        FnT open = fn_type(formal), ft = fn_type(f);
        if (!ft.m) return;
        if (a->k == K::Lambda)
            for (size_t i = 0; i < a->c.size() && i < ft.ps.size(); ++i)
                if (a->c[i]->ty) equal(in, type(a->c[i]->ty, sc, cls, cls->src), open.ps[i]);
        if (a->k == K::MRef && !ft.ps.empty() && has_infer(ft.ps[0]))
            if (T* t = ref_type(a); t && a->s != "new") {
                bool inst = false;
                for (Meth* m : t->k == 'L' ? methods(t->c, a->s) : vector<Meth*>()) inst |= !m->is(Static) && m->d->params.size() + 1 == ft.ps.size();
                if (inst) equal(in, t, open.ps[0]);
            }
        vector<T*> ps;
        for (T* p : open.ps) ps.push_back(solved(in, p, true));
        T* want = solved(in, open.ret);
        if (open.ret->k == 'V') return;
        if (want->k == 'T' && want->infer && !want->bounds.empty()) want = solved(in, want->bounds[0]);
        N* l = a->k == K::MRef ? unfold(a, ps) : a;
        T* r = lambda_result(l, ps, want);
        if (r && r->k != 'V') sub_to(in, prim(r) && ref(open.ret) ? box(r) : r, open.ret);
    }
    int enter_epoch(N* l, const vector<T*>& ps) {
        auto [i, fresh] = epochs.try_emplace({l, ps, epoch}, int(epochs.size()) + 1);
        return i->second;
    }
    std::map<std::tuple<N*, vector<T*>, T*, int>, T*> results;
    T* lambda_result(N* l, const vector<T*>& ps, T* want) {
        auto key = std::make_tuple(l, ps, want, epoch);
        if (auto i = results.find(key); i != results.end()) return i->second;
        Dry d(*this);
        Saved s(*this);
        Probe p(probe_, false);
        vector<X> rets;
        string body;
        lambda_body(l, ps, nullptr, want, body, rets);
        T* r = V;
        if (!rets.empty()) r = join(rets);
        results[key] = r;
        return r;
    }
    T* join(const vector<X>& v) {  // the type of a conditional's or a switch's branches
        bool all_prim = true;
        for (const X& x : v) all_prim &= x.t->k == 'N' ? false : x.t->k == 'V' ? true : unbox(x.t) != nullptr;
        if (v.size() == 1 || !all_prim) {
            vector<T*> t;
            for (const X& x : v) t.push_back(v.size() == 1 ? x.t : box(x.t));
            return v.size() == 1 ? t[0] : lub(t);
        }
        T* r = nullptr;
        bool same = true;
        for (const X& x : v) same &= x.t == v[0].t;
        if (same) return v[0].t;
        for (const X& x : v) {
            if (x.t->k == 'V') return V;
            T* u = unbox(x.t);
            if (!r || r == u) { r = u; continue; }
            if (r->k == 'Z' || u->k == 'Z') return lub({box(r), box(u)});
            auto fits_in = [&](const X& k, T* t) { return k.cv.t && k.t == I && strchr("BSC", t->k) && convert(k.cv, t->k).i == k.cv.i; };
            if (fits_in(x, r)) continue;
            if (std::all_of(v.begin(), v.end(), [&](const X& k) { return unbox(k.t) == u || fits_in(k, u); })) { r = u; continue; }
            if (strchr("BSC", r->k) && strchr("BSC", u->k)) { r = widens(r, u) ? u : widens(u, r) ? r : I; continue; }
            r = promote(r, u);
        }
        return r;
    }
    T* promote(T* a, T* b) {
        for (T* t : {D, F, J}) if (a == t || b == t) return t;
        return I;
    }

    // Names used in a class or a lambda, to find what a local class captures.
    void names_in(N* n, std::unordered_set<string>& s) {
        if (!n) return;
        if (n->k == K::Name) s.insert(n->s);
        names_in(n->l, s), names_in(n->r, s), names_in(n->x, s);
        for (N* q : n->c) names_in(q, s);
        for (N* q : n->d) names_in(q, s);
        if (n->cls) names_in(n->cls, s);
        if (n->k == K::New && n->ty && n->ty->k == K::TName) s.insert("new " + n->ty->s);
    }
    void names_in(ClassDecl* d, std::unordered_set<string>& s) {
        for (Member& m : d->members) {
            if (m.f) names_in(m.f->init, s);
            if (m.m) names_in(m.m->body, s);
            names_in(m.init, s);
            if (m.c) names_in(m.c, s);
        }
        if (d->ext && d->ext->k == K::TName) s.insert("new " + d->ext->s);
    }
    Cls* local_class(ClassDecl* d, T* super, bool stat) {
        Scope* here = sc;
        Cls* c = add(d, cls, "", here ? here : new Scope);
        c->anon_super = super;
        c->inner = !stat && !(c->mods & Static);
        std::unordered_set<string> names;
        names_in(d, names);
        if (super && super->c->local) names.insert("new " + super->c->simple);
        std::set<string> seen;
        Scope* s = sc;
        for (Cls* k = cls;; k = k->outer) {
            for (; s; s = s->up) {
                for (auto& [n, v] : s->v)
                    if (names.contains(n) && seen.insert(n).second && !v->cv.t) note_var(c, v);
                for (auto& [n, q] : s->cls)
                    if (names.contains("new " + n)) for (Var* v : q->caps) note_var(c, v);
            }
            if (!k) break;
            s = k->scope;
        }
        return c;
    }
    static void note_var(Cls* c, Var* v) { if (std::find(c->caps.begin(), c->caps.end(), v) == c->caps.end()) c->caps.push_back(v); }

    virtual X ex(N* n, T* want = nullptr) = 0;
    virtual void lambda_body(N* l, const vector<T*>& ps, T* ret, T* want, string& body, vector<X>& rets) = 0;
    virtual N* unfold(N* ref, const vector<T*>& ps) = 0;
    virtual ~Gen() = default;
};

inline string Gen::java_double(double d, bool f) {
    if (d != d) return "NaN";
    if (d == 0) return std::signbit(d) ? "-0.0" : "0.0";
    if (d - d != 0) return d < 0 ? "-Infinity" : "Infinity";
    char b[64];
    for (int p = 1; p <= (f ? 9 : 17); ++p) {
        snprintf(b, sizeof b, "%.*e", p - 1, d);
        if (f ? strtof(b, nullptr) == float(d) : strtod(b, nullptr) == d) break;
    }
    if (b[d < 0 ? 2 : 1] != '.') snprintf(b, sizeof b, "%.1e", d);  // (one digit: Java looks for the nearest with two)
    string s = b, sign = s[0] == '-' ? "-" : "";
    if (!sign.empty()) s = s.substr(1);
    size_t e = s.find('e');
    int x = atoi(s.c_str() + e + 1);
    string g;
    for (char c : s.substr(0, e)) if (c != '.') g += c;
    if (g.size() == 2 && g[1] == '0') g.pop_back();
    if (x >= -3 && x < 7) {
        if (x < 0) return sign + "0." + string(-x - 1, '0') + g;
        while (int(g.size()) < x + 2) g += '0';
        return sign + g.substr(0, x + 1) + "." + g.substr(x + 1);
    }
    return sign + g[0] + "." + (g.size() > 1 ? g.substr(1) : "0") + "E" + std::to_string(x);
}

}
