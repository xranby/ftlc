// MIT License, see LICENSE
// The rest of Java as C++: operators, calls, lambdas, switches, statements.
#pragma once
#include "expr.h"

namespace JavaAot {

struct Code : Gen {
    std::map<string, int> lambda_count;
    string bodies, protos;
    std::map<std::pair<N*, vector<T*>>, N*> unfolded;

    // ---- operators
    X lit(N* n) {
        switch (n->lit) {
            case 'n': { X x; x.c = "nullptr", x.t = Null; return x; }
            case 'z': return konst(int_const(n->s == "true", 'Z'));
            case 'c': return konst(int_const(n->u.empty() ? 0 : n->u[0], 'C'));
            case 's': { Const k; k.t = 's', k.s = n->u; return konst(k); }
            case 'd': { Const k; k.t = 'D', k.d = strtod(n->s.c_str(), nullptr); return konst(k); }
            case 'f': { Const k; k.t = 'F', k.d = strtof(n->s.c_str(), nullptr); return konst(k); }
            default: {
                string s = n->s;
                bool neg = s[0] == '-';
                if (neg) s = s.substr(1);
                int base = 10;
                if (s.size() > 1 && s[0] == '0') {
                    if ((s[1] | 32) == 'x') base = 16, s = s.substr(2);
                    else if ((s[1] | 32) == 'b') base = 2, s = s.substr(2);
                    else base = 8;
                }
                uint64_t v = strtoull(s.c_str(), nullptr, base);
                const bool l = n->lit == 'l';
                if (!l && (base == 10 ? v > (neg ? 2147483648ULL : 2147483647ULL) : v > 0xffffffffULL)) err(n, "the number " + n->s + " is too large for an int");
                int64_t i = l ? int64_t(v) : int64_t(int32_t(uint32_t(v)));
                if (neg) i = l ? int64_t(0 - uint64_t(i)) : int64_t(int32_t(0u - uint32_t(i)));
                return konst(int_const(i, l ? 'J' : 'I'));
            }
        }
    }
    string str_part(const X& x) {
        if (x.cv.t) return literal(const_str(x.cv));
        if (prim(x.t)) return string("S_") + (strchr("BS", x.t->k) ? 'I' : x.t->k) + "(" + x.c + ")";
        if (x.t == String_) return x.nn ? x.c : "strn(" + x.c + ")";
        if (!dry) str_used();
        return "strof(" + x.c + ")";
    }
    void str_used() {
        Meth* m = methods(Object_->c, "toString")[0];
        virt(m);
        reach(methods(Object_->c, "toString")[0]);
    }
    X concat(const X& a, const X& b) {
        X r;
        r.t = String_, r.nn = true;
        r.parts = a.parts.empty() ? vector<X>{a} : a.parts;
        if (b.parts.empty()) r.parts.push_back(b);
        else { X q = b; q.parts.clear(); r.parts.push_back(q); }
        size_t k = r.parts.size();
        if (k > 2 && r.parts[k - 1].cv.t && r.parts[k - 2].cv.t) {
            Const c;
            c.t = 's', c.s = const_str(r.parts[k - 2].cv) + const_str(r.parts[k - 1].cv);
            r.parts.resize(k - 1), r.parts.back() = konst(c);
        }
        if (!dry) make(String_->c);
        r.fx |= allocates, r.c = "({O* p[]={";
        for (X& x : r.parts) r.fx |= x.fx | (prim(x.t) || x.t == String_ ? 0u : unsigned(WH | RH)), r.c += str_part(x) + ",";
        r.c += "};catn(p," + std::to_string(r.parts.size()) + ");})";
        return r;
    }
    X bin(const string& op, X a, X b) {
        if (a.t->k == 'V' || b.t->k == 'V') err("this has no value (void)");
        if (op == "+" && (a.t == String_ || b.t == String_)) {
            if (a.cv.t && b.cv.t) { Const k; k.t = 's', k.s = const_str(a.cv) + const_str(b.cv); return konst(k); }
            return concat(a, b);
        }
        if ((op == "==" || op == "!=") && ref(a.t) && ref(b.t)) {
            if (a.cv.t == 's' && b.cv.t == 's') return konst(int_const((a.cv.s == b.cv.s) == (op == "=="), 'Z'));
            return seq({unchecked(a), unchecked(b)}, Z, 0, [&](auto& c) { return "(" + c[0] + op + c[1] + ")"; });
        }
        auto un = [&](X& x) { if (!unbox(x.t)) err("the operator " + op + " does not take " + show(a.t) + " and " + show(b.t)); x = unboxed(x); };
        un(a), un(b);
        const bool shift = op == "<<" || op == ">>" || op == ">>>";
        if (a.t->k == 'Z' || b.t->k == 'Z') {
            if (a.t != b.t || !(op == "==" || op == "!=" || op == "&" || op == "|" || op == "^")) err("the operator " + op + " does not take " + show(a.t) + " and " + show(b.t));
            if (a.cv.t && b.cv.t) return konst(int_const(op == "==" ? a.cv.i == b.cv.i : op == "!=" || op == "^" ? a.cv.i != b.cv.i : op == "&" ? a.cv.i & b.cv.i : a.cv.i | b.cv.i, 'Z'));
            return seq({a, b}, Z, 0, [&](auto& c) { return "bool(" + c[0] + op + c[1] + ")"; });
        }
        T* t = shift ? promote(a.t, I) : promote(a.t, b.t);
        a = num_to(a, t), b = num_to(b, shift ? promote(b.t, I) : t);
        const bool cmp = op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=", flt = t->k == 'F' || t->k == 'D';
        if (a.cv.t && b.cv.t)
            if (X r = fold(op, a.cv, b.cv, t, cmp, flt); r.t) return r;
        if (cmp) return seq({a, b}, Z, 0, [&](auto& c) { return "(" + c[0] + op + c[1] + ")"; });
        if (flt) {
            if (op == "%") return seq({a, b}, t, 0, [&](auto& c) { return string(t->k == 'F' ? "__builtin_fmodf(" : "__builtin_fmod(") + c[0] + "," + c[1] + ")"; });
            if (!strchr("+-*/", op[0])) err("the operator " + op + " does not take " + show(t));
            return seq({a, b}, t, 0, [&](auto& c) { return "(" + c[0] + op + c[1] + ")"; });
        }
        const string s = cty(t), u = "u" + s, w = t->k == 'J' ? "63" : "31";
        if (op == "/" || op == "%") {
            if (b.cv.t && b.cv.i > 0) return seq({a, b}, t, 0, [&](auto& c) { return "(" + c[0] + op + c[1] + ")"; });
            return seq({a, b}, t, WH, [&](auto& c) { return string(op == "/" ? "jdiv<" : "jrem<") + s + ">(" + c[0] + "," + c[1] + ")"; });
        }
        if (shift) {
            string n = b.cv.t ? std::to_string(b.cv.i & (t->k == 'J' ? 63 : 31)) : "";
            return seq({a, b}, t, 0, [&](auto& c) {
                string k = n.empty() ? "(" + c[1] + "&" + w + ")" : n;
                return op == ">>" ? "(" + c[0] + ">>" + k + ")" : s + "(" + u + "(" + c[0] + ")" + op.substr(0, 2) + k + ")";
            });
        }
        if (op == "&" || op == "|" || op == "^") return seq({a, b}, t, 0, [&](auto& c) { return "(" + c[0] + op + c[1] + ")"; });
        return seq({a, b}, t, 0, [&](auto& c) { return s + "(" + u + "(" + c[0] + ")" + op + u + "(" + c[1] + "))"; });
    }
    X fold(const string& op, const Const& a, const Const& b, T* t, bool cmp, bool flt) {
        if (cmp) {
            auto c = [&](auto x, auto y) { return op == "==" ? x == y : op == "!=" ? x != y : op == "<" ? x < y : op == ">" ? x > y : op == "<=" ? x <= y : x >= y; };
            return konst(int_const(flt ? c(a.d, b.d) : c(a.i, b.i), 'Z'));
        }
        Const r;
        r.t = t->k;
        if (flt) {
            if (op == "%") r.d = fmod(a.d, b.d);
            else if (op == "+") r.d = a.d + b.d;
            else if (op == "-") r.d = a.d - b.d;
            else if (op == "*") r.d = a.d * b.d;
            else if (op == "/") r.d = a.d / b.d;
            else return {};
            if (t->k == 'F') {
                float x = float(a.d), y = float(b.d);
                r.d = op == "+" ? x + y : op == "-" ? x - y : op == "*" ? x * y : op == "/" ? x / y : fmodf(x, y);
            }
            return konst(r);
        }
        const bool l = t->k == 'J';
        uint64_t x = uint64_t(a.i), y = uint64_t(b.i), v;
        if (op == "+") v = x + y;
        else if (op == "-") v = x - y;
        else if (op == "*") v = x * y;
        else if (op == "&") v = x & y;
        else if (op == "|") v = x | y;
        else if (op == "^") v = x ^ y;
        else if (op == "<<") v = x << (y & (l ? 63 : 31));
        else if (op == ">>") v = uint64_t(a.i >> (y & (l ? 63 : 31)));
        else if (op == ">>>") v = l ? x >> (y & 63) : uint64_t(uint32_t(x) >> (y & 31));
        else if (b.i == 0) return {};
        else if (op == "/") v = b.i == -1 ? 0 - x : uint64_t(a.i / b.i);
        else if (op == "%") v = b.i == -1 ? 0 : uint64_t(a.i % b.i);
        else return {};
        r.i = l ? int64_t(v) : int64_t(int32_t(uint32_t(v)));
        return konst(r);
    }
    struct Place { string c; T* t; unsigned fx = 0; Var* v = nullptr; };
    Place place(N* n) {
        if (n->k == K::Name) {
            Found f = find_name(n->s);
            if (f.v) {
                if (f.v->fn != fn && !dry) err(n, "the variable " + n->s + " is not of this method: it cannot be changed here");
                return {f.v->c, f.v->t, RL, f.v};
            }
        }
        if (n->k == K::Index) {
            X a = value(n->l), i = conv(value(n->r), I);
            T* e = a.t->k == 'A' ? a.t->e : nullptr;
            if (!e) err(n, "a " + show(a.t) + " is not an array");
            X r = seq({a, i}, e, RH, [&](auto& c) { return "&at<" + cty(e) + ">(" + c[0] + "," + c[1] + ")"; });
            r.c = r.c[0] == '&' ? r.c.substr(1) : "(*" + r.c + ")";
            return {r.c, e, r.fx};
        }
        if (n->k != K::Name && n->k != K::Field) err(n, "this cannot be assigned to");
        X x = raw_field(n);
        return {x.c, x.t, x.fx};
    }
    X raw_field(N* n) {  // a field without its constant value
        Fld* f = nullptr;
        if (n->k == K::Name) {
            f = find_name(n->s).f;
            if (!f) {
                X x = name_x(n);  // (from a static import)
                if (x.kind != 'v') err(n, "cannot find '" + n->s + "'");
                return x;
            }
        } else {
            X l = n->l->k == K::Name || n->l->k == K::Field ? ex(n->l) : value(n->l);
            if (l.kind == 'p') err(n, "cannot find '" + l.pkg + "'");
            T* e = erase(l.t);
            f = e->k == 'L' ? field(e->c, n->s) : nullptr;
            if (!f) err(n, "a " + show(l.t) + " has no field " + n->s);
        }
        if (f->mods & Static) {
            use_static(f);
            X x;
            string i = init_class(f->cls);
            x.c = i.empty() ? f->c : "(" + i + f->c + ")", x.t = field_t(f), x.fx = RH;
            return x;
        }
        Const keep = f->cv;
        f->cv = {};
        bool was = f->folded;
        f->folded = true;
        X x = n->k == K::Name ? name_plain(n, f) : field_ex(n);
        f->cv = keep, f->folded = was;
        // (a place, not a checked value)
        if (x.c.starts_with("cast_")) x.c = x.c.substr(x.c.find('(') + 1), x.c.pop_back();
        return x;
    }
    X name_plain(N* n, Fld* f) {
        X o;
        Found q = find_name(n->s);
        o.c = level(q.at, n), o.t = self_t(q.at), o.nn = true;
        return field_x(f, &o, o.t, n);
    }
    X assign(N* n) {
        if (n->s.empty()) {
            if (n->l->k == K::Index) {
                X a = value(n->l->l), i = conv(value(n->l->r), I);
                if (a.t->k != 'A') err(n, "a " + show(a.t) + " is not an array");
                T* e = a.t->e;
                X v = conv(value(n->r, e), e);
                if (prim(e)) return seq({a, i, v}, e, WH, [&](auto& c) { return "(at<" + cty(e) + ">(" + c[0] + "," + c[1] + ")=" + c[2] + ")"; });
                return seq({a, i, v}, v.t->k == 'N' ? e : v.t, WH, [&](auto& c) { return "aset(" + c[0] + "," + c[1] + "," + c[2] + ")"; });
            }
            if (n->l->k == K::Name)
                if (Found f = find_name(n->l->s); f.v) {
                    Place p = place(n->l);
                    X v = conv(value(n->r, p.t), p.t);
                    v.c = "(" + p.c + "=" + v.c + ")", v.fx |= WL, v.cv = {}, v.parts.clear();
                    if (v.t->k == 'N') v.t = p.t;
                    return v;
                }
            X f = raw_field(n->l);
            X v = conv(value(n->r, f.t), f.t);
            v.cv = {}, v.parts.clear();
            if (n->l->k == K::Field && clash(f.fx & ~unsigned(RH), v.fx)) {
                string q = "q" + std::to_string(++uid);
                X r = v;
                r.c = string(wasm ? "({auto*volatile " : "({auto*") + q + "=&" + f.c + ";*" + q + "=" + v.c + ";})", r.fx |= f.fx | WH, r.t = f.t;
                return r;
            }
            X r = v;
            r.c = "(" + f.c + "=" + v.c + ")", r.fx |= f.fx | WH;
            if (v.t->k == 'N') r.t = f.t;
            return r;
        }
        return modify(n->l, [&](const X& old) {
            X b = value(n->r);
            if (n->s == "+" && ref(old.t) && old.t != String_ && !unbox(old.t)) { X o = old; o.t = String_; return bin("+", o, b); }
            return bin(n->s, old, b);
        }, false);
    }
    X modify(N* l, const std::function<X(const X&)>& op, bool post) {
        Place p = place(l);
        X old;
        old.t = p.t;
        X r;
        r.t = p.t;
        if (p.v) {
            old.c = p.c, old.fx = RL;
            X v = op(old);
            X w = conv(v, p.t, true);
            r.fx = w.fx | RL | WL;
            if (post) {
                string o = "o" + std::to_string(++uid);
                r.c = "({" + vty(p.t) + " " + o + "=" + p.c + ";" + p.c + "=" + w.c + ";" + o + ";})";
            } else r.c = "(" + p.c + "=" + w.c + ")";
            return r;
        }
        string q = "q" + std::to_string(++uid), o = "o" + std::to_string(uid);
        old.c = o;
        X w = conv(op(old), p.t, true);
        r.fx = w.fx | p.fx | RH | WH;
        r.c = string(wasm ? "({auto*volatile " : "({auto*") + q + "=&" + p.c + ";" + vty(p.t) + " " + o + "=*" + q + ";*" + q + "=" + w.c + ";" + (post ? o : "*" + q) + ";})";
        return r;
    }
    X unary(N* n) {
        if (n->s == "++" || n->s == "--")
            return modify(n->l, [&](const X& o) { return bin(n->s.substr(1), unboxed(o), konst(int_const(1))); }, false);
        X x = unboxed(value(n->l));
        if (n->s == "!") {
            if (x.t->k != 'Z') err(n, "the operator ! does not take " + show(x.t));
            if (x.cv.t) return konst(int_const(!x.cv.i, 'Z'));
            x.c = "(!" + x.c + ")";
            return x;
        }
        if (x.t->k == 'Z') err(n, "the operator " + n->s + " does not take boolean");
        x = num_to(x, promote(x.t, I));
        if (n->s == "+") return x;
        const bool flt = x.t->k == 'F' || x.t->k == 'D';
        if (x.cv.t && flt && n->s == "-") { Const k = x.cv; k.d = -k.d; return konst(k); }
        if (n->s == "-") {
            if (flt) { x.c = "(-" + x.c + ")"; return x; }
            return bin("-", konst(int_const(0, x.t->k)), x);
        }
        return bin("^", x, konst(int_const(-1, x.t->k)));
    }

