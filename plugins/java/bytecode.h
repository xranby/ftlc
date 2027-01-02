// MIT License, see LICENSE
// The instructions of class files as C++. Each place of a method's stack, and each of its local variables, is a variable for each
// kind of value it ever has: what jumps where is as it was, and the optimizer does the rest.
#pragma once
#include "gen.h"

namespace JavaAot {

struct ByteCode : Code {
    vector<string> skips;  // what a library's method asks for and is not here

    static constexpr const char* kinds = "IJFDA";
    static char kind(const T* t) { return strchr("ZBSCI", t->k) ? 'I' : t->k == 'J' || t->k == 'F' || t->k == 'D' ? t->k : 'A'; }
    static string kind_type(char k) { return k == 'I' ? "int32_t" : k == 'J' ? "int64_t" : k == 'F' ? "float" : k == 'D' ? "double" : "Ref"; }

    // ---- what class files name
    T* soft_type(const string& d, size_t& p) {  // from a descriptor; what is not here is an Object
        switch (d[p++]) {
            case 'Z': return Z; case 'B': return B; case 'S': return S; case 'C': return C;
            case 'I': return I; case 'J': return J; case 'F': return F; case 'D': return D; case 'V': return V;
            case '[': return arr(soft_type(d, p));
            default: {
                const size_t e = d.find(';', p);
                Cls* c = binary(d.substr(p, e - p));
                p = e + 1;
                return c ? mk('L', c) : Object_;
            }
        }
    }
    struct Desc { vector<T*> ps; T* ret = nullptr; };
    std::unordered_map<string, Desc> descs;
    const Desc& desc(const string& d) {
        auto [i, fresh] = descs.try_emplace(d);
        if (!fresh) return i->second;
        Desc r;
        size_t p = 0;
        if (d[0] == '(') for (++p; d[p] != ')';) r.ps.push_back(soft_type(d, p));
        if (d[0] == '(') ++p;
        r.ret = soft_type(d, p);
        return descs[d] = r;
    }
    Cls* class_named(const string& n) {
        Cls* c = binary(n);
        if (!c) {
            string s = n;
            std::replace(s.begin(), s.end(), '/', '.');
            err("the class " + s + " is not found");
        }
        return c;
    }
    T* type_named_(const string& n) {  // a class or an array, as instructions have it
        if (n[0] != '[') return mk('L', class_named(n));
        size_t p = n.rfind('[') + 1;
        if (n[p] == 'L') class_named(n.substr(p + 1, n.size() - p - 2));
        p = 0;
        return soft_type(n, p);
    }
    bool takes(Meth* m, const Desc& d) {
        if (m->d && m->d->params.size() != d.ps.size()) return false;
        sig(m);
        if (m->ps.size() != d.ps.size()) return false;
        for (size_t i = 0; i < d.ps.size(); ++i) if (erase(m->ps[i]) != d.ps[i]) return false;
        return true;
    }
    Meth* among(const vector<Meth*>& v, const Desc& d, bool stat) {
        Meth* r = nullptr;
        for (Meth* m : v)
            if (m->is(Static) == stat && takes(m, d)) {
                if (!m->is(Bridge)) { if (!r || r->is(Bridge) || erase(m->ret ? m->ret : V) == d.ret) r = m; }
                else if (!r) r = m;
            }
        return r;
    }
    Meth* method_named(Cls* c, const string& n, const Desc& d, bool stat) {
        std::unordered_set<Cls*> seen;
        for (Cls* k = c; k; k = k->sup ? k->sup->c : nullptr) {
            header(k);
            if (auto i = k->meths.find(n); i != k->meths.end()) if (Meth* m = among(i->second, d, stat)) return m;
        }
        std::function<Meth*(Cls*)> walk = [&](Cls* k) -> Meth* {
            if (!seen.insert(k).second) return nullptr;
            header(k);
            if (k->iface && k != c) if (auto i = k->meths.find(n); i != k->meths.end()) if (Meth* m = among(i->second, d, stat)) return m;
            for (T* i : k->ifs) if (Meth* m = walk(i->c)) return m;
            return k->sup ? walk(k->sup->c) : nullptr;
        };
        if (Meth* m = walk(c)) return m;
        if (c->iface) if (auto i = Object_->c->meths.find(n); i != Object_->c->meths.end()) return among(i->second, d, stat);
        return nullptr;
    }
    static string dotted_name(string s) { std::replace(s.begin(), s.end(), '/', '.'); return s; }

    // ---- calls
    string to_param(const string& v, T* t) { return prim(t) && t->k != 'I' && kind(t) == 'I' ? (t->k == 'Z' ? "((" + v + ")&1)!=0" : cty(t) + "(" + v + ")") : v; }
    string with_init(Cls* c, const string& s) { const string i = init_class(c); return i.empty() ? s : "(" + i + s + ")"; }
    string pass(Meth* m, const vector<string>& a, size_t from) {
        string s;
        for (size_t i = 0; i < m->ps.size(); ++i) s += (i ? "," : "") + to_param(a[from + i], m->ps[i]);
        return s;
    }
    // how: 'v'irtual, 's'tatic, 'd'irect, as for a superclass. a: the object, if there is one, and the arguments
    string call_code(Meth* m, char how, const vector<string>& a) {
        sig(m);
        if (how == 's') { reach(m); return with_init(m->cls, m->c + "(" + pass(m, a, 0) + ")"); }
        const bool fixed = how == 'd' || m->is(Private | Final) || m->cls->mods & Final;
        if (fixed) reach(m); else virt(m);
        const string p = pass(m, a, 1);
        return (fixed ? "" : "V_") + m->c + "(" + (fixed ? "nn(" + a[0] + ")" : a[0]) + (p.empty() ? "" : "," + p) + ")";
    }
    string make_code(Cls* c) {  // the object, without its constructor
        header(c);
        if (c->iface || c->mods & Abstract) err(c->full + " is abstract");
        make(c);
        return with_init(c, "gmk_obj(sizeof(" + c->cname() + "),ID_" + c->c + ")");
    }
    string ctor_code(Cls* c, const Desc& d, const vector<string>& a) {
        header(c), need_ctors(c);
        if (c->full == "java.lang.Enum" && d.ps.size() == 2) { use(c); return "(" + obj(c, a[0]) + "->f_name=" + a[1] + "," + obj(c, a[0]) + "->f_ordinal=" + a[2] + ")"; }
        if (c->inner) {  // one of the source's classes: the object around it is not a parameter there
            Desc q = d;
            q.ps.erase(q.ps.begin());
            Meth* m = among(c->ctors, q, false);
            if (!m) err("no such constructor of " + c->full);
            reach(m);
            vector<string> b = a;
            b.erase(b.begin() + 1);
            const string p = pass(m, b, 1);
            return "(" + obj(c, a[0]) + "->o0=nn(" + a[1] + ")," + m->c + "(" + a[0] + (p.empty() ? "" : "," + p) + "))";
        }
        Meth* m = among(c->ctors, d, false);
        if (!m) err("no such constructor of " + c->full);
        reach(m);
        const string p = pass(m, a, 1);
        return m->c + "(" + a[0] + (p.empty() ? "" : "," + p) + ")";
    }

