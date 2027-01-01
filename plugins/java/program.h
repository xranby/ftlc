// MIT License, see LICENSE
// A whole program: everything main reaches, as one C++ file.
#pragma once
#include "gen.h"

namespace JavaAot {

extern const char* const runtime_before;  // the heap and arithmetic
extern const char* const runtime_after;   // the native methods

struct Program : Code {
    std::map<Cls*, std::map<int, string>> inits;  // code of a class's static initializers, in order
    std::set<Cls*> init_done, instance_init;
    std::set<Meth*> protos_done;
    Meth* main_ = nullptr;
    bool main_args = false, main_static = true;
    std::map<string, Meth*> thrown;  // exceptions the runtime makes

    string params(Meth* m, bool names) {
        string s;
        for (size_t i = 0; i < m->ps.size(); ++i) s += "," + cty(m->ps[i]) + (names ? " a" + std::to_string(i) : "");
        return s;
    }
    void enter(Cls* c, bool stat, T* ret) {
        fn = new Fn;
        fn->cls = c, fn->stat = stat, fn->ret = ret;
        cls = c, sc = nullptr, at_src = c->src;
        push();
    }
    string head(Meth* m, bool names) {
        string p = params(m, names);
        return "static " + cty(m->ret) + " " + m->c + "(" + (m->is(Static) ? p.empty() ? "" : p.substr(1) : string("O*") + (names ? " self" : "") + p) + ")";
    }
    void gen_method(Meth* m) {
        Saved s(*this);
        at_meth = m;
        sig(m);
        if (m->is(Native)) {
            if (m->c == "N_java_lang_Class_values0") enum_values = true;
            if (string(runtime_after).find(" " + m->c + "(") == string::npos) {
                fail(m->cls->src, m->d->pos, "the native method " + m->cls->full + "." + m->name + " has no implementation here (called by " + reached_by(m) + ")");
            }
            return;
        }
        protos += head(m, false) + ";\n";
        if (m->is(Abstract) || !m->d->body) {
            bodies += head(m, true) + "{throw_new(6,\"abstract method\");}\n";
            return;
        }
        enter(m->cls, m->is(Static), m->ret);
        for (T* t : m->tp) sc->tv[t->name] = t;
        string ps, code;
        out = &code;
        for (size_t i = 0; i < m->ps.size(); ++i) {
            Var* v = new Var{m->d->params[i]->s, mangle(m->d->params[i]->s) + "_" + std::to_string(++uid), m->ps[i], fn};
            sc->v[v->name] = v;
            ps += "," + cty(v->t) + " " + v->c;
            if (ref(v->t) && m->name != "<init>" && !m->is(Static) && narrower(m, i)) code += "cast_" + test(v->t) + "(" + v->c + ");\n";
        }
        push();
        if (m->name == "<init>") gen_ctor(m);
        else stmt(m->d->body);
        string sg = "static " + cty(m->ret) + " " + m->c + "(" + (m->is(Static) ? ps.empty() ? "" : ps.substr(1) : "O* self" + ps) + ")";
        bodies += sg + "{\n" + declared(fn->decls, code) + code;
        if (m->ret->k != 'V' && !ends_sure(m->d->body)) bodies += "__builtin_unreachable();\n";
        bodies += "}\n";
    }
    static bool ends_sure(N* b) { return !b->c.empty() && (b->c.back()->k == K::Return || b->c.back()->k == K::Throw) && false; }
    bool narrower(Meth* m, size_t i) {  // whether it overrides one that takes more than it, as compareTo(T) does
        T* e = erase(m->ps[i]);
        if (e == Object_) return false;
        bool r = false;
        std::unordered_set<Cls*> seen;
        std::function<void(Cls*)> walk = [&](Cls* c) {
            if (r || !seen.insert(c).second) return;
            header(c);
            if (c != m->cls && !c->tp.empty())
                if (auto k = c->meths.find(m->name); k != c->meths.end())
                    for (Meth* x : k->second) {
                        if (x->d->params.size() != m->d->params.size() || x->is(Static)) continue;
                        sig(x);
                        if (x->virt && erase(x->ps[i]) != e && same_params(x, m, m->cls)) r = true;
                    }
            if (c->sup) walk(c->sup->c);
            for (T* q : c->ifs) walk(q->c);
        };
        walk(m->cls);
        return r;
    }
    void surround(Cls* c, N* given, N* at) {  // what an inner or a local superclass needs, for its part of the object
        if (c->inner) {
            X o;
            if (given) o = outer_of(c, given, at);
            else if (c->local) o.c = level(c->outer, at);
            else {
                // (not the object itself: it is being made)
                string p = self(at);
                Cls* k = cls;
                do {
                    if (!k->inner) err(at, "a " + c->simple + " needs an instance of " + c->outer->simple);
                    p = obj(k, p) + "->o0", k = k->outer;
                } while (!sub(mk('L', k), mk('L', c->outer)));
                o.c = p;
            }
            *out += obj(c, "self") + "->o0=" + o.c + ";\n";
        }
        for (Var* v : c->caps) *out += obj(c, "self") + "->c_" + v->c + "=" + var_code(v) + ";\n";
    }
    void gen_ctor(Meth* m) {
        Cls* c = m->cls;
        N* body = m->d->body;
        size_t at = 0;
        N* call = nullptr;
        for (size_t i = 0; i < body->c.size() && !call; ++i)
            if (body->c[i]->k == K::ExprS && body->c[i]->l->k == K::CtorCall) at = i, call = body->c[i]->l;
        for (size_t i = 0; call && i < at; ++i) stmt(body->c[i]);
        if (call && call->s == "this") {
            at_pos = call->pos;
            Call r = resolve(call, c->ctors, self_t(c), call->c, nullptr, {}, "this");
            X o;
            o.c = self(), o.t = self_t(c), o.nn = true;
            *out += emit(r, &o, call->c, true).c + ";\n";
        } else {
            if (c->sup && c->sup->c != Object_->c) {
                Cls* p = c->sup->c;
                need_ctors(p);
                N none{K::CtorCall};
                none.pos = m->d->pos, none.s = "super";
                if (!call) call = &none, at = size_t(-1);
                at_pos = call->pos;
                surround(p, call->l, call);
                Call r = resolve(call, p->ctors, c->sup, call->c, nullptr, {}, "super");
                X o;
                o.c = self(), o.t = c->sup, o.nn = true;
                *out += emit(r, &o, call->c, true).c + ";\n";
            } else if (!call) at = size_t(-1);
            if (has_instance_init(c)) {
                instance_init.insert(c);
                *out += "II_" + c->c + "(self);\n";
                if (!instance_done.contains(c)) instance_done.insert(c), instance_work.push_back(c);
            }
        }
        for (size_t i = at + 1; i < body->c.size(); ++i) stmt(body->c[i]);
    }
    std::set<Cls*> instance_done;
    vector<Cls*> instance_work;
    static bool has_instance_init(Cls* c) {
        for (Member& m : c->d->members)
            if ((m.kind == Member::Init && !(m.mods & Static)) || (m.kind == Member::Field && !(m.f->mods & Static) && m.f->init)) return true;
        return false;
    }
    void gen_instance_init(Cls* c) {
        Saved s(*this);
        enter(c, false, V);
        string code;
        out = &code;
        for (Member& m : c->d->members) {
            if (m.kind == Member::Init && !(m.mods & Static)) stmt(m.init);
            if (m.kind == Member::Field && !(m.f->mods & Static) && m.f->init) {
                Fld* f = c->fields[m.f->name];
                T* t = field_t(f);
                at_pos = m.f->pos;
                X x = conv(m.f->init->k == K::ArrInit ? array_init(m.f->init, t) : value(m.f->init, t), t);
                code += obj(c, "self") + "->" + f->c + "=" + x.c + ";\n";
            }
        }
        protos += "static void II_" + c->c + "(O*);\n";
        bodies += "static void II_" + c->c + "(O* self){\n" + declared(fn->decls, code) + code + "}\n";
    }
    void static_chunk(Cls* c, int order, const std::function<void()>& f) {
        Saved s(*this);
        enter(c, true, V);
        string code;
        out = &code;
        f();
        const string n = "SI_" + c->c + "_" + std::to_string(order);
        protos += "static void " + n + "();\n";
        bodies += "static void " + n + "(){\n" + declared(fn->decls, code) + code + "}\n";
        inits[c][order] = n;
    }
    void gen_static_field(Fld* f) {
        if (!f->d->init) return;
        Cls* c = f->cls;
        T* t = field_t(f);
        static_chunk(c, f->order, [&] {
            at_pos = f->d->pos;
            N* i = f->d->init;
            X x = conv(i->k == K::ArrInit ? array_init(i, t) : value(i, t), t);
            *out += f->c + "=" + x.c + ";\n";
        });
    }
    void gen_class_init(Cls* c) {
        if (!c->d) return;
        int order = 0;
        for (Member& m : c->d->members) {
            ++order;
            if (m.kind == Member::Init && m.mods & Static) static_chunk(c, order, [&] { stmt(m.init); });
            if (m.kind == Member::Field && m.f->mods & Static && m.f->init && user_src(c)) use_static(c->fields[m.f->name]);
        }
    }
    bool enum_values = false;
    void settle() {  // until nothing new is reached
        size_t st = 0, in = 0, en = 0;
        for (bool more = true; more;) {
            more = false;
            while (!work.empty()) { Meth* m = work.back(); work.pop_back(); gen_method(m), reached_list.push_back(m), more = true; }
            while (!instance_work.empty()) { Cls* c = instance_work.back(); instance_work.pop_back(); gen_instance_init(c), more = true; }
            for (; in < init_list.size(); ++in) gen_class_init(init_list[in]), more = true;
            for (; st < static_work.size(); ++st) gen_static_field(static_work[st]), more = true;
            if (enum_values)  // (Class.getEnumConstants may be asked of any enum)
                for (; en < used_list.size(); ++en)
                    if (Cls* c = used_list[en]; c->d && c->d->kind == ClassDecl::Enum) enum_lits.insert(c), reach(c->meths["values"][0]), want_init(c), more = true;
        }
    }