    // ---- arrays
    X new_array(T* a, const vector<X>& v) {  // {..} of type a
        X r;
        r.t = a, r.nn = true, r.fx = RH | allocates;
        bool consts = prim(a->e) && v.size() >= 8;
        for (const X& x : v) r.fx |= x.fx, consts &= x.cv.t != 0;
        const string e = cty(a->e), n = std::to_string(v.size()), i = std::to_string(++uid);
        if (consts) {
            r.c = "({static const " + e + " k" + i + "[]={";
            for (const X& x : v) r.c += x.c + ",";
            r.c += "};garrlit(" + array_id(a) + ",k" + i + "," + n + ");})";
            return r;
        }
        r.c = "({Ref a" + i + "=gnewarr<" + e + ">(" + array_id(a) + "," + n + ");";
        for (size_t k = 0; k < v.size(); ++k) r.c += "ad<" + e + ">(a" + i + ")[" + std::to_string(k) + "]=" + v[k].c + ";";
        r.c += "a" + i + ";})";
        return r;
    }
    X array_init(N* n, T* a) {
        if (!a || a->k != 'A') err(n, "{...} needs an array type");
        vector<X> v;
        for (N* q : n->c) v.push_back(conv(q->k == K::ArrInit ? array_init(q, a->e) : value(q, a->e), a->e));
        X r = new_array(erase(a), v);
        r.t = a;
        return r;
    }
    X array_new(N* n) {
        T* t = type(n->ty, sc, cls, cls->src);
        for (size_t i = 0; i < n->c.size() + n->n; ++i) t = arr(t);
        if (n->r) return array_init(n->r, t);
        vector<X> d;
        for (N* q : n->c) d.push_back(conv(value(q), I));
        X r;
        if (d.size() == 1) r = seq(d, t, RH | WH, [&](auto& c) { return "gnewarr<" + cty(t->e) + ">(" + array_id(erase(t)) + "," + c[0] + ")"; });
        else {
            string ids;
            T* q = erase(t);
            for (size_t i = 0; i < d.size(); ++i, q = q->e) ids += (i ? "," : "") + array_id(q);
            r = seq(d, t, RH | WH, [&](auto& c) {
                string s;
                for (auto& x : c) s += (s.empty() ? "" : ",") + x;
                return "({static const int i[]={" + ids + "};int d[]={" + s + "};gnewmulti(i,d," + std::to_string(c.size()) + ");})";
            });
        }
        r.nn = true;
        return r;
    }