    // ---- invokedynamic
    static X given(const string& c, T* t) { X x; x.c = c, x.t = t; return x; }
    X adapt(const X& x, T* to) {  // as LambdaMetafactory does
        if (to->k == 'V' || x.t == to) return x;
        if (x.t->k == 'V') err("internal: a lambda without its result");
        if (ref(x.t) && prim(to)) {  // (any Number may be asked for its value, but it is a box)
            T* b = unbox(x.t) ? x.t : box(to);
            return num_to(unboxed(given(unbox(x.t) ? x.c : "cast_" + test(b) + "(" + x.c + ")", b)), to);
        }
        if (prim(x.t) && ref(to)) { X r = boxed(x, x.t); r.t = to; return r; }
        if (prim(x.t)) return num_to(x, to);
        if (!sub(x.t, to) && to != Object_ && !(to->k == 'L' && to->c->iface)) return given("cast_" + test(to) + "(" + x.c + ")", to);
        return given(x.c, to);
    }
    string lambda_code(const ClassFile& f, const ClassFile::Ref& site, const ClassFile::Boot& b, const vector<string>& caps) {
        const Desc& made = desc(site.desc);
        T* iface = made.ret;
        if (iface->k != 'L' || !iface->c->iface) err("the interface of a lambda is not found");
        const Desc &asked = desc(f.str(b.args[0])), &inst = desc(f.str(b.args[2]));
        const ClassFile::Ref to = f.handle(b.args[1]);
        Meth* fi = method_named(iface->c, site.name, asked, false);
        if (!fi) err("no method " + site.name + " in " + iface->c->full);
        sig(fi);
        const string name = "L" + std::to_string(++uid);
        Cls* c = new Cls;
        c->full = c->binary = cls->binary + "$$Lambda", c->simple = "$$Lambda", c->c = name, c->lambda = true, c->header = 2, c->src = cls->src;
        c->sup = Object_, c->ifs.push_back(iface);
        if (b.m.name == "altMetafactory" && b.args.size() > 3) {  // more interfaces
            auto number = [&](size_t i) { return i < b.args.size() ? int(f.u(f.cp[size_t(b.args[i])], 4)) : 0; };
            if (number(3) & 1) c->ifs.push_back(cls_t("java.io.Serializable"));
            if (number(3) & 2) for (int k = number(4), i = 0; i < k; ++i) if (Cls* q = binary(f.str(b.args[size_t(5 + i)]))) c->ifs.push_back(mk('L', q));
        }
        string pre = "[[maybe_unused]] Ref self=self_p;", params, types;
        vector<X> a;
        for (size_t i = 0; i < made.ps.size(); ++i) {
            Var* v = new Var{"c" + std::to_string(i), "b" + std::to_string(++uid), made.ps[i], nullptr};
            c->caps.push_back(v);
            pre += vty(v->t) + " " + v->c + "=((C_" + name + "*)self)->c_" + v->c + ";";
            a.push_back(given(v->c, v->t));
        }
        for (size_t i = 0; i < fi->ps.size(); ++i) {
            const string p = "a" + std::to_string(i);
            params += "," + cty(fi->ps[i]) + " " + p + (ref(fi->ps[i]) ? "_p" : ""), types += "," + cty(fi->ps[i]);
            if (ref(fi->ps[i])) pre += "Ref " + p + "=" + p + "_p;";
            T* from = erase(fi->ps[i]);
            X x = given(p, from);
            if (i < inst.ps.size() && inst.ps[i] != from && ref(from) && ref(inst.ps[i])) x = given("cast_" + test(inst.ps[i]) + "(" + p + ")", inst.ps[i]);
            a.push_back(x);
        }
        // What it calls
        const Desc& d = desc(to.desc);
        string call;
        T* ret = d.ret;
        size_t skip = 0;
        const bool on = to.kind == 5 || to.kind == 7 || to.kind == 9;
        vector<string> as;
        if (on) as.push_back(a[0].c), skip = 1;
        if (a.size() != d.ps.size() + skip) err("internal: the arguments of a lambda");
        for (size_t i = 0; i < d.ps.size(); ++i) {
            X x = adapt(a[i + skip], d.ps[i]);
            as.push_back(x.c);
        }
        if (to.kind == 8) {
            Cls* k = class_named(to.cls);
            as.insert(as.begin(), "n");
            call = "({Ref n=" + make_code(k) + ";" + ctor_code(k, d, as) + ";(O*)n;})", ret = mk('L', k);
        } else if (to.cls[0] == '[') {
            if (to.name != "clone") err("a method of an array");
            call = "arrclone(" + as[0] + ")";
        } else {
            Cls* k = class_named(to.cls);
            Meth* m = method_named(k, to.name, d, !on);
            if (!m) err("no method " + to.name + to.desc + " in " + k->full);
            call = call_code(m, !on ? 's' : to.kind == 7 ? 'd' : 'v', as);
            if (ref(ret) && ret != Object_ && erase(m->ret) != ret && !sub(erase(m->ret), ret)) ret = erase(m->ret);
        }
        string body = "{\n" + pre + "\n";
        if (fi->ret->k == 'V') body += call + ";\n";
        else {
            X x = given(call, ret);
            T* want = erase(fi->ret);
            if (i_ref(inst.ret) && prim(ret)) x = adapt(x, unbox(inst.ret) ? inst.ret : want);
            body += "return " + adapt(x, want).c + ";\n";
        }
        protos += "static " + cty(fi->ret) + " M_" + name + "(O*" + types + ");\n";
        bodies += "static " + cty(fi->ret) + " M_" + name + "(O* self_p" + params + ")" + body + "}\n";
        Meth* m = new Meth{"lambda", "M_" + name, c, nullptr, 0};
        m->resolved = m->reached = true, m->ps = fi->ps, m->ret = fi->ret;
        c->ctors.push_back(m);
        make(c);
        if (c->caps.empty()) return "((O*)&LO_" + name + ")";
        string s = "({Ref q=gmk_obj(sizeof(C_" + name + "),ID_" + name + ");";
        for (size_t i = 0; i < caps.size(); ++i) s += "((C_" + name + "*)q)->c_" + c->caps[i]->c + "=" + to_param(caps[i], c->caps[i]->t) + ";";
        return s + "(O*)q;})";
    }
    static bool i_ref(const T* t) { return ref(t) && t->k != 'V'; }
    string concat_code(const ClassFile& f, const ClassFile::Ref& site, const ClassFile::Boot& b, const vector<string>& a) {
        const Desc& d = desc(site.desc);
        vector<X> v;
        auto arg = [&](size_t i) { X x = given(to_param(a[i], d.ps[i]), d.ps[i]); return x; };
        if (site.name == "makeConcat") for (size_t i = 0; i < a.size(); ++i) v.push_back(arg(i));
        else {
            const Ustr recipe = ClassFile::ustr(f.str(b.args[0]));
            Ustr text;
            size_t at = 0, constant = 1;
            auto flush = [&] { if (!text.empty()) { Const k; k.t = 's', k.s = text; v.push_back(konst(k)); text.clear(); } };
            for (char16_t c : recipe) {
                if (c == 1) flush(), v.push_back(arg(at++));
                else if (c == 2) { const int q = b.args[constant++]; if (f.tag[size_t(q)] != 8) err("a constant of a string that is joined"); text += ClassFile::ustr(f.str(q)); }
                else text += c;
            }
            flush();
        }
        make(String_->c);
        if (v.empty()) return literal({});
        string s = "({O* p[]={";
        for (const X& x : v) s += str_part(x) + ",";
        return s + "};catn(p," + std::to_string(v.size()) + ");})";
    }
    T* prim_class(const ClassFile& f, int i) {  // the class of a primitive type, as a constant that is computed
        const ClassFile::Ref r = f.ref(i);
        return f.boots[f.u(f.cp[size_t(i)], 2)].m.name == "primitiveClass" && r.name.size() == 1 && r.name != "V" ? desc(r.name).ret : nullptr;
    }
    string switch_code_(const ClassFile& f, const ClassFile::Ref& site, const ClassFile::Boot& b, const vector<string>& a) {  // patterns: which label an object has
        T* of = desc(site.desc).ps[0];
        string s = prim(of) ? "({int r=" + a[1] + ";" : "({O* o=" + a[0] + ";int r=" + a[1] + ";!o?-1:";
        for (size_t i = 0; i < b.args.size(); ++i) {
            const int q = b.args[i];
            string t;
            switch (f.tag[size_t(q)]) {
                case 7: { const string n = f.str(q); Cls* k = n[0] == '[' ? nullptr : binary(n); t = n[0] == '[' || k ? "is_" + test(type_named_(n)) + "(o)" : "false"; break; }
                case 8: {
                    const string l = literal(ClassFile::ustr(f.str(q)));
                    use(String_->c);
                    if (site.name == "enumSwitch") { Cls* e = need("java.lang.Enum"); use(e); t = "streq(" + obj(e, "o") + "->f_name," + l + ")"; }
                    else t = "(is_" + test(String_) + "(o)&&streq(o," + l + "))";
                    break;
                }
                case 3: {
                    const string v = std::to_string(int32_t(f.u(f.cp[size_t(q)], 4)));
                    Cls *n = need("java.lang.Integer"), *c = need("java.lang.Character");
                    t = "((is_" + test(mk('L', n)) + "(o)&&" + obj(n, "o") + "->f_value==" + v + ")||(is_" + test(mk('L', c)) + "(o)&&" + obj(c, "o") + "->f_value==" + v + "))";
                    break;
                }
                default: {
                    if (T* k = f.tag[size_t(q)] == 17 ? prim_class(f, q) : nullptr) {
                        if (!prim(of)) k = box(k), t = "is_" + test(k) + "(o)";
                        else if (k == of || (of->k != 'J' && of->k != 'I' && widens(of, k)) || (of->k == 'I' && (k->k == 'J' || k->k == 'D'))) t = "true";
                        break;
                    }
                    // An enum's constant: its class is another such constant
                    if (f.tag[size_t(q)] == 17) {
                        const ClassFile::Boot& e = f.boots[f.u(f.cp[size_t(q)], 2)];
                        if (e.m.name == "invoke" && e.args.size() == 3 && f.tag[size_t(e.args[1])] == 17 && f.tag[size_t(e.args[2])] == 8) {
                            const ClassFile::Boot& c = f.boots[f.u(f.cp[size_t(e.args[1])], 2)];
                            string n = c.args.size() == 2 && f.tag[size_t(c.args[1])] == 8 ? f.str(c.args[1]) : "";
                            std::replace(n.begin(), n.end(), '.', '/');
                            if (Cls* k = n.empty() ? nullptr : binary(n)) {
                                Cls* en = need("java.lang.Enum");
                                use(en), use(String_->c);
                                t = "(is_" + test(mk('L', k)) + "(o)&&streq(" + obj(en, "o") + "->f_name," + literal(ClassFile::ustr(f.str(e.args[2]))) + "))";
                            }
                        }
                    }
                    if (t.empty()) err("a label of a switch over patterns");
                }
            }
            s += "r<=" + std::to_string(i) + "&&" + t + "?" + std::to_string(i) + ":";
        }
        return s + std::to_string(b.args.size()) + ";})";
    }