    // ---- the program
    std::unordered_map<Cls*, std::pair<int, int>> ids;  // a class's number and the last of its subclasses
    static constexpr const char* made_by_runtime[] = {
        "java.lang.NullPointerException", "java.lang.ArrayIndexOutOfBoundsException", "java.lang.ArithmeticException", "java.lang.ClassCastException",
        "java.lang.NegativeArraySizeException", "java.lang.OutOfMemoryError", "java.lang.AbstractMethodError", "java.lang.ArrayStoreException",
        "java.lang.MatchException", "java.lang.NumberFormatException", "java.lang.IndexOutOfBoundsException", "java.lang.CloneNotSupportedException"};

    string build(Cls* c) {
        find_main(c);
        {
            Saved s(*this);
            enter(c, true, V);
            vector<string> names(std::begin(made_by_runtime), std::end(made_by_runtime));
            for (const string& n : names) {
                Cls* e = need(n);
                make(e);
                Meth* ctor = nullptr;
                for (Meth* m : e->ctors) { sig(m); if (m->ps == vector<T*>{String_}) ctor = m; if (!ctor && m->ps.size() == 2 && m->ps[0] == String_) ctor = m; }
                reach(ctor), factories.insert(ctor), thrown[n] = ctor;
            }
            make(String_->c);
            str_used();
            array_id(arr(String_)), array_id(arr(C)), array_id(arr(B)), type_id(Object_), array_id(arr(Object_));
            Cls* t = need("java.lang.Throwable");
            reach(t->meths["uncaught"][0]);
            reach(need("java.lang.System")->meths["flush"][0]);
            test(t->c == "" ? Object_ : mk('L', t));
            reach(main_);
            want_init(c);
            if (!main_static) { need_ctors(c); make(c); reach(c->ctors[0]), factories.insert(c->ctors[0]); }
        }
        settle();
        return failures.empty() ? output() : string();
    }
    void find_main(Cls* c) {
        Saved s(*this);
        at_src = c->src, at_pos = c->d->pos;
        for (int pass = 0; pass < 2 && !main_; ++pass)
            for (Meth* m : methods(c, "main")) {
                sig(m);
                const bool args = m->ps.size() == 1 && m->ps[0] == arr(String_);
                if (!args && !m->ps.empty()) continue;
                if ((pass == 0) == args && !main_) main_ = m, main_args = args, main_static = m->is(Static);
            }
        if (!main_) err("the class " + c->simple + " has no main method, such as 'static void main(String[] args)'");
    }
    string output() {
        string o = runtime_before;
        // Numbers: a class's subclasses follow it.
        std::map<Cls*, vector<Cls*>> subs;
        vector<Cls*> order;
        for (Cls* c : used_list) if (c != Object_->c) { Cls* p = c->sup ? c->sup->c : Object_->c; subs[p].push_back(c); }
        int next = 10;
        std::function<void(Cls*)> walk = [&](Cls* c) {
            ids[c].first = next++;
            order.push_back(c);
            if (auto i = subs.find(c); i != subs.end()) for (Cls* q : i->second) walk(q);
            ids[c].second = next - 1;
        };
        walk(Object_->c);
        std::map<T*, int> arr_ids;
        for (auto& [t, n] : arrays) arr_ids[t] = next++;
        o += "enum:int{";
        for (char c : string("ZBSCIJFD")) o += string("ID_P_") + c + "=" + std::to_string(string("ZBSCIJFD").find(c) + 1) + ",";
        o += "ID_P_V=9,";
        for (Cls* c : order) o += "ID_" + c->c + "=" + std::to_string(ids[c].first) + ",";
        for (auto& [t, n] : arrays) o += "ID_" + n + "=" + std::to_string(arr_ids[t]) + ",";
        o += "ID_MAX=" + std::to_string(next) + "};\n";
        // Objects.
        for (Cls* c : order) {
            if (c->iface) continue;
            o += "struct " + c->cname() + ":" + (c == Object_->c ? "O" : c->sup->c->cname()) + "{";
            if (c->inner) o += "O*o0;";
            for (Var* v : c->caps) o += cty(v->t) + " c_" + v->c + ";";
            for (Fld* f : c->field_list) if (!(f->mods & Static)) o += cty(field_t(f)) + " " + f->c + ";";
            o += "};\n";
        }
        o += "static inline O* mk_obj(size_t n,int id);\n";
        string roots, lits;
        for (Fld* f : static_work) { o += "static " + cty(f->t) + " " + f->c + ";\n"; if (ref(f->t)) roots += "&" + f->c + ","; }
        for (auto& [s, i] : literals) {
            const string k = std::to_string(i);
            string d;
            for (char16_t c : s) d += std::to_string(unsigned(c)) + ",";
            lits += "static struct{int id,h,n,pad;char16_t d[" + std::to_string(s.size() + 1) + "];}LD" + k + "={ID_A_PC,0," + std::to_string(s.size()) + ",0,{" + d + "0}};"
                 "static C_java_lang_String LO" + k + "={{{ID_java_lang_String,0}},(O*)&LD" + k + ",0};\n";
        }
        o += lits + "static O*const literals[]={";
        vector<string> by(literals.size());
        for (auto& [s, i] : literals) by[i] = "(O*)&LO" + std::to_string(i);
        for (auto& b : by) o += b + ",";
        o += "nullptr};\n";
        for (Cls* c : order) if (c->lambda && c->caps.empty() && !c->inner) o += "static C_" + c->c + " LO_" + c->c + "={{{ID_" + c->c + ",0}}};\n";
        o += "O**const roots[]={" + roots + "nullptr};\n";
        o += protos;
        for (Cls* c : init_list) o += "static inline void ci_" + c->c + "();\n";
        tests_out(o, order, arr_ids, next);
        info_out(o, order, arr_ids, next);
        o += throw_out();
        o += runtime_after;
        dispatch_out(o, order, arr_ids, next);
        inits_out(o);
        for (Meth* m : factories) {
            Cls* c = m->cls;
            string ps, in, as;
            const bool en = is_enum(c);
            if (en) ps += ",O* nm,int32_t od", in += "((C_java_lang_Enum*)t)->f_name=nm;((C_java_lang_Enum*)t)->f_ordinal=od;";
            if (c->inner) ps += ",O* o0", in += obj(c, "t") + "->o0=o0;";
            for (Var* v : c->caps) ps += "," + cty(v->t) + " c_" + v->c, in += obj(c, "t") + "->c_" + v->c + "=c_" + v->c + ";";
            for (size_t i = 0; i < m->ps.size(); ++i) ps += "," + cty(m->ps[i]) + " a" + std::to_string(i), as += ",a" + std::to_string(i);
            o += "static O* K_" + m->c + "(" + (ps.empty() ? "" : ps.substr(1)) + "){O*t=mk_obj(sizeof(" + c->cname() + "),ID_" + c->c + ");" + in + m->c + "(t" + as + ");return t;}\n";
        }
        o += bodies;
        o += "int main(int argc,char**argv){rt_start(argc,argv);int rc=0;try{" + string(main_->cls->inited ? "ci_" + main_->cls->c + "();" : "");
        string self_ = main_static ? "" : "K_" + main_->cls->ctors[0]->c + "()";
        o += main_->c + "(" + self_ + (main_args ? string(main_static ? "" : ",") + "rt_args(argc,argv)" : "") + ");";
        o += "}catch(Ex& e){rc=1;try{M_java_lang_Throwable_uncaught(e.o);}catch(Ex&){}}rt_end();return rc;}\n";
        return o;
    }
    bool is_enum(Cls* c) {
        for (Cls* k = c; k; k = k->sup ? k->sup->c : nullptr) if (k->d && k->d->kind == ClassDecl::Enum) return true;
        return false;
    }
    bool subtype(T* a, T* b) { return sub(a, b); }
    vector<T*> by_id;  // erased types by number
    void number(const vector<Cls*>& order, const std::map<T*, int>& arr_ids, int n) {
        by_id.assign(n, nullptr);
        for (Cls* c : order) by_id[ids[c].first] = mk('L', c);
        for (auto& [t, i] : arr_ids) by_id[i] = t;
    }
    void tests_out(string& o, const vector<Cls*>& order, const std::map<T*, int>& arr_ids, int n) {
        number(order, arr_ids, n);
        // (cast messages need the names)
        o += "[[noreturn,gnu::cold,gnu::noinline]] static void bad_cast(O*,int);\n";
        for (auto& [t, name] : tests) {
            string c;
            if (t == Object_) c = "o!=nullptr";
            else if (t->k == 'L' && !t->c->iface) {
                auto [lo, hi] = ids[t->c];
                // Only classes that are ever made count.
                int a = 0, b = 0, count = 0;
                for (int i = lo; i <= hi; ++i) if (by_id[i]->c->made) { if (!count++) a = i; b = i; }
                c = !count ? "false" : a == b ? "o&&o->id==" + std::to_string(a) : "o&&unsigned(o->id-" + std::to_string(a) + ")<=" + std::to_string(b - a) + "u";
            } else {
                vector<int> yes;
                for (int i = 10; i < n; ++i) if (by_id[i] && (by_id[i]->k == 'A' || by_id[i]->c->made) && subtype(by_id[i], t)) yes.push_back(i);
                if (yes.empty()) c = "false";
                else if (yes.size() == 1) c = "o&&o->id==" + std::to_string(yes[0]);
                else if (yes.back() - yes[0] + 1 == int(yes.size())) c = "o&&unsigned(o->id-" + std::to_string(yes[0]) + ")<=" + std::to_string(yes.size() - 1) + "u";
                else {
                    string tb(size_t(yes.back() - yes[0] + 1), '0');
                    for (int i : yes) tb[i - yes[0]] = '1';
                    o += "static const bool T_" + name + "[]={";
                    for (char x : tb) o += x, o += ',';
                    o += "};\n";
                    c = "o&&unsigned(o->id-" + std::to_string(yes[0]) + ")<" + std::to_string(tb.size()) + "u&&T_" + name + "[o->id-" + std::to_string(yes[0]) + "]";
                }
            }
            o += "static inline bool is_" + name + "(O*o){return " + c + ";}\nstatic inline O* cast_" + name + "(O*o){if(o&&!is_" + name + "(o))[[unlikely]]bad_cast(o,ID_" + name + ");return o;}\n";
        }
    }
    static string java_name(T* t) {
        if (t->k == 'L') return t->c->binary;
        if (t->k == 'A') {
            string s = "[";
            T* e = t->e;
            for (; e->k == 'A'; e = e->e) s += "[";
            return e->k == 'L' ? s + "L" + e->c->binary + ";" : s + e->k;
        }
        return "?";
    }
    void info_out(string& o, const vector<Cls*>& order, const std::map<T*, int>& arr_ids, int n) {
        string rows = "{\"?\"},", body;
        static const char* const ps[] = {"boolean", "byte", "short", "char", "int", "long", "float", "double", "void"};
        auto arr_of = [&](T* t) { auto i = arr_ids.find(arr(t)); return i == arr_ids.end() ? 0 : i->second; };
        static const int width[] = {1, 1, 2, 2, 4, 8, 4, 8, 0};
        for (int i = 0; i < 9; ++i) rows += string("{\"") + ps[i] + "\"," + std::to_string(i < 8 ? arr_of(prim_t("ZBSCIJFD"[i])) : 0) + ",0," + std::to_string(width[i]) + ",nullptr,nullptr,1},";
        for (int i = 10; i < n; ++i) {
            T* t = by_id[i];
            string refs = "nullptr", store = "nullptr", values = "nullptr";
            int elem = 0, w = 0, flags = 0, super = 0;
            if (t->k == 'A') {
                elem = prim(t->e) ? int(string("ZBSCIJFD").find(t->e->k)) + 1 : t->e->k == 'A' ? arr_ids.at(t->e) : ids[t->e->c].first;
                w = prim(t->e) ? width[string("ZBSCIJFD").find(t->e->k)] : 8;
                if (ref(t->e) && t->e != Object_) store = "is_" + tests.at(t->e);
                super = ids[Object_->c].first, flags = 2;
            } else {
                Cls* c = t->c;
                flags = c->iface ? 4 : 0;
                if (c->sup) super = ids[c->sup->c].first;
                if (enum_lits.contains(c)) body += "static O* EV_" + c->c + "(int){ci_" + c->c + "();return " + c->meths["values"][0]->c + "();}\n", values = "EV_" + c->c;
                if (c->made) {
                    string l;
                    for (Cls* k = c; k; k = k->sup ? k->sup->c : nullptr) {
                        if (k->inner) l += "__builtin_offsetof(" + k->cname() + ",o0),";
                        for (Var* v : k->caps) if (ref(v->t)) l += "__builtin_offsetof(" + k->cname() + ",c_" + v->c + "),";
                        for (Fld* f : k->field_list) if (!(f->mods & Static) && ref(field_t(f))) l += "__builtin_offsetof(" + k->cname() + "," + f->c + "),";
                    }
                    if (!l.empty()) body += "static const uint16_t RO_" + c->c + "[]={" + l + "0};\n", refs = "RO_" + c->c;
                    w = -1;
                }
            }
            rows += "{\"" + java_name(t) + "\"," + std::to_string(arr_of(t)) + "," + std::to_string(elem) + "," + (w < 0 ? "sizeof(" + t->c->cname() + ")" : std::to_string(w)) + "," + refs + ","
                 + store + "," + std::to_string(flags) + "," + std::to_string(super) + "," + values + "},\n";
        }
        o += body + "const KI kinfo[]={" + rows + "};\n";
        o += "static bool is_kind(O*o,int id){switch(id){";
        for (auto& [t, name] : tests) o += "case ID_" + name + ":return is_" + name + "(o);";
        o += "default:for(int k=o?o->id:0;k;k=kinfo[k].super)if(k==id)return true;return false;}}\n";
    }
    string throw_out() {
        string s = "[[noreturn,gnu::cold,gnu::noinline]] static void throw_new(int k,const char*m){O*t=m?jstr(m):nullptr;O*e;switch(k){";
        int k = 0;
        for (const char* n : made_by_runtime) {
            Meth* m = thrown[n];
            s += (size_t(k) + 1 == std::size(made_by_runtime) ? "default" : "case " + std::to_string(k)) + ":e=mk_obj(sizeof(" + m->cls->cname() + "),ID_" + m->cls->c + ");" + m->c + "(e,t" + (m->ps.size() == 2 ? ",nullptr" : "") + ");break;\n";
            ++k;
        }
        return "static O* jstr(const char*);\n" + s + "}throw Ex(e);}\n";
    }
    void dispatch_out(string& o, const vector<Cls*>& order, const std::map<T*, int>& arr_ids, int n) {
        (void)order, (void)arr_ids;
        for (Meth* m : virt_list) o += "static " + cty(m->ret) + " V_" + m->c + "(O*" + params(m, false) + ");\n";
        for (Meth* m : virt_list) {
            vector<std::pair<int, Meth*>> to;
            std::set<Meth*> distinct;
            T* mt = mk('L', m->cls);
            for (int i = 10; i < n; ++i) {
                T* t = by_id[i];
                Meth* r = nullptr;
                if (t->k == 'A') { if (m->cls == Object_->c) r = m; }
                else if (t->c->made && sub(t, mt)) r = impl(t->c, m);
                if (!r) continue;
                to.push_back({i, r}), distinct.insert(r);
            }
            string as;
            for (size_t i = 0; i < m->ps.size(); ++i) as += ",a" + std::to_string(i);
            const string ret = m->ret->k == 'V' ? "" : "return ";
            o += "static inline " + cty(m->ret) + " V_" + m->c + "(O* o" + params(m, true) + "){nn(o);";
            if (distinct.empty()) o += "throw_new(6,\"" + m->name + "\");}\n";
            else if (distinct.size() == 1) o += ret + (*distinct.begin())->c + "(o" + as + ");}\n";
            else if (distinct.size() == 2) {
                // Ask for the one that has fewer classes.
                Meth *a = *distinct.begin(), *b = *std::next(distinct.begin());
                auto count = [&](Meth* x) { return std::count_if(to.begin(), to.end(), [&](auto& p) { return p.second == x; }); };
                if (count(a) > count(b)) std::swap(a, b);
                int lo = 0, hi = 0;
                for (auto& [i, x] : to) if (x == a) { if (!lo) lo = i; hi = i; }
                bool tight = true;
                for (auto& [i, x] : to) if (i >= lo && i <= hi && x != a) tight = false;
                if (tight) o += "if(unsigned(o->id-" + std::to_string(lo) + ")<=" + std::to_string(hi - lo) + "u)" + ret + a->c + "(o" + as + ");else " + ret + b->c + "(o" + as + ");}\n";
                else table(o, m, to, as, ret);
            } else table(o, m, to, as, ret);
        }
    }
    void table(string& o, Meth* m, const vector<std::pair<int, Meth*>>& to, const string& as, const string& ret) {
        int lo = to[0].first, hi = to.back().first;
        string t;
        size_t k = 0;
        for (int i = lo; i <= hi; ++i) if (to[k].first == i) t += to[k++].second->c + ","; else t += "nullptr,";
        o += "static " + cty(m->ret) + "(*const t[])(O*" + params(m, false) + ")={" + t + "};" + ret + "t[o->id-" + std::to_string(lo) + "](o" + as + ");}\n";
    }
    void inits_out(string& o) {
        for (Cls* c : init_list) o += "static void cl_" + c->c + "();static bool st_" + c->c + ";\n";
        for (Cls* c : init_list) {
            auto i = inits.find(c);
            const bool sup = c->sup && c->sup->c->inited;
            const bool none = (i == inits.end() || i->second.empty());
            o += "static inline void ci_" + c->c + "(){" + (none && !sup ? "" : "if(!st_" + c->c + ")[[unlikely]]cl_" + c->c + "();") + "}\n";
        }
        for (Cls* c : init_list) {
            o += "[[gnu::noinline,gnu::cold]] static void cl_" + c->c + "(){st_" + c->c + "=true;";
            if (c->sup && c->sup->c->inited) o += "ci_" + c->sup->c->c + "();";
            if (auto i = inits.find(c); i != inits.end()) for (auto& [k, n] : i->second) o += n + "();";
            o += "}\n";
        }
    }
};

}