    // ---- calls
    vector<X> arguments(const Call& c, const vector<N*>& args) {
        vector<X> v;
        const size_t fixed = c.spread ? c.m->ps.size() - 1 : args.size();
        for (size_t i = 0; i < fixed; ++i) at_pos = args[i]->pos, v.push_back(conv(value(args[i], c.formals[i]), c.formals[i]));
        if (c.spread) {
            vector<X> rest;
            for (size_t i = fixed; i < args.size(); ++i) rest.push_back(conv(value(args[i], c.formals[i]), c.formals[i]));
            v.push_back(new_array(erase(c.last), rest));
        }
        for (size_t i = 0; i < v.size(); ++i)  // (a null for a primitive has thrown by now; a wider one for a generic parameter is boxed)
            if (prim(v[i].t) && ref(c.m->ps[std::min(i, c.m->ps.size() - 1)])) v[i] = boxed(v[i], v[i].t);
        return v;
    }
    static string list(const vector<string>& c, size_t from = 0) {
        string s;
        for (size_t i = from; i < c.size(); ++i) s += (i > from ? "," : "") + c[i];
        return s;
    }
    X emit(const Call& c, const X* recv, const vector<N*>& args, bool direct) {
        Meth* m = c.m;
        // A method that only gives a constant: what it switches off is not part of the program then.
        if (args.empty() && m->name == "lookup" && m->cls->full == "java.lang.invoke.MethodHandles") {
            N* q = node(K::Call, nullptr, "lookupIn");
            N* l = node(K::ClassLit, nullptr);
            l->ty = type_node(mk('L', cls), nullptr), q->l = type_ref(mk('L', m->cls), nullptr), q->c = {l};
            return ex(q);
        }
        if (args.empty() && !user_src(m->cls) && !m->cls->d->bin && (m->is(Final | Private | Static) || m->cls->mods & Final) && m->d->body && m->d->body->c.size() == 1
            && m->d->body->c[0]->k == K::Return && m->d->body->c[0]->l && m->d->body->c[0]->l->k == K::Lit && m->d->body->c[0]->l->lit != 'n' && (!recv || !(recv->fx & (WL | WH))))
            return conv(lit(m->d->body->c[0]->l), m->ret);
        bool open = false;
        for (T* p : m->tp) open |= mentions(m->ret, p);
        if (dry) {  // (its type is all that is asked for)
            X r;
            r.c = "call", r.t = c.ret, r.fx = RH | WH, r.pkg = open ? "generic" : "";
            return r;
        }
        vector<X> v = arguments(c, args);
        T* t = c.ret;
        X r;
        if (m->is(Static)) {
            reach(m);
            string i = init_class(m->cls);
            r = seq(v, t, RH | WH, [&](auto& a) { return i.empty() ? m->c + "(" + list(a) + ")" : "(" + i + m->c + "(" + list(a) + "))"; });
            if (recv && recv->fx & (WL | WH)) r.c = "(" + recv->c + "," + r.c + ")";
        } else {
            v.insert(v.begin(), *recv);
            const bool fixed = direct || m->is(Private | Final) || m->cls->mods & Final;
            if (fixed) reach(m);
            else virt(m);
            r = seq(v, t, RH | WH, [&](auto& a) {
                string q = fixed ? nnc(*recv, a[0]) : a[0];
                return (fixed ? "" : "V_") + m->c + "(" + q + (a.size() > 1 ? "," : "") + list(a, 1) + ")";
            });
        }
        r = generic_result(r, m->ret);
        r.pkg = open ? "generic" : "";
        return r;
    }
    static bool mentions(T* t, T* v) {
        if (!t) return false;
        if (t == v) return true;
        for (T* x : t->a) if (mentions(x, v)) return true;
        return mentions(t->e, v);
    }
    X call(N* n, T* want) {
        const string& s = n->s;
        if (!n->l) {
            for (Cls* c = cls; c; c = c->outer) {
                const auto& ms = methods(c, s);
                if (ms.empty()) continue;
                Call r = resolve(n, ms, self_t(c), n->c, want, n->d, s);
                if (r.m->is(Static)) return emit(r, nullptr, n->c, false);
                X o;
                o.c = level(c, n), o.t = self_t(c), o.nn = true;
                return emit(r, &o, n->c, false);
            }
            vector<Meth*> ms;
            for (auto& [i, star] : cls->src->static_imports) {
                string k = i;
                if (!star) {
                    size_t d = i.rfind('.');
                    if (i.substr(d + 1) != s) continue;
                    k = i.substr(0, d);
                }
                if (Cls* c = find(k)) for (Meth* m : methods(c, s)) if (m->is(Static)) ms.push_back(m);
            }
            if (ms.empty()) err(n, "cannot find the method " + s);
            return emit(resolve(n, ms, nullptr, n->c, want, n->d, s), nullptr, n->c, false);
        }
        if (n->l->k == K::Name && n->l->s == "super") {
            X o;
            o.c = self(n), o.t = self_t(cls), o.nn = true;
            T* site = cls->sup ? cls->sup : Object_;
            vector<Meth*> ms = methods(site->c, s);
            if (ms.empty()) for (T* i : cls->ifs) for (Meth* m : methods(i->c, s)) ms.push_back(m);
            if (ms.empty()) err(n, "the superclass has no method " + s);
            Call r = resolve(n, ms, self_t(cls), n->c, want, n->d, s);
            if (Meth* q = implementation(site->c, r.m)) sig(q), r.m = q;
            return emit(r, &o, n->c, true);
        }
        if (n->l->k == K::Field && n->l->s == "super") {
            X q = ex(n->l->l);
            X o;
            if (q.kind != 't') err(n, "expected a type before '.super'");
            o.nn = true;
            if (q.t->c->iface) {
                o.c = self(n), o.t = self_t(cls);
                return emit(resolve(n, methods(q.t->c, s), self_t(cls), n->c, want, n->d, s), &o, n->c, true);
            }
            o.c = level(q.t->c, n), o.t = self_t(q.t->c);
            Call r = resolve(n, methods(q.t->c->sup->c, s), self_t(q.t->c), n->c, want, n->d, s);
            if (Meth* k = implementation(q.t->c->sup->c, r.m)) sig(k), r.m = k;
            return emit(r, &o, n->c, true);
        }
        X l;
        { Probe p(probe_, false); l = ex(n->l); }
        if (l.kind == 'p') err(n->l, "cannot find '" + l.pkg + "'");
        if (l.kind == 't') {
            vector<Meth*> ms;
            for (Meth* m : methods(l.t->c, s)) if (m->is(Static)) ms.push_back(m);
            if (ms.empty()) err(n, "the class " + show(l.t) + " has no static method " + s);
            return emit(resolve(n, ms, l.t, n->c, want, n->d, s), nullptr, n->c, false);
        }
        if (prim(l.t)) err(n, "a " + show(l.t) + " has no methods");
        if (l.t->k == 'V') err(n, "this has no value (void), so no method " + s);
        if (l.t->k == 'A' && s == "clone") {
            X r = l;
            r.c = "arrclone(" + l.c + ")", r.fx |= RH | WH, r.nn = true;
            return r;
        }
        T* site = up(l.t);
        vector<Meth*> ms;
        if (site->k == '&' || (site->k == 'T' && site->bounds.size() > 1)) {
            for (T* b : site->k == '&' ? site->a : site->bounds) for (Meth* m : methods(erase(b)->c, s)) ms.push_back(m);
        } else {
            T* e = site;
            while (e->k == 'T') e = bound(e);
            if (e->k == '&') { for (T* b : e->a) for (Meth* m : methods(erase(b)->c, s)) ms.push_back(m); }
            else ms = methods(e->k == 'L' ? e->c : Object_->c, s);
        }
        if (ms.empty()) err(n, "a " + show(l.t) + " has no method " + s);
        Call r = resolve(n, ms, site, n->c, want, n->d, s);
        if (s == "getClass" && n->c.empty()) r.ret = mk('L', need("java.lang.Class"), {wild('e', erase(site))}), all_used();
        return emit(r, &l, n->c, false);
    }
    void all_used() { if (!dry) make(need("java.lang.Class")); }