    // ---- a method
    struct Ins { int at, op, next; };
    struct State { bool seen = false; string stack; };
    static int length(int op) {  // of an instruction; 0: it says so itself
        if (op > 201 || op == 170 || op == 171 || op == 196) return 0;
        if (op == 185 || op == 186 || op >= 200) return 5;
        if (op == 197) return 4;
        if (op == 17 || op == 19 || op == 20 || op == 132 || (op >= 153 && op <= 168) || (op >= 178 && op <= 184) || op == 187 || op == 189 || op == 192 || op == 193 || op >= 198) return 3;
        if (op == 16 || op == 18 || (op >= 21 && op <= 25) || (op >= 54 && op <= 58) || op == 169 || op == 188) return 2;
        return 1;
    }
    void bytecode(const BinCode& bc, bool stat, const vector<std::pair<string, T*>>& as, T* ret, const string& who) {
        const ClassFile& f = *bc.f;
        auto u1 = [&](int p) { return int(f.u(bc.at + size_t(p), 1)); };
        auto u2 = [&](int p) { return int(f.u(bc.at + size_t(p), 2)); };
        auto s1 = [&](int p) { return int(int8_t(u1(p))); };
        auto s2 = [&](int p) { return int(int16_t(u2(p))); };
        auto s4 = [&](int p) { return int(int32_t(f.u(bc.at + size_t(p), 4))); };
        const int end = int(bc.len);
        // Where the instructions are, and where one can come from elsewhere
        vector<Ins> ins;
        vector<int> number(size_t(end) + 1, -1);
        std::set<int> heads;
        auto targets = [&](int p, int op, std::function<void(int)> to) {
            if ((op >= 153 && op <= 168) || op == 198 || op == 199) to(p + s2(p + 1));
            else if (op == 200 || op == 201) to(p + s4(p + 1));
            else if (op == 170 || op == 171) {
                const int q = (p + 4) & ~3, n = op == 170 ? s4(q + 8) - s4(q + 4) + 1 : s4(q + 4);
                to(p + s4(q));
                for (int i = 0; i < n; ++i) to(p + s4(op == 170 ? q + 12 + 4 * i : q + 12 + 8 * i));
            }
        };
        for (int p = 0; p < end;) {
            const int op = u1(p);
            int n = length(op);
            if (op == 196) n = u1(p + 1) == 132 ? 6 : 4;
            else if (op == 170 || op == 171) { const int q = (p + 4) & ~3; n = q - p + (op == 170 ? 12 + 4 * (s4(q + 8) - s4(q + 4) + 1) : 8 + 8 * s4(q + 4)); }
            if (n <= 0) err("the instruction " + std::to_string(op) + " of " + who);
            if (op == 168 || op == 169 || op == 201) err("a class file from before Java 6, with 'jsr'");
            number[size_t(p)] = int(ins.size()), ins.push_back({p, op, p + n});
            targets(p, op, [&](int t) { heads.insert(t); });
            p += n;
        }
        for (const auto& h : bc.handlers) heads.insert(h.at), heads.insert(h.from), heads.insert(h.to);
        // What the local variables are at the beginning
        std::set<string> vars;  // those that are mentioned: a kind and a number
        auto loc = [&](char k, int i) { string s = string("v") + k + std::to_string(i); vars.insert(s); return s; };
        auto st = [&](char k, size_t i) { string s = string("s") + k + std::to_string(i); vars.insert(s); return s; };
        string code;
        int slot = 0;
        if (!stat) code += loc('A', slot++) + "=self;";
        for (auto& [n, t] : as) { code += loc(kind(t), slot) + "=" + n + ";"; slot += t->k == 'J' || t->k == 'D' ? 2 : 1; }
        code += "\n";
        // What is on the stack where
        vector<State> states(ins.size());
        vector<int> todo;
        auto flow = [&](int at, const string& s) {
            if (at < 0 || at >= end || number[size_t(at)] < 0) err("a jump to nowhere in " + who);
            State& q = states[size_t(number[size_t(at)])];
            if (!q.seen) q.seen = true, q.stack = s, todo.push_back(number[size_t(at)]);
            else if (q.stack != s) err("the stack differs in " + who);
        };
        vector<string> texts(ins.size());
        flow(0, "");
        const bool tries = !bc.handlers.empty();
        std::map<vector<size_t>, int> regions;  // the handlers there are at a place, by number
        vector<int> region(ins.size(), 0);
        if (tries)
            for (size_t i = 0; i < ins.size(); ++i) {
                vector<size_t> on;
                for (size_t h = 0; h < bc.handlers.size(); ++h) if (ins[i].at >= bc.handlers[h].from && ins[i].at < bc.handlers[h].to) on.push_back(h);
                region[i] = on.empty() ? 0 : regions.try_emplace(on, int(regions.size()) + 1).first->second;
            }
        while (!todo.empty()) {
            const int at = todo.back();
            todo.pop_back();
            if (tries) for (const auto& h : bc.handlers) if (ins[size_t(at)].at >= h.from && ins[size_t(at)].at < h.to) flow(h.at, "A");
            string stack = states[size_t(at)].stack, t;
            const Ins& in = ins[size_t(at)];
            const bool falls = instruction(f, in, stack, t, st, loc, u1, u2, s1, s2, s4, ret, who);
            targets(in.at, in.op, [&](int q) { flow(q, stack); });
            if (falls) flow(in.next, stack);
            texts[size_t(at)] = t;
        }
        int now = -1;
        for (size_t i = 0; i < ins.size(); ++i) {
            if (!states[i].seen) { now = -1; continue; }
            const bool head = heads.contains(ins[i].at);
            if (head) code += "b" + std::to_string(ins[i].at) + ":;";
            if (tries && (head || region[i] != now)) code += "rg=" + std::to_string(region[i]) + ";", now = region[i];
            code += texts[i] + "\n";
        }
        string decl;
        for (const string& v : vars) decl += "[[maybe_unused]] " + kind_type(v[1]) + " " + v + "{};";
        *out += decl + "\n";
        if (!tries) { *out += code; return; }
        // An exception goes to a handler by way of the beginning, as one cannot jump into a try
        string sw, go;
        for (const auto& [on, n] : regions) {
            sw += "case " + std::to_string(n) + ":";
            for (size_t h : on) {
                const auto& q = bc.handlers[h];
                if (!states[size_t(number[size_t(q.at)])].seen) continue;
                string is = "true";
                if (q.type) { Cls* k = binary(f.str(q.type)); is = k ? "is_" + test(mk('L', k)) + "(ex)" : "false"; }
                sw += "if(" + is + "){pc=" + std::to_string(q.at) + ";break;}";
            }
            sw += "throw;\n";
        }
        std::set<int> ats;
        for (const auto& q : bc.handlers) if (states[size_t(number[size_t(q.at)])].seen) ats.insert(q.at);
        for (int a : ats) go += "case " + std::to_string(a) + ":sA0=ex;goto b" + std::to_string(a) + ";";
        if (!ats.empty() && !vars.contains("sA0")) *out += "[[maybe_unused]] Ref sA0{};";
        *out += "Ref ex{};int pc=-1;int rg=0;for(;;){try{switch(pc){" + go + "default:break;}\n" + code + "}catch(Ex& e){ex=e.o;switch(rg){\n" + sw + "default:throw;}}}\n";
    }