    // ---- new
    void need_ctors(Cls* c) {
        if (!c->ctors.empty() || c->iface || c->anon) return;
        MethodDecl* d = new MethodDecl;
        d->name = "<init>", d->body = new N{K::Block}, d->pos = c->d->pos;
        c->ctors.push_back(new Meth{"<init>", "M_" + c->c + "_new", c, d, 0});
    }
    std::unordered_map<Meth*, Meth*> anon_super;  // the constructor an anonymous class passes its arguments to
    Meth* anon_ctor(Cls* c, Meth* super, const vector<T*>& ps) {
        MethodDecl* d = new MethodDecl;
        d->name = "<init>", d->body = new N{K::Block}, d->pos = c->d->pos;
        N* call = node(K::CtorCall, d->body, "super");
        for (size_t i = 0; i < ps.size(); ++i) {
            N* p = node(K::Param, nullptr, "p" + std::to_string(i));
            p->ty = type_node(ps[i], nullptr);
            d->params.push_back(p), call->c.push_back(node(K::Name, nullptr, p->s));
        }
        if (super) { N* s = node(K::ExprS, nullptr); s->l = call; d->body->c.push_back(s); }
        Meth* m = new Meth{"<init>", "M_" + c->c + "_new", c, d, 0};
        c->ctors.push_back(m);
        if (super) anon_super[m] = super;
        return m;
    }
    X outer_of(Cls* c, N* given, N* at) {  // the enclosing instance a new object of class c gets
        if (given) { X o = value(given); o.c = nn(o), o.nn = true; return o; }
        X o;
        o.nn = true, o.t = Object_;
        if (c->local) { o.c = level(c->outer, at); return o; }
        for (Cls* k = cls; k; k = k->outer)
            if (sub(mk('L', k), mk('L', c->outer))) { o.c = level(k, at); return o; }
        err(at, "a " + c->simple + " needs an instance of " + c->outer->simple);
    }
    X new_(N* n, T* want) {
        T* t;
        if (n->l) {
            X o = type_x(n->l);
            Cls* m = member_type(erase(o.t)->c, n->ty->s);
            if (!m) err(n, "a " + show(o.t) + " has no class " + n->ty->s);
            vector<T*> a;
            for (N* q : n->ty->c) a.push_back(type(q, sc, cls, cls->src));
            t = mk('L', m, a, o.t->k == 'L' && !o.t->a.empty() ? o.t : nullptr);
        } else t = type(n->ty, sc, cls, cls->src);
        if (t->k != 'L') err(n, "a " + show(t) + " cannot be made with new");
        Cls* c = t->c;
        header(c);
        const bool diamond = n->ty->mods & Diamond;
        if (!n->cls && (c->iface || c->mods & Abstract)) err(n, show(t) + " is abstract: it cannot be made with new");
        need_ctors(c);
        Call r;
        if (!c->iface) {
            vector<Meth*> cs;
            for (Meth* m : c->ctors) if (!m->is(Private) || top(c) == top(cls)) cs.push_back(m);
            if (c->d->bin && c->outer && !(c->mods & Static)) {  // (the object around it is its first argument)
                N* q = new N(*n);
                q->c.insert(q->c.begin(), n->l ? n->l : node(K::Name, n, "this")), q->l = nullptr;
                n = q;
            }
            r = resolve(n, cs, diamond ? self_t(c) : t, n->c, want, {}, "new " + c->simple, diamond ? self_t(c) : nullptr);
            if (diamond) t = r.ret;
        } else if (diamond) t = want && !has_infer(want) && want->k == 'L' ? (want->c == c ? want : as_super(want, c) ? as_super(want, c) : mk('L', c)) : mk('L', c);
        X x;
        x.t = t, x.nn = true, x.fx = RH | WH;
        if (dry) { x.c = "new"; return x; }
        Meth* ctor = r.m;
        vector<X> v;
        if (n->mods & EnumConst) {
            X a = konst([&] { Const k; k.t = 's', k.s = utf16(n->s); return k; }()), b = konst(int_const(n->n));
            v = {a, b};
        }
        Cls* k = c;
        vector<X> args = ctor ? arguments(r, n->c) : vector<X>();
        if (n->cls) {
            if (t->k == 'L' && !t->a.empty()) {
                vector<T*> a;
                for (T* q : t->a) a.push_back(q->k == 'W' ? up(q) : q);
                t = mk('L', t->c, a);
            }
            k = local_class(n->cls, t, n->mods & EnumConst ? true : fn->stat);
            if (n->mods & EnumConst) k->mods |= Static;
            vector<T*> ps;
            for (size_t i = 0; i < args.size(); ++i) ps.push_back(erase(ctor->ps[i]));
            ctor = anon_ctor(k, ctor, ps);
        }
        if (k->inner) v.push_back(outer_of(k, n->cls ? nullptr : n->l, n));
        for (Var* q : k->caps) { X y; y.c = var_code(q), y.t = q->t, y.fx = RL; v.push_back(y); }
        v.insert(v.end(), args.begin(), args.end());
        if (!dry) make(k), reach(ctor), factories.insert(ctor);
        string i = init_class(k);
        X q = seq(v, t, RH | WH, [&](auto& a) { return i.empty() ? "K_" + ctor->c + "(" + list(a) + ")" : "(" + i + "K_" + ctor->c + "(" + list(a) + "))"; });
        q.nn = true;
        return q;
    }

    // The declarations of a function's variables, without those its code never mentions.
    static string declared(const string& decls, const string& code) {
        string o;
        for (size_t at = 0; at < decls.size();) {
            const size_t e = decls.find('\n', at), b = decls.find("{}", at), n = decls.rfind(' ', b) + 1;
            const string name = decls.substr(n, b - n);
            bool used = false;
            for (size_t k = code.find(name); k != string::npos && !used; k = code.find(name, k + 1))
                used = k + name.size() == code.size() || !isdigit((unsigned char)code[k + name.size()]);
            if (used) o += decls.substr(at, e + 1 - at);
            at = e + 1;
        }
        return o;
    }

    // ---- lambdas
    void lambda_body(N* l, const vector<T*>& ps, T* ret, T* want, string& body, vector<X>& rets) override {
        Saved s(*this);
        Fn* f = new Fn;
        f->parent = fn, f->cls = cls, f->stat = fn->stat, f->lambda = true, f->ret = ret, f->rets = &rets;
        if (dry) epoch = enter_epoch(l, ps);
        fn = f;
        push();
        string params, keep;
        for (size_t i = 0; i < l->c.size(); ++i) {
            T* t = l->c[i]->ty ? type(l->c[i]->ty, sc, cls, cls->src) : i < ps.size() ? ps[i] : Object_;
            Var* v = new Var{l->c[i]->s, mangle(l->c[i]->s) + "_" + std::to_string(++uid), t, f};
            sc->v[v->name] = v;
            params += "," + cty(t) + " " + v->c + (ref(t) ? "_p" : "");
            if (ref(t)) keep += "[[maybe_unused]] Ref " + v->c + "=" + v->c + "_p;";
        }
        string code;
        out = &code;
        lambda_want = want;
        if (l->mods & BlockBody) {
            T* keep = lambda_want;
            stmt(l->l);
            lambda_want = keep;
        } else if (ret && ret->k == 'V') {
            X x = ex(l->l);
            if (x.kind != 'v') err(l->l, "expected an expression");
            code += x.c + ";\n";
        } else {
            X x = value(l->l, want);
            if (ret) code += "return " + conv(x, ret).c + ";\n";
            x.c.clear();
            rets.push_back(x);
        }
        if (dry) return;
        const string n = "L" + std::to_string(++uid);
        last_lambda = n, last_fn = f;
        string pre;
        if (f->self_used || !f->caps.empty()) pre += "Ref ls=self;";
        for (Var* v : f->caps) pre += "[[maybe_unused]] " + vty(v->t) + " " + v->c + "=((C_" + n + "*)ls)->c_" + v->c + ";";
        if (f->self_used) pre += "self=((C_" + n + "*)ls)->o0;";
        body = "static " + cty(ret) + " M_" + n + "(O* self_p" + params + "){\n[[maybe_unused]] Ref self=self_p;" + keep + pre + "\n" + declared(f->decls, code) + code;
        if (ret->k != 'V') body += "__builtin_unreachable();\n";
        body += "}\n";
        protos += "static " + cty(ret) + " M_" + n + "(O* self" + params + ");\n";
    }
    T* lambda_want = nullptr;
    string last_lambda;
    Fn* last_fn = nullptr;
    X lambda(N* n, T* want) {
        if (!want) err(n, "the type of this lambda cannot be told from here");
        FnT ft = fn_type(want);
        if (!ft.m) err(n, "a " + show(want) + " is not a functional interface, so it cannot be a lambda");
        if (ft.ps.size() != n->c.size()) err(n, "this lambda has " + std::to_string(n->c.size()) + " parameters where " + show(want) + " has " + std::to_string(ft.ps.size()));
        X x;
        x.t = want, x.nn = true, x.fx = RH | RL | allocates;
        if (dry) { x.c = "lambda"; return x; }
        string body;
        vector<X> rets;
        lambda_body(n, ft.ps, ft.ret, ft.ret->k == 'V' ? nullptr : ft.ret, body, rets);
        bodies += body;
        const string name = last_lambda;
        Fn* f = last_fn;
        Cls* c = new Cls;
        c->full = c->binary = cls->binary + "$$Lambda", c->simple = "$$Lambda", c->c = name, c->lambda = true, c->header = 2, c->src = cls->src, c->outer = nullptr;
        c->sup = Object_, c->caps = f->caps, c->inner = f->self_used;
        T* e = erase(want->k == '&' ? want->a[0] : want);
        if (want->k == '&') { for (T* q : want->a) c->ifs.push_back(erase(q)); }
        else c->ifs.push_back(e);
        Meth* m = new Meth{"lambda", "M_" + name, c, nullptr, 0};
        m->resolved = m->reached = true, m->ps = ft.m->ps, m->ret = ft.m->ret;
        c->ctors.push_back(m);
        make(c);
        if (f->caps.empty() && !f->self_used) { x.c = "((O*)&LO_" + name + ")"; return x; }
        string q = "l" + std::to_string(++uid);
        x.c = "({Ref " + q + "=gmk_obj(sizeof(C_" + name + "),ID_" + name + ");";
        if (f->self_used) x.c += "((C_" + name + "*)" + q + ")->o0=" + self(n) + ";";
        for (Var* v : f->caps) x.c += "((C_" + name + "*)" + q + ")->c_" + v->c + "=" + var_code(v) + ";";
        x.c += q + ";})";
        return x;
    }
    // X::m as the lambda it stands for.
    N* unfold(N* r, const vector<T*>& ps) override {
        N*& l = unfolded[{r, ps}];
        if (l) return l;
        l = node(K::Lambda, r);
        vector<N*> args;
        for (size_t i = 0; i < ps.size(); ++i) {
            N* p = node(K::Param, r, "$" + std::to_string(i));
            l->c.push_back(p), args.push_back(node(K::Name, r, p->s));
        }
        T* t = ref_type(r);
        if (r->s == "new") {
            if (!t) err(r, "expected a type before '::new'");
            if (t->k == 'A') {
                N* a = node(K::NewArr, r);
                a->ty = type_node(t->e, r), a->c = args;
                l->l = a;
                return l;
            }
            N* q = node(K::New, r);
            q->ty = type_node(t, r), q->c = args;
            header(t->c);
            if (t->a.empty() && !t->c->tp.empty()) q->ty->mods |= Diamond;
            l->l = q;
            return l;
        }
        N* c = node(K::Call, r, r->s);
        l->l = c, c->c = args, c->d = r->d;
        if (!t) { c->l = r->l; return l; }
        T* site = up(t);
        const vector<Meth*>& ms = methods(erase(site)->k == 'L' ? erase(site)->c : Object_->c, r->s);
        if (ms.empty()) err(r, "the class " + show(t) + " has no method " + r->s);
        vector<Meth*> st, in;
        for (Meth* m : ms) (m->is(Static) ? st : in).push_back(m);
        int phase;
        vector<N*> none(ps.size(), nullptr);
        Meth* s = st.empty() ? nullptr : pick(st, t, ps, none, phase);
        int sp = s ? phase : 9;
        Meth* i = in.empty() || ps.empty() ? nullptr : pick(in, t, vector<T*>(ps.begin() + 1, ps.end()), vector<N*>(ps.size() - 1, nullptr), phase);
        if (i && !(sub(erase(ps[0]), erase(t)) || sub(erase(t), erase(ps[0])))) i = nullptr;
        if (!s && !i) err(r, show(t) + "::" + r->s + " does not match " + shown_args(ps));
        if (i && (!s || phase < sp)) {
            c->c.erase(c->c.begin());
            c->l = args[0];
            if (prim(ps[0]) || !sub(ps[0], erase(t))) {
                N* k = node(K::Cast, r);
                k->ty = type_node(t, r), k->l = args[0], c->l = k;
            }
        } else c->l = type_ref(t, r);
        return l;
    }
    std::unordered_map<const N*, T*> type_names;
    N* type_ref(T* t, N* at) { N* n = node(K::ClassLit, at, "type"); type_names[n] = t; return n; }
    X method_ref(N* n, T* want) {
        if (!want) err(n, "the type of this method reference cannot be told from here");
        FnT ft = fn_type(want);
        if (!ft.m) err(n, "a " + show(want) + " is not a functional interface");
        if (dry) { X x; x.t = want, x.c = "ref", x.nn = true; return x; }
        const bool plain = n->ty || (n->l->k == K::Name && (n->l->s == "this" || n->l->s == "super")) || ref_type(n);
        if (plain) return lambda(unfold(n, ft.ps), want);
        X o = value(n->l);
        Saved s(*this);
        push();
        Var* v = declare("$r" + std::to_string(++uid), o.t);
        N* q = new N(*n);
        q->l = node(K::Name, n, v->name);
        X l = lambda(unfold(q, ft.ps), want);
        l.c = "(" + v->c + "=" + nn(o) + "," + l.c + ")", l.fx |= o.fx | WL;
        return l;
    }