    // One instruction: its text, and what it does to the stack. false: the next one does not follow it.
    template <class St, class Loc, class U1, class U2, class S1, class S2, class S4>
    bool instruction(const ClassFile& f, const Ins& in, string& s, string& t, St& st, Loc& loc, U1& u1, U2& u2, S1& s1, S2& s2, S4& s4, T* ret, const string& who) {
        const int p = in.at, op = in.op;
        auto push_ = [&](char k, const string& c) { t += st(k, s.size()) + "=" + c + ";", s += k; };
        auto pop = [&] { if (s.empty()) err("the stack is empty in " + who); const char k = s.back(); s.pop_back(); return st(k, s.size()); };
        auto jump_to = [&](int d) { return "goto b" + std::to_string(p + d) + ";"; };
        auto bits = [&](char k, uint64_t v) {
            char b[64];
            if (k == 'F') { float x; uint32_t w = uint32_t(v); memcpy(&x, &w, 4); if (x == int(x) && (x != 0 || !w) && std::abs(x) < 1e6f) return std::to_string(int(x)) + ".0f"; snprintf(b, sizeof b, "__builtin_bit_cast(float,0x%xu)", w); return string(b); }
            double x; memcpy(&x, &v, 8);
            if (std::abs(x) < 1e9 && x == int(x) && (x != 0 || !v)) return std::to_string(int(x)) + ".0";
            snprintf(b, sizeof b, "__builtin_bit_cast(double,0x%llxULL)", (unsigned long long)v);
            return string(b);
        };
        auto result = [&](T* r, const string& c) { if (r->k == 'V') t += c + ";"; else push_(kind(r), c); };
        static constexpr const char* types = "IJFDA";
        // What cannot be had here throws, if the program gets there.
        auto maybe = [&](const string& what, const std::function<void()>& g, const std::function<void()>& otherwise) {
            const string had = s, text = t;
            try { g(); } catch (const Failure& e) {
                s = had, t = text;
                skips.push_back(who + ": " + what + ": " + e.text);
                string q;
                for (char c : who + ": " + what + ": " + e.text) { if (c == '"' || c == '\\') q += '\\'; q += c; }
                t += "throw_new(UOE,\"" + q + "\");";
                otherwise();
            }
        };
        auto args = [&](size_t n) { vector<string> a(n); while (n--) a[n] = pop(); return a; };
        auto constant = [&](int i) {
            const size_t c = f.cp[size_t(i)];
            switch (f.tag[size_t(i)]) {
                case 3: push_('I', int_code(int32_t(f.u(c, 4)))); break;
                case 4: push_('F', bits('F', f.u(c, 4))); break;
                case 5: { const int64_t v = f.j(i); push_('J', v == INT64_MIN ? "(-9223372036854775807LL-1)" : std::to_string(v) + "LL"); break; }
                case 6: push_('D', bits('D', uint64_t(f.j(i)))); break;
                case 8: push_('A', literal(ClassFile::ustr(f.str(i)))); break;
                case 7: maybe("a class", [&] { T* q = type_named_(f.str(i)); all_used(); push_('A', "class_obj(" + type_id(q) + ")"); }, [&] { s += 'A'; }); break;
                default: {
                    const bool dynamic = f.tag[size_t(i)] == 17;
                    if (T* k = dynamic ? prim_class(f, i) : nullptr) { all_used(); push_('A', "class_obj(" + type_id(k) + ")"); break; }
                    maybe("a constant", [&] { err("a method handle or a constant that is computed"); }, [&] { s += dynamic ? kind(desc(f.ref(i).desc).ret) : 'A'; });
                }
            }
        };
        switch (op) {
            case 0: break;
            case 1: push_('A', "nullptr"); break;
            case 2: case 3: case 4: case 5: case 6: case 7: case 8: push_('I', std::to_string(op - 3)); break;
            case 9: case 10: push_('J', std::to_string(op - 9)); break;
            case 11: case 12: case 13: push_('F', std::to_string(op - 11) + ".0f"); break;
            case 14: case 15: push_('D', std::to_string(op - 14) + ".0"); break;
            case 16: push_('I', std::to_string(s1(p + 1))); break;
            case 17: push_('I', std::to_string(s2(p + 1))); break;
            case 18: constant(u1(p + 1)); break;
            case 19: case 20: constant(u2(p + 1)); break;
            case 21: case 22: case 23: case 24: case 25: push_(types[op - 21], loc(types[op - 21], u1(p + 1))); break;
            case 46: push_('I', [&] { const string i = pop(), a = pop(); return "at<int32_t>(" + a + "," + i + ")"; }()); break;
            case 47: push_('J', [&] { const string i = pop(), a = pop(); return "at<int64_t>(" + a + "," + i + ")"; }()); break;
            case 48: push_('F', [&] { const string i = pop(), a = pop(); return "at<float>(" + a + "," + i + ")"; }()); break;
            case 49: push_('D', [&] { const string i = pop(), a = pop(); return "at<double>(" + a + "," + i + ")"; }()); break;
            case 50: push_('A', [&] { const string i = pop(), a = pop(); return "at<O*>(" + a + "," + i + ")"; }()); break;
            case 51: push_('I', [&] { const string i = pop(), a = pop(); return "at<int8_t>(" + a + "," + i + ")"; }()); break;
            case 52: push_('I', [&] { const string i = pop(), a = pop(); return "at<char16_t>(" + a + "," + i + ")"; }()); break;
            case 53: push_('I', [&] { const string i = pop(), a = pop(); return "at<int16_t>(" + a + "," + i + ")"; }()); break;
            case 54: case 55: case 56: case 57: case 58: { const string v = pop(); t += loc(types[op - 54], u1(p + 1)) + "=" + v + ";"; break; }
            case 79: case 80: case 81: case 82: case 84: case 85: case 86: {
                static const char* const e[] = {"int32_t", "int64_t", "float", "double", "", "int8_t", "char16_t", "int16_t"};
                const string v = pop(), i = pop(), a = pop();
                t += string("at<") + e[op - 79] + ">(" + a + "," + i + ")=" + (op >= 84 ? string(e[op - 79]) + "(" + v + ")" : v) + ";";
                break;
            }
            case 83: { const string v = pop(), i = pop(), a = pop(); t += "aset(" + a + "," + i + "," + v + ");"; break; }
            case 87: pop(); break;
            case 88: { const char k = s.back(); pop(); if (k != 'J' && k != 'D') pop(); break; }
            case 89: case 90: case 91: case 92: case 93: case 94: {  // dup and its like: how many, and below how many
                auto wide = [&](size_t i) { return s[i] == 'J' || s[i] == 'D'; };
                auto slots = [&](size_t n, int w) { while (w > 0) { if (!n) err("the stack is empty in " + who); --n, w -= wide(n) ? 2 : 1; } return n; };
                const int many = op < 92 ? 1 : 2, below = op < 92 ? op - 89 : op - 92;
                const size_t from = slots(s.size(), many), under = slots(from, below), n = s.size(), k = n - from;
                const string moved = s.substr(from), rest = s.substr(under, from - under);
                // (from the top down, each place is free by then)
                string stack = s.substr(0, under) + moved + rest + moved;
                for (size_t i = 0; i < k; ++i) t += st(moved[k - 1 - i], n + k - 1 - i) + "=" + st(moved[k - 1 - i], n - 1 - i) + ";";
                for (size_t i = rest.size(); i--;) t += st(rest[i], under + k + i) + "=" + st(rest[i], under + i) + ";";
                if (!rest.empty()) for (size_t i = 0; i < k; ++i) t += st(moved[i], under + i) + "=" + st(moved[i], under + k + rest.size() + i) + ";";
                s = stack;
                break;
            }
            case 95: {
                const size_t n = s.size();
                const char a = s[n - 1], b = s[n - 2];
                t += "{" + cty_of(a) + " x=" + st(a, n - 1) + ";" + st(b, n - 1) + "=" + st(b, n - 2) + ";" + st(a, n - 2) + "=x;}";
                s[n - 1] = b, s[n - 2] = a;
                break;
            }
            case 132: { const string v = loc('I', u1(p + 1)); t += v + "=int32_t(uint32_t(" + v + ")+" + std::to_string(uint32_t(s1(p + 2))) + "u);"; break; }
            case 196: {
                const int q = u1(p + 1), i = u2(p + 2);
                if (q == 132) { const string v = loc('I', i); t += v + "=int32_t(uint32_t(" + v + ")+" + std::to_string(uint32_t(s2(p + 4))) + "u);"; }
                else if (q < 54) push_(types[q - 21], loc(types[q - 21], i));
                else { const string v = pop(); t += loc(types[q - 54], i) + "=" + v + ";"; }
                break;
            }
            case 148: { const string b = pop(), a = pop(); push_('I', "(" + a + ">" + b + ")-(" + a + "<" + b + ")"); break; }
            case 149: case 151: { const string b = pop(), a = pop(); push_('I', a + ">" + b + "?1:" + a + "==" + b + "?0:-1"); break; }
            case 150: case 152: { const string b = pop(), a = pop(); push_('I', a + "<" + b + "?-1:" + a + "==" + b + "?0:1"); break; }
            case 153: case 154: case 155: case 156: case 157: case 158: {
                static const char* const c[] = {"==", "!=", "<", ">=", ">", "<="};
                const string a = pop();
                t += "if(" + a + c[op - 153] + "0)" + jump_to(s2(p + 1));
                break;
            }
            case 159: case 160: case 161: case 162: case 163: case 164: case 165: case 166: {
                static const char* const c[] = {"==", "!=", "<", ">=", ">", "<=", "==", "!="};
                const string b = pop(), a = pop();
                t += "if(" + a + c[op - 159] + b + ")" + jump_to(s2(p + 1));
                break;
            }
            case 198: case 199: { const string a = pop(); t += "if(" + a + (op == 198 ? "==" : "!=") + "nullptr)" + jump_to(s2(p + 1)); break; }
            case 167: t += jump_to(s2(p + 1)); return false;
            case 200: t += jump_to(s4(p + 1)); return false;
            case 170: case 171: {
                const string v = pop();
                const int q = (p + 4) & ~3, n = op == 170 ? s4(q + 8) - s4(q + 4) + 1 : s4(q + 4);
                t += "switch(" + v + "){";
                for (int i = 0; i < n; ++i) {
                    const int64_t key = op == 170 ? int64_t(s4(q + 4)) + i : s4(q + 8 + 8 * i);
                    const int to = s4(op == 170 ? q + 12 + 4 * i : q + 12 + 8 * i);
                    if (to != s4(q)) t += "case " + int_code(key) + ":" + jump_to(to);
                }
                t += "default:" + jump_to(s4(q)) + "}";
                return false;
            }
            case 172: case 173: case 174: case 175: case 176: { const string v = pop(); t += "return " + to_param(v, ret) + ";"; return false; }
            case 177: t += "return;"; return false;
            case 191: { const string v = pop(); t += "jthrow(" + v + ");"; return false; }
            case 178: case 179: case 180: case 181: {
                const ClassFile::Ref r = f.ref(u2(p + 1));
                T* d = desc(r.desc).ret;
                maybe(dotted_name(r.cls) + "." + r.name, [&] {
                    Cls* c = class_named(r.cls);
                    Fld* x = field(c, r.name);
                    if (!x) err("no such field");
                    T* ft = field_t(x);
                    if (op < 180) {
                        if (!(x->mods & Static)) err("the field is not static");
                        use_static(x);
                        const string i = init_class(x->cls);
                        if (op == 178) push_(kind(d), i.empty() ? x->c : "(" + i + x->c + ")");
                        else { const string v = pop(); t += (i.empty() ? "" : i.substr(0, i.size() - 1) + ";") + x->c + "=" + to_param(v, ft) + ";"; }
                    } else {
                        if (x->mods & Static) err("the field is static");
                        use(x->cls);
                        const string v = op == 181 ? pop() : "", o = pop(), at = obj(x->cls, "nn(" + o + ")") + "->" + x->c;
                        if (op == 180) push_(kind(d), at);
                        else t += at + "=" + to_param(v, ft) + ";";
                    }
                }, [&] { if (op == 179 || op == 181) pop(); if (op >= 180) pop(); if (op == 178 || op == 180) s += kind(d); });
                break;
            }
            case 182: case 183: case 184: case 185: {
                const ClassFile::Ref r = f.ref(u2(p + 1));
                const Desc& d = desc(r.desc);
                const bool stat = op == 184;
                maybe(dotted_name(r.cls) + "." + r.name + r.desc, [&] {
                    vector<string> a = args(d.ps.size() + (stat ? 0 : 1));
                    if (r.cls[0] == '[') {  // an array has an Object's methods, and its own clone
                        if (r.name == "clone") { push_('A', "arrclone(" + a[0] + ")"); return; }
                        Meth* m = method_named(Object_->c, r.name, d, false);
                        if (!m) err("no such method of an array");
                        return result(d.ret, call_code(m, 'v', a));
                    }
                    Cls* c = class_named(r.cls);
                    if (r.name == "<init>") { t += ctor_code(c, d, a) + ";"; return; }
                    if (r.name == "lookup" && r.cls == "java/lang/invoke/MethodHandles") {  // (it knows who asks)
                        all_used();
                        for (Meth* q : c->meths["lookupIn"]) return push_('A', call_code(q, 's', {"class_obj(" + type_id(mk('L', cls)) + ")"}));
                    }
                    Meth* m = method_named(c, r.name, d, stat);
                    if (!m && !stat && (r.cls == "java/lang/invoke/VarHandle" || r.cls == "java/lang/invoke/MethodHandle")) { generic_call(c, r, d, a, result); return; }
                    if (!m) err("no such method");
                    if (op == 183 && m->is(Abstract)) if (Meth* q = implementation(c, m)) m = q;
                    result(d.ret, call_code(m, stat ? 's' : op == 183 ? 'd' : 'v', a));
                }, [&] { args(d.ps.size() + (stat ? 0 : 1)); if (d.ret->k != 'V') s += kind(d.ret); });
                break;
            }
            case 186: {
                const int i = u2(p + 1);
                const ClassFile::Ref r = f.ref(i);
                const ClassFile::Boot& b = f.boots[f.u(f.cp[size_t(i)], 2)];
                const Desc& d = desc(r.desc);
                maybe("invokedynamic " + r.name, [&] {
                    const vector<string> a = args(d.ps.size());
                    string c;
                    if (b.m.cls == "java/lang/invoke/LambdaMetafactory") c = lambda_code(f, r, b, a);
                    else if (b.m.cls == "java/lang/invoke/StringConcatFactory") c = concat_code(f, r, b, a);
                    else if (b.m.cls == "java/lang/runtime/SwitchBootstraps") c = switch_code_(f, r, b, a);
                    else err("made by " + dotted_name(b.m.cls) + "." + b.m.name);
                    result(d.ret, c);
                }, [&] { args(d.ps.size()); if (d.ret->k != 'V') s += kind(d.ret); });
                break;
            }
            case 187: maybe("new " + dotted_name(f.str(u2(p + 1))), [&] { push_('A', make_code(class_named(f.str(u2(p + 1))))); }, [&] { s += 'A'; }); break;
            case 188: {
                static const char k[] = "ZCFDBSIJ";
                T* a = arr(prim_t(k[u1(p + 1) - 4]));
                const string n = pop();
                push_('A', "gnewarr<" + cty(a->e) + ">(" + array_id(a) + "," + n + ")");
                break;
            }
            case 189: maybe("an array of " + dotted_name(f.str(u2(p + 1))), [&] { T* a = arr(type_named_(f.str(u2(p + 1)))); const string n = pop(); push_('A', "gnewarr<O*>(" + array_id(a) + "," + n + ")"); }, [&] { pop(); s += 'A'; }); break;
            case 190: push_('I', "len(" + pop() + ")"); break;
            case 192: maybe("a cast to " + dotted_name(f.str(u2(p + 1))), [&] { T* q = type_named_(f.str(u2(p + 1))); const string v = pop(); push_('A', q == Object_ ? v : "cast_" + test(q) + "(" + v + ")"); }, [&] {}); break;
            case 193: {
                const string n = f.str(u2(p + 1));
                const string v = pop();
                push_('I', n[0] != '[' && !binary(n) ? "0" : "is_" + test(type_named_(n)) + "(" + v + ")");
                break;
            }
            case 194: case 195: t += (op == 194 ? "monitor_enter(" : "monitor_exit(") + pop() + ");"; break;
            case 197: {
                const int n = u1(p + 3);
                maybe("an array of " + dotted_name(f.str(u2(p + 1))), [&] {
                    T* q = type_named_(f.str(u2(p + 1)));
                    string ids, ds;
                    for (const string& a : args(size_t(n))) ids += (ids.empty() ? "" : ",") + array_id(q), q = q->e, ds += (ds.empty() ? "" : ",") + a;
                    push_('A', "({static const int i[]={" + ids + "};int d[]={" + ds + "};gnewmulti(i,d," + std::to_string(n) + ");})");
                }, [&] { args(size_t(n)); s += 'A'; });
                break;
            }
            default:
                if (op >= 26 && op <= 45) push_(types[(op - 26) / 4], loc(types[(op - 26) / 4], (op - 26) % 4));
                else if (op >= 59 && op <= 78) { const string v = pop(); t += loc(types[(op - 59) / 4], (op - 59) % 4) + "=" + v + ";"; }
                else if (op >= 96 && op <= 131) arithmetic(op, pop, push_);
                else if (op >= 133 && op <= 147) {
                    static const char from[] = "IIIJJJFFFDDDIII", to[] = "JFDIFDIJDIJFBCS";
                    const string v = pop();
                    const char a = from[op - 133], b = to[op - 133];
                    push_(strchr("BCS", b) ? 'I' : b, strchr("FD", a) && strchr("IJ", b) ? string(b == 'I' ? "d2i(" : "d2l(") + v + ")" : cty(prim_t(b)) + "(" + v + ")");
                } else err("the instruction " + std::to_string(op) + " of " + who);
        }
        return true;
    }
    static string cty_of(char k) { return k == 'A' ? "O*" : kind_type(k); }
    template <class Pop, class Push> void arithmetic(int op, Pop& pop, Push& push_) {
        const char k = "IJFD"[(op - 96) % 4];
        const bool flt = k == 'F' || k == 'D';
        const string s = kind_type(k), u = "u" + s;
        if (op >= 120) {  // shifts, and, or, xor: for int and long
            const char q = (op & 1) ? 'J' : 'I';
            const string t = kind_type(q), v = pop(), a = pop(), n = "(" + v + "&" + (q == 'J' ? "63" : "31") + ")";
            switch ((op - 120) / 2) {
                case 0: return push_(q, t + "(u" + t + "(" + a + ")<<" + n + ")");
                case 1: return push_(q, a + ">>" + n);
                case 2: return push_(q, t + "(u" + t + "(" + a + ")>>" + n + ")");
                case 3: return push_(q, a + "&" + v);
                case 4: return push_(q, a + "|" + v);
                default: return push_(q, a + "^" + v);
            }
        }
        if (op >= 116) { const string a = pop(); return push_(k, flt ? "-" + a : s + "(0-" + u + "(" + a + "))"); }
        const string b = pop(), a = pop();
        switch ((op - 96) / 4) {
            case 0: case 1: case 2: { const char c = "+-*"[(op - 96) / 4]; return push_(k, flt ? a + c + b : s + "(" + u + "(" + a + ")" + c + u + "(" + b + "))"); }
            case 3: return push_(k, flt ? a + "/" + b : "jdiv<" + s + ">(" + a + "," + b + ")");
            default: return push_(k, k == 'F' ? "__builtin_fmodf(" + a + "," + b + ")" : k == 'D' ? "__builtin_fmod(" + a + "," + b + ")" : "jrem<" + s + ">(" + a + "," + b + ")");
        }
    }
    // VarHandle's and MethodHandle's methods take anything: here they have Objects, and give one.
    template <class Result> void generic_call(Cls* c, const ClassFile::Ref& r, const Desc& d, vector<string> a, Result& result) {
        Meth* m = nullptr;
        for (Meth* q : c->meths[r.name]) {
            sig(q);
            if (q->is(Varargs) && q->ps.size() == 1) { if (!m) m = q; continue; }
            bool fits = q->ps.size() == d.ps.size();
            for (size_t i = 0; fits && i < d.ps.size(); ++i) fits = erase(q->ps[i]) == d.ps[i] || erase(q->ps[i]) == Object_;
            if (fits) m = q;
        }
        if (!m) err("no such method");
        vector<string> b = {a[0]};
        vector<X> all;
        for (size_t i = 0; i < d.ps.size(); ++i) {
            X x = given(to_param(a[i + 1], d.ps[i]), d.ps[i]);
            if (prim(x.t) && (m->is(Varargs) || ref(m->ps[i]))) x = boxed(x, x.t);
            all.push_back(x), b.push_back(x.c);
        }
        if (m->is(Varargs)) b = {a[0], new_array(arr(Object_), all).c};
        X x = given(call_code(m, 'v', b), erase(m->ret));
        if (d.ret->k != 'V' && x.t->k != 'V') x = adapt(x, d.ret);
        result(d.ret, x.c);
    }
};

}