    // ---- patterns and switches
    string pattern(N* p, const string& v, T* vt, bool nested) {
        if (p->k == K::PAny) return "true";
        if (p->k == K::PType) {
            T* t = p->ty ? type(p->ty, sc, cls, cls->src) : vt;
            if (t->k == 'L' && t->a.empty() && vt->k == 'L' && !prim(t)) { header(t->c); if (!t->c->tp.empty() && as_super(vt, t->c)) t = as_super(vt, t->c); }
            Var* x = declare(p->s, t);
            string b = "((" + x->c + "=" + v + "),true)";
            if (prim(t) || !p->ty || (nested && sub(vt, erase(t)))) return b;
            return "(is_" + test(t) + "(" + v + ")&&" + b + ")";
        }
        T* t = type(p->ty, sc, cls, cls->src);
        if (t->k != 'L' || !t->c->d || t->c->d->kind != ClassDecl::Record) err(p, "a " + show(t) + " is not a record");
        if (t->a.empty() && vt->k == 'L') { if (T* q = as_super(vt, t->c)) t = q; else t = narrowed(t->c, vt); }
        if (t->c->d->comps.size() != p->c.size()) err(p, "the record " + show(t) + " has " + std::to_string(t->c->d->comps.size()) + " components, not " + std::to_string(p->c.size()));
        string s = "(is_" + test(t) + "(" + v + ")";
        for (size_t i = 0; i < p->c.size(); ++i) {
            if (p->c[i]->k == K::PAny) continue;
            Meth* m = methods(t->c, t->c->d->comps[i]->s)[0];
            for (Meth* q : methods(t->c, t->c->d->comps[i]->s)) if (q->d->params.empty()) m = q;
            sig(m), reach(m);
            T* ct = up(member_of(t, m->cls, m->ret));
            string c = temp(ct);
            X x;
            x.c = m->c + "(" + v + ")", x.t = ct;
            s += "&&((" + c + "=" + generic_result(x, m->ret).c + "),true)&&" + pattern(p->c[i], c, ct, true);
        }
        return s + ")";
    }
    T* narrowed(Cls* c, T* vt) {  // a generic subclass seen from a superclass' arguments
        T* s = as_super(self_t(c), vt->c);
        if (!s || s->a.size() != vt->a.size()) return mk('L', c);
        Sub m;
        for (size_t i = 0; i < s->a.size(); ++i) if (s->a[i]->k == 'T') m[s->a[i]] = up(vt->a[i]);
        return subst(self_t(c), m);
    }
    void switch_code(N* n, T* t, vector<X>* yields, const string& result) {
        X v = value(n->l);
        T* vt = v.t;
        bool pat = false, null_case = false, has_default = false;
        for (N* c : n->c) {
            has_default |= (c->mods & HasDefault) != 0;
            for (N* q : c->c) pat |= q->k == K::PType || q->k == K::PRec, null_case |= q->k == K::Lit && q->lit == 'n';
            for (N* q : c->c) has_default |= q->k == K::PType && !c->x && q->ty && sub(erase(vt), erase(type(q->ty, sc, cls, cls->src)));
        }
        Cls* ec = erase(vt)->k == 'L' ? erase(vt)->c : nullptr;
        const bool en = ec && ec->d && ec->d->kind == ClassDecl::Enum;
        const string id = std::to_string(++uid);
        push();
        Jump j{'S', int(uid), {}};
        if (yields) j.kind = 'X', j.t = t, j.yields = yields;
        if (!pending_labels.empty() && !yields) j.labels = pending_labels, pending_labels.clear();
        vector<vector<string>> labels(n->c.size());
        vector<Scope*> bound_(n->c.size(), nullptr);  // the variables of each case's patterns
        string select;
        if (!pat && !null_case && (prim(vt) || unbox(vt))) {
            select = unboxed(v).c;
            T* pt = unbox(vt);
            for (size_t i = 0; i < n->c.size(); ++i)
                for (N* q : n->c[i]->c) {
                    X k = value(q);
                    if (!k.cv.t || k.cv.t == 's') err(q, "a case needs a constant");
                    labels[i].push_back(const_code(convert(k.cv, pt->k == 'C' ? 'C' : 'I')));
                }
        } else if (!pat && en) {
            use(ec);
            Cls* e = need("java.lang.Enum");
            string o = temp(v.t, "s");
            *out += o + "=" + v.c + ";\n";
            X ox;
            ox.c = o, ox.t = vt;
            select = (null_case ? o + "==nullptr?-1:" : "") + obj(e, null_case ? o : nn(ox)) + "->f_ordinal";
            use(e);
            for (size_t i = 0; i < n->c.size(); ++i)
                for (N* q : n->c[i]->c) {
                    if (q->k == K::Lit) { labels[i].push_back("-1"); continue; }
                    auto& cs = ec->d->consts;
                    auto f = std::find(cs.begin(), cs.end(), q->s);
                    if (f == cs.end()) err(q, "the enum " + ec->simple + " has no constant " + q->s);
                    labels[i].push_back(std::to_string(f - cs.begin()));
                }
        } else {
            string o = temp(v.t, "s"), k = temp(I, "k");
            *out += o + "=" + v.c + ";\n" + k + "=-1;\n";
            if (!null_case) *out += "nn(" + o + ");\n";
            bool first = true;
            for (size_t i = 0; i < n->c.size(); ++i) {
                Scope* around = sc;
                bound_[i] = push();
                for (N* q : n->c[i]->c) {
                    string test_;
                    if (q->k == K::Lit && q->lit == 'n') test_ = o + "==nullptr";
                    else if (q->k == K::PType || q->k == K::PRec || q->k == K::PAny) test_ = pattern(q, o, vt, false);
                    else if (en && q->k == K::Name) { X c = field_x(field(ec, q->s), nullptr, nullptr, q); test_ = o + "==" + c.c; }
                    else {
                        X c = value(q);
                        if (c.cv.t == 's') test_ = "streq(" + o + "," + c.c + ")", use(String_->c);
                        else if (c.cv.t) test_ = "(is_" + test(box(c.t)) + "(" + o + ")&&" + bin("==", unboxed(conv([&] { X y; y.c = o, y.t = vt; return y; }(), box(c.t), true)), c).c + ")";
                        else test_ = o + "==" + c.c;
                    }
                    if (n->c[i]->x) test_ += "&&" + unboxed(value(n->c[i]->x)).c;
                    *out += (first ? "if(" : "else if(") + test_ + ")" + k + "=" + std::to_string(i) + ";\n";
                    first = false;
                }
                sc = around;
            }
            for (size_t i = 0; i < n->c.size(); ++i) if (!n->c[i]->c.empty()) labels[i].push_back(std::to_string(i));
            select = k;
        }
        fn->jumps.push_back(j);
        *out += "switch(" + select + "){\n";
        bool dflt = false;
        for (size_t i = 0; i < n->c.size(); ++i) {
            N* c = n->c[i];
            for (string& l : labels[i]) *out += "case " + l + ":";
            if (c->mods & HasDefault) *out += "default:", dflt = true;
            *out += "{\n";
            Scope* around = sc;
            if (bound_[i]) for (auto& [name, v] : bound_[i]->v) { if (sc == around) push(); sc->v[name] = v; }
            Scope* inner_ = sc;
            if (c->mods & Arrow) push();
            for (N* s : c->d) {
                if (yields && s->k == K::ExprS && s->mods & Arrow) yield(s->l);
                else stmt(s);
            }
            if (c->mods & Arrow) {
                sc = inner_;
                if (!yields) *out += "break;\n";
            }
            if (inner_ != around) sc = around;
            *out += "}\n";
        }
        if (yields && !dflt) *out += "default: throw_match();\n";
        *out += "}\n";
        if (fn->jumps.back().brk) *out += "brk_" + std::to_string(j.id) + ":;\n";
        fn->jumps.pop_back();
        sc = sc->up;
        (void)result, (void)has_default;
    }
    std::unordered_map<int, string> yield_into;
    void yield(N* e) {
        int i = int(fn->jumps.size()) - 1;
        while (i >= 0 && fn->jumps[i].kind != 'X') --i;
        if (i < 0) err(e, "a yield outside of a switch expression");
        T* t = fn->jumps[i].t;
        X x = value(e, t);
        if (x.t->k != 'V' || !t) fn->jumps[i].yields->push_back(x);
        if (!t) return;  // (only its type is wanted)
        *out += yield_into[fn->jumps[i].id] + "=" + conv(x, t).c + ";\n";
        jump('y', "");
    }
    X switch_x(N* n, T* want) {
        T* t = want && !has_infer(want) && want->k != 'V' ? want : nullptr;
        if (!t || prim(t) || unbox(t)) {
            Dry d(*this);
            Saved s(*this);
            auto jumps = fn->jumps;
            string sink;
            out = &sink;
            vector<X> ys;
            switch_code(n, nullptr, &ys, "");
            fn->jumps = jumps;
            T* own = ys.empty() ? (want ? want : Object_) : join(ys);
            t = own;
        }
        X x;
        x.t = t, x.fx = RL | WL | RH | WH;
        if (dry) { x.c = "switch"; return x; }
        string r = temp(t, "y"), code;
        Saved s(*this);
        out = &code;
        vector<X> ys;
        yield_into[uid + 1] = r;
        switch_code(n, t, &ys, r);
        x.c = "({" + code + r + ";})";
        return x;
    }

    X ex(N* n, T* want = nullptr) override {
        at_pos = n->pos;
        switch (n->k) {
            case K::Lit: return lit(n);
            case K::Name: return name_x(n);
            case K::Field: return field_ex(n);
            case K::Call: { X x = call(n, want); at_pos = n->pos; return x; }
            case K::New: return new_(n, want);
            case K::NewArr: return array_new(n);
            case K::ArrInit: return array_init(n, want);
            case K::Index: {
                Place p = place(n);
                X x;
                x.c = p.c, x.t = p.t, x.fx = p.fx;
                return x;
            }
            case K::Un: return unary(n);
            case K::Post: return modify(n->l, [&](const X& o) { return bin(n->s.substr(1), unboxed(o), konst(int_const(1))); }, true);
            case K::Assign: return assign(n);
            case K::Bin: {
                if (n->s == "&&" || n->s == "||") {
                    X a = unboxed(value(n->l));
                    if (a.cv.t && (a.cv.i != 0) == (n->s == "||")) return a;
                    X b = unboxed(value(n->r));
                    if (a.t->k != 'Z' || b.t->k != 'Z') err(n, "the operator " + n->s + " does not take " + show(a.t) + " and " + show(b.t));
                    if (a.cv.t) return b;
                    X r;
                    r.t = Z, r.c = "(" + a.c + n->s + b.c + ")", r.fx = a.fx | b.fx;
                    return r;
                }
                X a = value(n->l), b = value(n->r);
                at_pos = n->pos;
                return bin(n->s, a, b);
            }
            case K::Cond: {
                X c = unboxed(value(n->l));
                if (c.t->k != 'Z') err(n->l, "a condition is a boolean, not " + show(c.t));
                if (c.cv.t && !functional(n)) { X x = value(c.cv.i ? n->r : n->x, want); X o = type_x(c.cv.i ? n->x : n->r, want); if (x.cv.t && o.t == x.t) return x; T* t = join({x, o}); if (ref(t) && want && ref(want) && !has_infer(want)) t = want; return conv(x, t); }
                X r;
                if (functional(n)) {
                    X a = ex(n->r, want), b = ex(n->x, want);
                    r.t = want, r.c = "(" + c.c + "?" + a.c + ":" + b.c + ")", r.fx = c.fx | a.fx | b.fx;
                    return r;
                }
                T* w = want && ref(want) && want->k != 'V' ? want : nullptr;
                X a = value(n->r, w), b = value(n->x, w);
                T* t = join({a, b});
                if (w && !prim(t) && !has_infer(w)) t = w;
                a = conv(a, t), b = conv(b, t);
                auto cast = [&](const X& x) { return ref(t) ? "(O*)" + x.c : x.c; };
                r.t = t, r.c = "(" + c.c + "?" + cast(a) + ":" + cast(b) + ")", r.fx = c.fx | a.fx | b.fx;
                return r;
            }
            case K::Cast: {
                T* t = type(n->ty, sc, cls, cls->src);
                if (functional(n->l)) return ex(n->l, t);
                X x = value(n->l, t);
                at_pos = n->pos;
                if (ref(t) && ref(x.t) && !sub(erase(x.t), erase(t)) && simple(x.t) && simple(t) && x.t->k == 'L' && t->k == 'L' && !x.t->c->iface && !t->c->iface && !sub(erase(t), erase(x.t)))
                    err(n, "incompatible types: a " + show(x.t) + " is never a " + show(t));
                X r = conv(x, t, true);
                if (ref(t)) r.parts.clear(), r.pkg.clear();
                return r;
            }
            case K::InstOf: {
                X x = unchecked(value(n->l)), r;
                if (prim(x.t)) err(n, "instanceof needs an object");
                r.t = Z;
                if (n->ty) { r.c = "is_" + test(type(n->ty, sc, cls, cls->src)) + "(" + x.c + ")", r.fx = x.fx; return r; }
                string v = temp(x.t, "i");
                r.c = "(" + v + "=" + x.c + "," + pattern(n->r, v, x.t, false) + ")", r.fx = x.fx | RL | WL;
                return r;
            }
            case K::Lambda: return lambda(n, want);
            case K::MRef: return method_ref(n, want);
            case K::Switch: return switch_x(n, want);
            case K::ClassLit: {
                X x;
                if (auto i = type_names.find(n); i != type_names.end()) { x.kind = 't', x.t = i->second; return x; }
                T* t = type(n->ty, sc, cls, cls->src);
                x.t = mk('L', need("java.lang.Class"), {t->k == 'V' ? Object_ : box(erase(t))}), x.nn = true;
                all_used();
                x.c = "class_obj(" + type_id(t) + ")";
                return x;
            }
            default: err(n, "this is not an expression");
        }
    }
    std::set<Cls*> enum_lits;

    // ---- statements
    vector<string> pending_labels;
    void jump(char what, const string& label) {
        for (int i = int(fn->jumps.size()) - 1; i >= 0; --i) {
            Jump& j = fn->jumps[i];
            const string id = std::to_string(j.id);
            if (j.kind == 'F') {
                size_t k = 0;
                while (k < j.exits.size() && j.exits[k] != std::make_pair(what, label)) ++k;
                if (k == j.exits.size()) j.exits.push_back({what, label});
                *out += "act_" + id + "=" + std::to_string(k + 2) + "; goto fin_" + id + ";\n";
                return;
            }
            const bool named = std::find(j.labels.begin(), j.labels.end(), label) != j.labels.end();
            if ((what == 'b' && (label.empty() ? j.kind == 'L' || j.kind == 'S' : named)) || (what == 'y' && j.kind == 'X')) {
                j.brk = true;
                *out += "goto brk_" + id + ";\n";
                return;
            }
            if (what == 'c' && j.kind == 'L' && (label.empty() || named)) {
                j.cnt = true;
                *out += "goto cnt_" + id + ";\n";
                return;
            }
        }
        if (what == 'r') { *out += fn->ret && fn->ret->k != 'V' ? "return rv;\n" : "return;\n"; return; }
        if (dry) return;
        err(what == 'c' ? "a continue outside of a loop" : label.empty() ? "a break outside of a loop or switch" : "there is no label " + label);
    }
    bool in_finally() { for (Jump& j : fn->jumps) if (j.kind == 'F') return true; return false; }
    Jump& loop() {
        fn->jumps.push_back({'L', ++uid, pending_labels});
        pending_labels.clear();
        return fn->jumps.back();
    }
    void end_body() { if (fn->jumps.back().cnt) *out += "cnt_" + std::to_string(fn->jumps.back().id) + ":;\n"; }
    void end_loop() {
        if (fn->jumps.back().brk) *out += "brk_" + std::to_string(fn->jumps.back().id) + ":;\n";
        fn->jumps.pop_back();
    }
    string cond(N* n) {
        X x = unboxed(value(n));
        if (x.t->k != 'Z') err(n, "a condition is a boolean, not " + show(x.t));
        return x.c;
    }
    void discard(N* e) {  // an expression for what it does
        X x;
        if (e->k == K::Post) {  // (its value is not used)
            N q = *e;
            q.k = K::Un;
            x = ex(&q);
        } else x = ex(e, nullptr);
        if (x.kind != 'v') err(e, x.kind == 'p' ? "cannot find '" + x.pkg + "'" : "this is not a statement");
        *out += unchecked(x).c + ";\n";
    }
    static bool matches_when_false(N* c) { return c->k == K::Un ? c->s == "!" : c->k == K::Bin && c->s == "||" && (matches_when_false(c->l) || matches_when_false(c->r)); }
    void stmt(N* n) {
        at_pos = n->pos;
        switch (n->k) {
            case K::Empty: case K::Assert: return;
            case K::Block: {
                Scope* keep = sc;
                push();
                *out += "{\n";
                for (N* s : n->c) {
                    if (dry || !user_src(cls)) { stmt(s); continue; }
                    Fn* f = fn;
                    Scope* in = sc;
                    string* o = out;
                    const size_t jumps = fn->jumps.size();
                    try { stmt(s); } catch (const Failure& e) {
                        fn = f, sc = in, out = o;
                        fn->jumps.resize(jumps);
                        bool follows = false;
                        for (const string& u : unknown) follows |= e.text == "cannot find '" + u + "'";
                        if (!follows) failures.push_back(e);
                        if (s->k == K::Local)
                            for (N* v : s->c)
                                if (!sc->v.contains(v->s)) {
                                    T* t = nullptr;
                                    if (v->ty) try { t = type(v->ty, sc, cls, cls->src); } catch (const Failure&) {}
                                    if (t) declare(v->s, t);
                                    else unknown.insert(v->s);
                                }
                    }
                }
                *out += "}\n";
                sc = keep;
                return;
            }
            case K::Local:
                for (N* v : n->c) {
                    T* t;
                    X x;
                    if (!v->ty) {
                        if (!v->r) err(v, "'var' needs a value");
                        x = value(v->r), t = up(x.t);
                        if (t->k == 'N') err(v, "'var' cannot tell its type from null");
                        x = conv(x, t);
                    } else {
                        t = type(v->ty, sc, cls, cls->src);
                        if (v->r && v->r->k == K::Lambda) declare(v->s, t);  // (an error there, not "cannot find")
                        if (v->r) x = conv(v->r->k == K::ArrInit ? array_init(v->r, t) : value(v->r, t), t);
                    }
                    Var* q = declare(v->s, t);
                    if (v->mods & Final && x.cv.t && v->ty && (prim(t) || t == String_)) q->cv = prim(t) ? convert(x.cv, t->k) : x.cv;
                    if (v->r) *out += q->c + "=" + x.c + ";\n";
                }
                return;
            case K::LocalClass: {
                Cls* c = local_class(n->cls, nullptr, fn->stat);
                sc->cls[c->simple] = c;
                return;
            }
            case K::ExprS:
                if (n->l->k == K::CtorCall) err(n, "a call of " + n->l->s + "(...) belongs in a constructor");
                return discard(n->l);
            case K::If: {
                Scope* keep = sc;
                push();
                X c = unboxed(value(n->l));
                if (c.t->k != 'Z') err(n->l, "a condition is a boolean, not " + show(c.t));
                if (c.cv.t) {
                    if (c.cv.i) stmt(n->r);
                    else if (n->x) stmt(n->x);
                    sc = keep;
                    return;
                }
                *out += "if(" + c.c + "){\n";
                stmt(n->r);
                *out += "}\n";
                if (n->x) { *out += "else {\n"; stmt(n->x); *out += "}\n"; }
                if (ends(n->r) && matches_when_false(n->l)) for (auto& [k, v] : sc->v) keep->v[k] = v;
                sc = keep;
                return;
            }
            case K::While: {
                Scope* keep = sc;
                push();
                string c = cond(n->l);
                loop();
                *out += "while(" + c + "){\n";
                stmt(n->r), end_body();
                *out += "}\n";
                end_loop();
                if (matches_when_false(n->l)) for (auto& [k, v] : sc->v) keep->v[k] = v;
                sc = keep;
                return;
            }
            case K::Do:
                loop();
                *out += "do{\n";
                stmt(n->r), end_body();
                *out += "}while(" + cond(n->l) + ");\n";
                end_loop();
                return;
            case K::For: {
                Scope* keep = sc;
                push();
                vector<string> labels = pending_labels;
                pending_labels.clear();
                *out += "{\n";
                for (N* s : n->c) stmt(s);
                string c = n->l ? cond(n->l) : "";
                pending_labels = labels;
                loop();
                string body, up_;
                string* o = out;
                out = &body;
                stmt(n->r), end_body();
                out = &up_;
                for (N* s : n->d) discard(s);
                out = o;
                string u;
                for (size_t i = 0; i < up_.size(); ++i) u += up_[i] == '\n' ? ' ' : up_[i];
                while (!u.empty() && (u.back() == ' ' || u.back() == ';')) u.pop_back();
                if (n->d.size() > 1) u = "({" + u + ";})";
                *out += "for(;" + c + ";" + u + "){\n" + body + "}\n";
                end_loop();
                *out += "}\n";
                sc = keep;
                return;
            }
            case K::ForEach: {
                Scope* keep = sc;
                X e = value(n->l);
                push();
                if (erase(e.t)->k == 'A') {
                    T* a = e.t->k == 'A' ? e.t : erase(e.t);
                    string q = temp(a, "a"), i = temp(I, "i");
                    *out += q + "=" + nn(e) + ";\n";
                    T* t = n->ty ? type(n->ty, sc, cls, cls->src) : a->e;
                    Var* v = declare(n->s, t);
                    loop();
                    X x;
                    x.c = "ad<" + cty(a->e) + ">(" + q + ")[" + i + "]", x.t = a->e;
                    *out += "for(" + i + "=0;" + i + "<len(" + q + ");++" + i + "){\n" + v->c + "=" + conv(x, t).c + ";\n";
                } else {
                    T* it = as_super(e.t, need("java.lang.Iterable"));
                    if (!it) err(n->l, "a " + show(e.t) + " is not an array and not Iterable");
                    T* el = it->a.empty() ? Object_ : up(it->a[0]);
                    T* t = n->ty ? type(n->ty, sc, cls, cls->src) : el;
                    N* self_ = node(K::Call, n, "iterator");
                    string r = "$e" + std::to_string(++uid);
                    Var* rv = declare(r, e.t);
                    *out += rv->c + "=" + e.c + ";\n";
                    self_->l = node(K::Name, n, r);
                    X i = value(self_);
                    Var* iv = declare("$i" + std::to_string(++uid), i.t->k == 'L' && !i.t->a.empty() ? i.t : mk('L', need("java.util.Iterator"), {el}));
                    *out += iv->c + "=" + i.c + ";\n";
                    N *h = node(K::Call, n, "hasNext"), *x = node(K::Call, n, "next");
                    h->l = x->l = node(K::Name, n, iv->name);
                    string hc = value(h).c;
                    Var* v = declare(n->s, t);
                    X xv = value(x);
                    if (xv.t == Object_ && el != Object_) xv = conv(xv, el, true);
                    loop();
                    *out += "while(" + hc + "){\n" + v->c + "=" + conv(xv, t).c + ";\n";
                }
                stmt(n->r), end_body();
                *out += "}\n";
                end_loop();
                sc = keep;
                return;
            }
            case K::Return: {
                if (!n->l) { jump('r', ""); return; }
                X x = value(n->l, fn->ret ? fn->ret : lambda_want);
                if (fn->rets) { X y = x; y.c.clear(); fn->rets->push_back(y); }
                if (!fn->ret) return;
                if (fn->ret->k == 'V') err(n, "this method returns nothing (void)");
                string c = conv(x, fn->ret).c;
                if (!in_finally()) { *out += "return " + c + ";\n"; return; }
                if (!fn->rv) fn->rv = true, fn->decls += vty(fn->ret) + " rv{};\n";
                *out += "rv=" + c + ";\n";
                jump('r', "");
                return;
            }
            case K::Break: jump('b', n->s); return;
            case K::Continue: jump('c', n->s); return;
            case K::Yield: yield(n->l); return;
            case K::Throw: *out += "jthrow(" + value(n->l).c + ");\n"; return;
            case K::Label: {
                if (n->l->k == K::While || n->l->k == K::Do || n->l->k == K::For || n->l->k == K::ForEach || n->l->k == K::Label || n->l->k == K::Switch) {
                    pending_labels.push_back(n->s);
                    stmt(n->l);
                    pending_labels.clear();
                    return;
                }
                fn->jumps.push_back({'B', ++uid, {n->s}});
                stmt(n->l);
                end_loop();
                return;
            }
            case K::Sync: {
                X x = value(n->l);
                *out += "{Synchronized sy" + std::to_string(++uid) + "(" + x.c + ");\n";
                stmt(n->r);
                *out += "}\n";
                return;
            }
            case K::Switch: {
                if (!(n->mods & BlockBody)) return discard(n);
                vector<X> none;
                switch_code(n, nullptr, nullptr, "");
                return;
            }
            case K::Try: return try_(n);
            default: err(n, "internal: a statement of kind " + std::to_string(int(n->k)));
        }
    }
    void try_(N* n) {
        if (!n->c.empty()) return with_resources(n);
        string id = std::to_string(++uid);
        if (n->x) {
            fn->decls += "int32_t act_" + id + "{};\nRef fx_" + id + "{};\n";
            fn->jumps.push_back({'F', uid, {}});
            *out += "act_" + id + "=0;\ntry{\n";
        }
        string q = std::to_string(++uid);
        if (!n->d.empty()) {
            fn->decls += "Ref x_" + q + "{};\nint32_t c_" + q + "{};\n";
            *out += "c_" + q + "=0;\ntry{\n";
        }
        stmt(n->l);
        if (!n->d.empty()) {
            *out += "}catch(Ex& e){x_" + q + "=e.o;\n";
            vector<T*> ts;
            for (size_t i = 0; i < n->d.size(); ++i) {
                string t;
                vector<T*> all_;
                for (N* c : n->d[i]->c) {
                    T* k = type(c, sc, cls, cls->src);
                    all_.push_back(k);
                    t += (t.empty() ? "" : "||") + ("is_" + test(k)) + "(x_" + q + ")";
                }
                ts.push_back(all_.size() == 1 ? all_[0] : lub(all_));
                *out += (i ? "else if(" : "if(") + t + ")c_" + q + "=" + std::to_string(i + 1) + ";\n";
            }
            *out += "else throw;}\n";
            for (size_t i = 0; i < n->d.size(); ++i) {
                *out += (i ? "else if(c_" : "if(c_") + q + "==" + std::to_string(i + 1) + "){\n";
                Scope* keep = sc;
                push();
                Var* v = declare(n->d[i]->s, ts[i]);
                *out += v->c + "=x_" + q + ";\n";
                stmt(n->d[i]->l);
                sc = keep;
                *out += "}\n";
            }
        }
        if (n->x) {
            Jump j = fn->jumps.back();
            fn->jumps.pop_back();
            *out += "}catch(Ex& e){act_" + id + "=1;fx_" + id + "=e.o;}\n";
            if (!j.exits.empty()) *out += "fin_" + id + ":;\n";
            stmt(n->x);
            *out += "if(act_" + id + "==1)jthrow(fx_" + id + ");\n";
            for (size_t k = 0; k < j.exits.size(); ++k) {
                *out += "if(act_" + id + "==" + std::to_string(k + 2) + "){";
                jump(j.exits[k].first, j.exits[k].second);
                *out += "}\n";
            }
        }
    }
    void with_resources(N* n) {
        N* rest = new N(*n);
        N* first = n->c[0];
        rest->c.erase(rest->c.begin());
        if (!n->d.empty() || n->x) {  // the catches are around it all
            N* in = new N(*n);
            in->d.clear(), in->x = nullptr;
            N* b = node(K::Block, n);
            b->c = {in};
            N* o = new N(*n);
            o->c.clear(), o->l = b;
            return stmt(o);
        }
        string r, u = std::to_string(++uid);
        N* block = node(K::Block, n);
        if (first->k == K::Local) r = first->c[0]->s, block->c.push_back(first);
        else {
            r = "$res" + u;
            N* d = node(K::Local, n);
            N* v = node(K::Param, n, r);
            v->r = first->l, d->c = {v}, block->c.push_back(d);
        }
        Source* s = new Source(*cls->src);
        s->text = "{ Throwable $p" + u + " = null; try { } catch (Throwable $t) { $p" + u + " = $t; throw $t; } finally { if (" + r + " != null) { if ($p" + u
            + " != null) { try { " + r + ".close(); } catch (Throwable $s) { $p" + u + ".addSuppressed($s); } } else " + r + ".close(); } } }";
        Parser p(s);
        N* b = p.stmt();
        b->c[1]->l = rest->c.empty() ? n->l : [&] { N* q = node(K::Block, n); q->c = {rest}; return q; }();
        block->c.push_back(b);
        stmt(block);
    }
};

}
