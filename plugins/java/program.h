// MIT License, see LICENSE
// A whole program: everything main reaches, as one C++ file.
#pragma once
#include "bytecode.h"

namespace JavaAot {

extern const char* const runtime_before;  // the heap and arithmetic
extern const char* const runtime_after;   // the native methods

struct Program : ByteCode {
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
    bool strict = false;
    // What one of the library's methods asks for and is not here is missed only if the program gets there.
    template <class F> bool tolerant(Cls* c, const string& what, F f) {
        if (strict || user_src(c)) { f(); return true; }
        Fn* f0 = fn;
        const size_t b = bodies.size(), p = protos.size(), made0 = made_list.size(), used0 = used_list.size();
        try { f(); return true; } catch (const Failure& e) {
            fn = f0;
            bodies.resize(b), protos.resize(p);
            // (its lambdas are gone with it)
            for (auto* l : {&made_list, &used_list}) {
                auto at = l->begin() + long(l == &made_list ? made0 : used0);
                l->erase(std::remove_if(at, l->end(), [](Cls* k) { return k->lambda; }), l->end());
            }
            int line = 1;
            if (e.src) for (int i = 0; i < e.pos && i < int(e.src->text.size()); ++i) line += e.src->text[i] == '\n';
            skips.push_back(what + ": " + (e.src ? e.src->path.substr(e.src->path.rfind('/') + 1) + ":" + std::to_string(line) + ": " : "") + e.text);
            return false;
        }
    }

    static string quoted(const string& s) { string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o + "\""; }
    void gen_method(Meth* m) {
        sig_of(m);
        if (tolerant(m->cls, m->cls->simple + "." + m->name + (why.contains(m) ? " (from " + reached_by(m) + ")" : ""), [&] { gen_method_(m); })) return;
        // (a signature that cannot be told has failed before)
        protos += head(m, false) + ";\n";
        bodies += head(m, true) + "{throw_new(UOE," + quoted(skips.back()) + ");}\n";
    }
    void sig_of(Meth* m) {
        if (m->resolved) return;
        try { sig(m); } catch (const Failure&) {
            if (user_src(m->cls)) throw;
            while (m->ps.size() < m->d->params.size()) m->ps.push_back(Object_);
            if (!m->ret) m->ret = Object_;
            m->resolved = true;
        }
    }
    static string jni_name(const string& s) {
        string o;
        for (unsigned char c : s)
            if (c == '.' || c == '/') o += '_';
            else if (c == '_') o += "_1";
            else if (c == ';') o += "_2";
            else if (c == '[') o += "_3";
            else if (isalnum(c)) o += char(c);
            else { char b[8]; snprintf(b, sizeof b, "_0%04x", c); o += b; }
        return o;
    }
    string descriptor(T* t) {
        t = erase(t);
        if (t->k == 'A') return "[" + descriptor(t->e);
        if (t->k != 'L') return string(1, t->k);
        string s = "L" + t->c->binary + ";";
        std::replace(s.begin(), s.end(), '.', '/');
        return s;
    }
    string jni_type(T* t) {
        t = erase(t);
        switch (t->k) {
            case 'V': return "void";
            case 'Z': return "unsigned char";
            case 'B': return "signed char";
            case 'C': return "unsigned short";
            case 'S': return "short";
            case 'I': return "int";
            case 'J': return wasm ? "long long" : "long";  // (by jni_md.h: _LP64)
            case 'F': return "float";
            case 'D': return "double";
            case 'A':
                switch (erase(t->e)->k) {
                    case 'Z': return "_jbooleanArray*";
                    case 'B': return "_jbyteArray*";
                    case 'C': return "_jcharArray*";
                    case 'S': return "_jshortArray*";
                    case 'I': return "_jintArray*";
                    case 'J': return "_jlongArray*";
                    case 'F': return "_jfloatArray*";
                    case 'D': return "_jdoubleArray*";
                    default: return "_jobjectArray*";
                }
            default: break;
        }
        const string n = t->k == 'L' ? t->c->full : "";
        return n == "java.lang.Class" ? "_jclass*" : n == "java.lang.String" ? "_jstring*" : n == "java.lang.Throwable" ? "_jthrowable*" : "_jobject*";
    }
    string jni_types;
    bool jni_used = false;
    std::unordered_set<string> natives;  // those compiled together with the program
    void gen_jni(Meth* m) {  // a method that a library has
        jni_used = true;
        string d, as, cs = "void*,O*", n = "Java_" + jni_name(m->cls->binary) + "_" + jni_name(m->name);
        for (size_t i = 0; i < m->ps.size(); ++i) {
            d += descriptor(m->ps[i]);
            const bool z = m->ps[i]->k == 'Z';
            cs += z ? ",uint8_t" : "," + cty(m->ps[i]), as += z ? ",uint8_t(a" + std::to_string(i) + ")" : ",a" + std::to_string(i);
        }
        const bool v = m->ret->k == 'V', z = m->ret->k == 'Z', away = blocking.contains({m->cls->full, m->name});
        const string rt = z ? "uint8_t" : cty(m->ret);
        protos += head(m, false) + ";\n";
        const string full = n + "__" + jni_name(d), linked = natives.contains(n) ? n : natives.contains(full) ? full : "";
        if (!linked.empty()) {  // as jni.h has the types: it may be C++ that is compiled with this
            string types = "JNIEnv_*," + string(m->is(Static) ? "_jclass*" : "_jobject*"), given;
            for (size_t i = 0; i < m->ps.size(); ++i) {
                const string t = jni_type(m->ps[i]);
                types += "," + t, given += ",(" + t + ")a" + std::to_string(i);
            }
            if (jni_types.empty()) protos += jni_types = "struct JNIEnv_;class _jobject;class _jclass;class _jstring;class _jthrowable;class _jarray;class _jobjectArray;class _jbooleanArray;class _jbyteArray;class _jcharArray;class _jshortArray;class _jintArray;class _jlongArray;class _jfloatArray;class _jdoubleArray;\n";
            protos += "extern \"C\" " + jni_type(m->ret) + " " + linked + "(" + types + ");\n";
            bodies += head(m, true) + "{if(!jni_table[6])[[unlikely]]jni_start();" + (m->is(Static) ? "O*self=class_obj(ID_" + m->cls->c + ");" : "") + (away ? "leave();" : "") + (v ? "" : rt + " r=(" + rt + ")") + linked + "((JNIEnv_*)" + (base.on ? "jni_env_" : "&jni_env") + ",(" + (m->is(Static) ? "_jclass*" : "_jobject*") + ")self" + given + ");" + (away ? "enter_again();" : "") + "jni_check();" + (v ? "" : z ? "return r!=0;" : "return r;") + "}\n";
            return;
        }
        if (wasm) { bodies += head(m, true) + "{throw_new(ULE," + quoted(n) + ");}\n"; return; }
        bodies += head(m, true) + "{static " + rt + "(*f)(" + cs + ");if(!f)[[unlikely]]f=(" + rt + "(*)(" + cs + "))jni_find(" + quoted(n) + "," + quoted(n + "__" + jni_name(d)) + ");"
            + (m->is(Static) ? "O*self=class_obj(ID_" + m->cls->c + ");" : "") + (away ? "leave();" : "") + (v ? "" : rt + " r=") + "f(" + (base.on ? "jni_env_" : "&jni_env") + ",self" + as + ");" + (away ? "enter_again();" : "") + "jni_check();"
            + (v ? "" : z ? "return r!=0;" : "return r;") + "}\n";
    }
    void gen_method_(Meth* m) {
        Saved s(*this);
        at_meth = m;
        sig(m);
        if (m->is(Native)) {
            if (m->c == "N_java_lang_Class_values0") enum_values = true;
            if (base.on && string(runtime_after).find(" " + m->c + "(") != string::npos) err("the native method " + m->name + " is not in the program");
            if (string(runtime_after).find(" " + m->c + "(") == string::npos) gen_jni(m);
            if (m->c == "N_java_lang_System_open1" || m->c.starts_with("N_java_lang_foreign_Linker")) jni_used = true;
            return;
        }
        protos += head(m, false) + ";\n";
        if (m->is(Abstract) || (!m->d->body && !m->d->code)) {
            bodies += head(m, true) + "{throw_new(AME,\"abstract method\");}\n";
            return;
        }
        enter(m->cls, m->is(Static), m->ret);
        for (T* t : m->tp) sc->tv[t->name] = t;
        string ps, code, keep = m->is(Static) ? "" : "[[maybe_unused]] Ref self=self_p;";
        out = &code;
        for (size_t i = 0; i < m->ps.size(); ++i) {
            Var* v = new Var{m->d->params[i]->s, mangle(m->d->params[i]->s) + "_" + std::to_string(++uid), m->ps[i], fn};
            sc->v[v->name] = v;
            ps += "," + cty(v->t) + " " + v->c + (ref(v->t) ? "_p" : "");
            if (ref(v->t)) keep += "[[maybe_unused]] Ref " + v->c + "=" + v->c + "_p;";
            if (ref(v->t) && m->name != "<init>" && !m->is(Static) && narrower(m, i)) code += "cast_" + test(v->t) + "(" + v->c + ");\n";
        }
        push();
        if (m->is(Sync_)) code += "Synchronized sy(" + (m->is(Static) ? "class_obj(" + type_id(mk('L', m->cls)) + ")" : string("self")) + ");\n", all_used();
        if (m->d->code) {
            vector<std::pair<string, T*>> as;
            for (size_t i = 0; i < m->ps.size(); ++i) as.push_back({sc->up->v[m->d->params[i]->s]->c, m->ps[i]});
            bytecode(*m->d->code, m->is(Static), as, m->ret, m->cls->simple + "." + m->name);
        } else if (m->name == "<init>") gen_ctor(m);
        else stmt(m->d->body);
        string sg = "static " + cty(m->ret) + " " + m->c + "(" + (m->is(Static) ? ps.empty() ? "" : ps.substr(1) : "O* self_p" + ps) + ")";
        bodies += sg + "{\n" + keep + "\n" + declared(fn->decls, code) + code;
        if (m->ret->k != 'V') bodies += "__builtin_unreachable();\n";
        bodies += "}\n";
    }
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
                if (auto i = anon_super.find(m); i != anon_super.end()) {
                    string as;
                    for (N* q : call->c) as += "," + find_name(q->s).v->c;
                    reach(i->second);
                    *out += i->second->c + "(self" + as + ");\n";
                } else {                Call r = resolve(call, p->ctors, c->sup, call->c, nullptr, {}, "super");
                X o;
                o.c = self(), o.t = c->sup, o.nn = true;
                *out += emit(r, &o, call->c, true).c + ";\n";
                }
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
        bodies += "static void II_" + c->c + "(O* self_p){\n[[maybe_unused]] Ref self=self_p;" + declared(fn->decls, code) + code + "}\n";
    }
    void static_chunk(Cls* c, int order, const std::function<void()>& f) {
        if (tolerant(c, c->simple + " static {}", [&] { static_chunk_(c, order, f); })) return;
        const string n = "SI_" + c->c + "_" + std::to_string(order);
        protos += "static void " + n + "();\n", bodies += "static void " + n + "(){throw_new(UOE," + quoted(skips.back()) + ");}\n", inits[c][order] = n;
    }
    void static_chunk_(Cls* c, int order, const std::function<void()>& f) {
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
        if (!c->d || base.has("ci_" + c->c)) return;
        int order = 0;
        for (Member& m : c->d->members) {
            ++order;
            if (m.kind == Member::Init && m.mods & Static) static_chunk(c, order, [&] { if (m.m && m.m->code) bytecode(*m.m->code, true, {}, V, c->simple + " static {}"); else stmt(m.init); });
            if (m.kind == Member::Field && m.f->mods & Static && m.f->init && (user_src(c) || c->d->bin)) use_static(c->fields[m.f->name]);
        }
    }
    bool enum_values = false;
    size_t st = 0, in = 0, en = 0;
    void settle() {  // until nothing new is reached
        for (bool more = true; more;) {
            more = false;
            while (!work.empty()) { Meth* m = work.back(); work.pop_back(); gen_method(m), reached_list.push_back(m), more = true; }
            while (!instance_work.empty()) { Cls* c = instance_work.back(); instance_work.pop_back(); (tolerant(c, c->simple + " {}", [&] { gen_instance_init(c); }) || (protos += "static void II_" + c->c + "(O*);\n", bodies += "static void II_" + c->c + "(O*){throw_new(UOE," + quoted(skips.back()) + ");}\n", true)), more = true; }
            for (; in < init_list.size(); ++in) gen_class_init(init_list[in]), more = true;
            for (; st < static_work.size(); ++st) gen_static_field(static_work[st]), more = true;
            if (enum_values)  // (Class.getEnumConstants may be asked of any enum)
                for (; en < used_list.size(); ++en)
                    if (Cls* c = used_list[en]; c->d && c->d->kind == ClassDecl::Enum) enum_lits.insert(c), reach(c->meths["values"][0]), want_init(c), more = true;
            if (!more && work.empty()) more = provide_services();
        }
    }

    // ---- the program
    std::unordered_map<Cls*, std::pair<int, int>> ids;  // a class's number and the last of its subclasses
    static constexpr const char* made_by_runtime[] = {
        "java.lang.NullPointerException", "java.lang.ArrayIndexOutOfBoundsException", "java.lang.ArithmeticException", "java.lang.ClassCastException",
        "java.lang.NegativeArraySizeException", "java.lang.OutOfMemoryError", "java.lang.AbstractMethodError", "java.lang.ArrayStoreException",
        "java.lang.MatchException", "java.lang.NumberFormatException", "java.lang.IndexOutOfBoundsException", "java.lang.CloneNotSupportedException",
        "java.lang.IllegalMonitorStateException", "java.lang.UnsupportedOperationException", "java.lang.UnsatisfiedLinkError"};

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
            reach(need("java.lang.Thread")->meths["finish"][0]), reach(need("java.lang.Thread")->meths["entry"][0]), make(need("java.lang.Thread")), make(need("java.lang.Class"));
            use(need("java.lang.ref.Reference"));
            test(t->c == "" ? Object_ : mk('L', t));
            reach(main_);
            mirror();
            want_init(c);
            if (!main_static) { need_ctors(c); make(c); reach(c->ctors[0]), factories.insert(c->ctors[0]); }
        }
        // To keep a large program open takes ftlc minutes. A virtual machine has it closed: it notes what came by name for the next start.
        if (open && shared) { settle(); if (reached_list.size() > 8000) open = false; }
        if (open) open_up();
        settle();
        return failures.empty() ? output() : string();
    }
#include "open.h"
    // What the project names: classes and methods that only strings mention, and files that are to be in the program.
    struct Mirror { string cls; vector<string> methods; };
    vector<Mirror> mirrors;
    vector<std::pair<string, string>> resources;  // a name and its bytes
    vector<Meth*> mirrored;
    size_t mirrors_done = 0;
    // Who provides a service is asked for by name, when there is a ServiceLoader
    std::set<string> services_done;
    bool provide_services() {
        auto l = all.find("java.util.ServiceLoader");
        if (l == all.end() || !l->second->used) return false;
        bool more = false;
        for (auto& [n, by] : services) {
            auto i = all.find(n);
            if (i == all.end() || !i->second->used || !services_done.insert(n).second) continue;
            for (const string& b : by) mirrors.push_back({b, {"<init>", "provider"}});
            more = true;
        }
        if (more) { Saved s(*this); at_meth = nullptr; mirror(); }
        return more;
    }
    void tell_modules() {
        for (const string& n : services_done) { string t; for (const string& b : services[n]) t += b + "\n"; resources.push_back({"META-INF/ftlc/services/" + n, t}); }
        if (!main_module) return;
        string o;
        auto list = [](const vector<string>& v) { string s; for (const string& x : v) s += " " + x; return s; };
        for (auto& [n, m] : modules) {
            if (!m->resolved || of_jdk(n)) continue;
            auto pkg = [&](const string& f) { if ((f.ends_with(".class") || f.ends_with(".java")) && f.rfind('/') != string::npos) { string q = f.substr(0, f.rfind('/')); std::replace(q.begin(), q.end(), '/', '.'); if (!q.starts_with("META-INF")) m->packages.insert(q); } };
            if (Archive::is(m->root)) for (auto& [f, e] : archives[m->root]->entries) pkg(f);
            else { std::error_code ec; for (const auto& e : std::filesystem::recursive_directory_iterator(m->root, ec)) if (const string f = e.path().string(); f.size() > m->root.size()) pkg(f.substr(m->root.size() + 1)); }
            o += "module " + n + " " + (m->version.empty() ? "-" : m->version) + (m->open ? " open" : " -") + "\npackages" + list({m->packages.begin(), m->packages.end()}) + "\n";
            bool base_ = false;
            for (const Module::Needs& q : m->needs) o += "requires " + q.name + (q.transitive ? " transitive" : "") + (q.optional ? " static" : "") + "\n", base_ |= q.name == "java.base";
            if (!base_) o += "requires java.base mandated\n";
            for (const Module::Gives& g : m->exports) o += "exports " + g.package + list(g.to) + "\n";
            for (const Module::Gives& g : m->opens) o += "opens " + g.package + list(g.to) + "\n";
            o += "uses" + list(m->uses) + "\n";
            for (auto& [q, by] : m->provides) o += "provides " + q + list(by) + "\n";
        }
        resources.push_back({"META-INF/ftlc/modules", o});
    }
    void mirror() {
        for (; mirrors_done < mirrors.size(); ++mirrors_done) {
            const Mirror r = mirrors[mirrors_done];
            Cls* c = find(r.cls);
            if (!c) { skips.push_back("reflect " + r.cls + ": not found"); continue; }
            header(c), need_ctors(c), type_id(mk('L', c));
            auto add_ = [&](Meth* m) { sig_of(m); if (!m->is(Static) && m->name != "<init>") virt(m); else reach(m); if (m->is(Static)) want_init(c); mirrored.push_back(m); };
            const bool can = !c->iface && !(c->mods & Abstract);
            bool ctor = r.methods.empty();
            for (const string& n : r.methods) { if (n == "<init>") ctor = true; else if (auto i = c->meths.find(n); i != c->meths.end()) for (Meth* m : i->second) add_(m); }
            if (ctor && can && c->d->kind != ClassDecl::Enum) { make(c), want_init(c); for (Meth* m : c->ctors) if (!r.methods.empty() || m->d->params.empty()) add_(m); }
            want_init(c);
        }
    }
    string tables_out() {
        string o = string("const FI field_table") + (open ? "0" : "") + "[]={", w, t = string("const MI method_table") + (open ? "0" : "") + "[]={";
        for (Cls* c : used_list) if (!c->lambda && !c->iface && !(base.on && base.ids.contains(c->c))) for (Fld* f : c->field_list)
            if (!(f->mods & Static)) o += "{ID_" + c->c + ",\"" + f->name + "\",int(__builtin_offsetof(" + c->cname() + "," + f->c + ")),'" + (ref(field_t(f)) ? 'L' : f->t->k) + "'},";
        o += "{0,nullptr,0,0}};\n";
        int k = 0;
        for (Meth* m : mirrored) {
            string d, as;
            for (size_t i = 0; i < m->ps.size(); ++i) {
                T* p = m->ps[i];
                d += descriptor(p), as += ",a[" + std::to_string(i) + "]." + (ref(p) ? 'l' : char(p->k | 32));
            }
            const char rk = ref(m->ret) ? 'L' : m->ret->k;
            const string call = (m->is(Static) ? m->c + "(" + (as.empty() ? "" : as.substr(1)) : (m->name == "<init>" ? "" : "V_") + m->c + "(o" + as) + ")";
            w += "static void W" + std::to_string(k) + "([[maybe_unused]] O* o,[[maybe_unused]] const JV* a,[[maybe_unused]] JV* r){" + (base.on ? "try{" : "") + ((m->is(Static) || m->name == "<init>") && m->cls->inited ? "ci_" + m->cls->c + "();" : "") + (rk == 'V' ? call : string("r->") + (rk == 'L' ? 'l' : char(rk | 32)) + "=" + call) + (base.on ? ";}catch(Ex& e){*rt_pending_=e.o;}}\n" : ";}\n");
            t += "{ID_" + m->cls->c + "," + quoted(m->name) + "," + quoted(d) + ",'" + rk + "'," + (m->is(Static) ? "true" : "false") + (base.on ? string(",nullptr") : ",W" + std::to_string(k)) + "},";
            if (base.on) method_calls += "rt_method(&new_methods[" + std::to_string(k) + "],(void*)W" + std::to_string(k) + ");";
            ++k;
        }
        return o + w + t + "{0,nullptr,nullptr,0,false,nullptr}};\n";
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
        if (open) for (Meth* m : virt_list) virt_no[m] = int(virt_no.size());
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
        string after = runtime_after;
        if (!jni_used) { size_t x = after.find("#JNI#"), y = after.find("#ENDJNI#"); after.erase(x, y - x); }
        else after.erase(after.find("#JNI#"), 5);
        after.erase(after.find("#ENDJNI#"), 8);
        if (size_t x = after.find("NATIVES_LINKED"); x != string::npos) after.replace(x, 14, natives.empty() ? "false" : "true");
        o += after;
        dispatch_out(o, order, arr_ids, next);
        inits_out(o);
        factories_out(o);
        o += bodies;
        o += tables_out();
        if (open) o += exports_out(order, arr_ids);
        o += "const RI resource_table[]={#RESOURCES#{nullptr,nullptr,0}};\n";
        // A library for a virtual machine, see jvm/jvm.cpp, is asked for main by another name.
        o += string(shared ? "extern \"C\" __attribute__((visibility(\"default\"))) int ftlc_java_main" : "int main") + "(int argc,char**argv){rt_start(argc,argv);int rc=0;try{" + string(main_->cls->inited ? "ci_" + main_->cls->c + "();" : "");
        string self_ = main_static ? "" : "K_" + main_->cls->ctors[0]->c + "()";
        o += main_->c + "(" + self_ + (main_args ? string(main_static ? "" : ",") + "rt_args(argc,argv)" : "") + ");";
        o += "}catch(Ex& e){rc=1;try{M_java_lang_Throwable_uncaught(e.o);}catch(Ex&){}}M_java_lang_Thread_finish();rt_end();return rc;}\n";
        return o;
    }
    void factories_out(string& o) {
        for (Meth* m : factories) {
            Cls* c = m->cls;
            string ps, in, as, held;
            const bool en = is_enum(c);
            if (en) ps += ",O* nm,int32_t od", in += "((C_java_lang_Enum*)t)->f_name=nm;((C_java_lang_Enum*)t)->f_ordinal=od;";
            if (c->inner) ps += ",O* o0", held += "Ref ho=o0;", in += obj(c, "t") + "->o0=ho;";
            for (Var* v : c->caps) ps += "," + cty(v->t) + " c_" + v->c, held += ref(v->t) ? "Ref h_" + v->c + "=c_" + v->c + ";" : "", in += obj(c, "t") + "->c_" + v->c + "=" + (ref(v->t) ? "h_" : "c_") + v->c + ";";
            for (size_t i = 0; i < m->ps.size(); ++i) ps += "," + cty(m->ps[i]) + " a" + std::to_string(i), held += ref(m->ps[i]) ? "Ref r" + std::to_string(i) + "=a" + std::to_string(i) + ";" : "", as += (ref(m->ps[i]) ? ",r" : ",a") + std::to_string(i);
            o += "static O* K_" + m->c + "(" + (ps.empty() ? "" : ps.substr(1)) + "){" + held + "Ref t=gmk_obj(sizeof(" + c->cname() + "),ID_" + c->c + ");" + in + m->c + "(t" + as + ");return t;}\n";
        }
    }
    bool is_enum(Cls* c) {
        for (Cls* k = c; k; k = k->sup ? k->sup->c : nullptr) if (k->d && k->d->kind == ClassDecl::Enum) return true;
        return false;
    }
    bool subtype(T* a, T* b) { return a->k == 'L' && b->k == 'L' ? is_a(a->c, b->c) : sub(a, b); }
    vector<T*> by_id;  // erased types by number
    void number(const vector<Cls*>& order, const std::map<T*, int>& arr_ids, int n) {
        by_id.assign(n, nullptr);
        for (Cls* c : order) by_id[ids[c].first] = mk('L', c);
        for (auto& [t, i] : arr_ids) by_id[i] = t;
    }
    void tests_out(string& o, const vector<Cls*>& order, const std::map<T*, int>& arr_ids, int n) {
        if (!base.on) number(order, arr_ids, n);
        // (cast messages need the names)
        o += "[[noreturn,gnu::cold,gnu::noinline]] static void bad_cast(O*,int);\n";
        for (auto& [t, name] : tests) {
            string c;
            if (t == Object_) c = "o!=nullptr";
            else if (t->k == 'L' && !t->c->iface && !base.on) {
                auto [lo, hi] = ids[t->c];
                // Only classes that are ever made count.
                int a = 0, b = 0, count = 0;
                for (int i = lo; i <= hi; ++i) if (by_id[i]->c->made || open) { if (!count++) a = i; b = i; }
                c = !count ? "false" : a == b ? "o&&o->id==" + std::to_string(a) : "o&&unsigned(o->id-" + std::to_string(a) + ")<=" + std::to_string(b - a) + "u";
            } else {
                vector<int> yes;
                for (int i = 10; i < n; ++i) if (by_id[i] && (by_id[i]->k == 'A' || by_id[i]->c->made || open) && subtype(by_id[i], t)) yes.push_back(i);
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
            if (open && t != Object_) c = "(" + c + ")||(o&&o->id>=" + std::to_string(n) + "&&rt_is(o->id,ID_" + name + "))";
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
    static constexpr int width[] = {1, 1, 2, 2, 4, 8, 4, 8, 0};
    int id_of(T* t, const std::map<T*, int>& arr_ids) {
        if (t->k == 'A') { auto i = arr_ids.find(t); return i == arr_ids.end() ? 0 : i->second; }
        auto i = ids.find(t->c);
        return i == ids.end() ? 0 : i->second.first;
    }
    // All that an object of this type is, for tests with types that come later
    string above_list(T* t, string& body) {
        if (!open) return "";
        string l;
        for (int i = 10; i < int(by_id.size()); ++i) if (by_id[i] && by_id[i] != t && subtype(t, by_id[i])) l += std::to_string(i) + ",";
        const string n = "AB_" + std::to_string(++uid);
        body += "static const int " + n + "[]={" + l + "0};\n";
        return "," + n;
    }
    string row_store, row_values, method_calls;  // (functions of a module are given by code)
    string info_row(T* t, const std::map<T*, int>& arr_ids, string& body) {
        auto arr_of = [&](T* q) { auto i = arr_ids.find(arr(q)); return i == arr_ids.end() ? 0 : i->second; };
        string refs = "nullptr", store = "nullptr", values = "nullptr";
        int elem = 0, w = 0, flags = 0, super = 0;
        if (t->k == 'A') {
            elem = prim(t->e) ? int(string("ZBSCIJFD").find(t->e->k)) + 1 : t->e->k == 'A' ? arr_ids.at(t->e) : ids[t->e->c].first;
            w = prim(t->e) ? width[string("ZBSCIJFD").find(t->e->k)] : -2;
            if (ref(t->e) && t->e != Object_) store = "is_" + tests.at(t->e);
            super = ids[Object_->c].first, flags = 2;
        } else {
            Cls* c = t->c;
            flags = c->iface ? 4 : 0;
            if (c->mods & Abstract) flags |= 1;
            if (c->c != "java_lang_ref_SoftReference" && sub(t, mk('L', need("java.lang.ref.Reference")))) flags |= 8;
            if (c->d && c->d->kind == ClassDecl::Enum) flags |= 16;
            if (c->sup) super = ids[c->sup->c].first;
            if (enum_lits.contains(c)) body += "static O* EV_" + c->c + "(int){ci_" + c->c + "();return " + c->meths["values"][0]->c + "();}\n", values = "EV_" + c->c;
            if (c->made) {
                string l;
                for (Cls* k = c; k; k = k->sup ? k->sup->c : nullptr) {
                    if (k->inner) l += "__builtin_offsetof(" + k->cname() + ",o0),";
                    for (Var* v : k->caps) if (ref(v->t)) l += "__builtin_offsetof(" + k->cname() + ",c_" + v->c + "),";
                    for (Fld* f : k->field_list) if (!(f->mods & Static) && ref(field_t(f)) && !(f->name == "referent" && k->full == "java.lang.ref.Reference")) l += "__builtin_offsetof(" + k->cname() + "," + f->c + "),";
                }
                if (!l.empty()) body += "static const uint16_t RO_" + c->c + "[]={" + l + "0};\n", refs = "RO_" + c->c;
                w = -1;
            }
        }
        if (base.on) {
            row_store = store == "nullptr" ? store : "(void*)" + store, row_values = values == "nullptr" ? values : "(void*)" + values;
            store = values = "nullptr";
        }
        return "{\"" + java_name(t) + "\"," + std::to_string(arr_of(t)) + "," + std::to_string(elem) + "," + (w == -2 ? string("sizeof(O*)") : w < 0 ? "sizeof(" + t->c->cname() + ")" : std::to_string(w)) + "," + refs + ","
             + store + "," + std::to_string(flags) + "," + std::to_string(super) + "," + values + above_list(t, body) + "}";
    }
    void info_out(string& o, const vector<Cls*>& order, const std::map<T*, int>& arr_ids, int n) {
        string rows = "{\"?\"},", body;
        static const char* const ps[] = {"boolean", "byte", "short", "char", "int", "long", "float", "double", "void"};
        auto arr_of = [&](T* t) { auto i = arr_ids.find(arr(t)); return i == arr_ids.end() ? 0 : i->second; };
        for (int i = 0; i < 9; ++i) rows += string("{\"") + ps[i] + "\"," + std::to_string(i < 8 ? arr_of(prim_t("ZBSCIJFD"[i])) : 0) + ",0," + std::to_string(width[i]) + ",nullptr,nullptr,1},";
        for (int i = 10; i < n; ++i) rows += info_row(by_id[i], arr_ids, body) + ",\n";
        o += body + "const KI kinfo" + (open ? "0" : "") + "[]={" + rows + "};\n";
        o += "static bool is_kind(O*o,int id){switch(id){";
        for (auto& [t, name] : tests) o += "case ID_" + name + ":return is_" + name + "(o);";
        o += "default:for(int k=o?o->id:0;k;k=kinfo[k].super)if(k==id)return true;return false;}}\n";
    }
    string throw_out() {
        string s = "[[noreturn,gnu::cold,gnu::noinline]] static void throw_new(int k,const char*m){Ref t=m?jstr(m):nullptr;Ref e;switch(k){";
        int k = 0;
        for (const char* n : made_by_runtime) {
            Meth* m = thrown[n];
            s += (size_t(k) + 1 == std::size(made_by_runtime) ? "default" : "case " + std::to_string(k)) + ":e=mk_obj(sizeof(" + m->cls->cname() + "),ID_" + m->cls->c + ");" + m->c + "(e,t" + (m->ps.size() == 2 ? ",nullptr" : "") + ");break;\n";
            ++k;
        }
        return "static O* jstr(const char*);\n" + s + "}jthrow(e);}\n";
    }
    void dispatch_out(string& o, const vector<Cls*>& order, const std::map<T*, int>& arr_ids, int n) {
        (void)order, (void)arr_ids;
        for (Meth* m : virt_list) o += "static " + cty(m->ret) + " V_" + m->c + "(O*" + params(m, false) + ");\n";
        for (Meth* m : virt_list) {
            vector<std::pair<int, Meth*>> to;
            std::set<Meth*> distinct;
            for (int i = 10; i < n; ++i) {
                T* t = by_id[i];
                Meth* r = nullptr;
                if (t->k == 'A') { if (m->cls == Object_->c) r = m; }
                else if (t->c->made && is_a(t->c, m->cls)) r = impl(t->c, m);
                if (!r) continue;
                to.push_back({i, r}), distinct.insert(r);
            }
            string as;
            for (size_t i = 0; i < m->ps.size(); ++i) as += ",a" + std::to_string(i);
            const string ret = m->ret->k == 'V' ? "" : "return ";
            o += "static inline " + cty(m->ret) + " V_" + m->c + "(O* o" + params(m, true) + "){nn(o);";
            if (open) { open_dispatch(o, m, to, as); continue; }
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
    // Classes may come later, and those nobody has made here may be made then: these are asked for by number.
    std::unordered_map<Meth*, int> virt_no;
    void open_dispatch(string& o, Meth* m, const vector<std::pair<int, Meth*>>& to, const string& as) {
        const string ty = cty(m->ret) + "(*)(O*" + params(m, false) + ")", v = m->ret->k == 'V' ? "" : "auto r=";
        if (!to.empty()) {
            const int lo = to[0].first, hi = to.back().first;
            string t;
            size_t k = 0;
            for (int i = lo; i <= hi; ++i) if (to[k].first == i) t += to[k++].second->c + ","; else t += "nullptr,";
            o += "static " + cty(m->ret) + "(*const t[])(O*" + params(m, false) + ")={" + t + "};const unsigned i=unsigned(o->id-" + std::to_string(lo) + ");if(i<" + std::to_string(hi - lo + 1) + "u&&t[i])[[likely]]return t[i](o" + as + ");";
        }
        if (m->cls == Object_->c && !base.on && m->reached) o += "if(kinfo[o->id].flags==2)return " + m->c + "(o" + as + ");";
        o += v + "((" + ty + ")rt_impl(o->id," + std::to_string(virt_no[m]) + ",\"" + m->name + "\"))(o" + as + ");rt_check();" + (v.empty() ? "" : "return r;") + "}\n";
    }
    void table(string& o, Meth* m, const vector<std::pair<int, Meth*>>& to, const string& as, const string& ret) {
        int lo = to[0].first, hi = to.back().first;
        string t;
        size_t k = 0;
        for (int i = lo; i <= hi; ++i) if (to[k].first == i) t += to[k++].second->c + ","; else t += "nullptr,";
        o += "static " + cty(m->ret) + "(*const t[])(O*" + params(m, false) + ")={" + t + "};" + ret + "t[o->id-" + std::to_string(lo) + "](o" + as + ");}\n";
    }
    void inits_out(string& o) {
        for (Cls* c : init_list) o += "static void cl_" + c->c + "();static Init st_" + c->c + ";\n";
        for (Cls* c : init_list) {
            auto i = inits.find(c);
            const bool sup = c->sup && c->sup->c->inited;
            const bool none = (i == inits.end() || i->second.empty());
            o += "static inline void ci_" + c->c + "(){" + (none && !sup ? "" : "if(!st_" + c->c + ".done)[[unlikely]]cl_" + c->c + "();") + "}\n";
        }
        for (Cls* c : init_list) {
            o += "[[gnu::noinline,gnu::cold]] static void cl_" + c->c + "(){Initializing in(st_" + c->c + ");if(!in.mine)return;";
            if (c->sup && c->sup->c->inited) o += "ci_" + c->sup->c->c + "();";
            if (auto i = inits.find(c); i != inits.end()) for (auto& [k, n] : i->second) o += n + "();";
            o += "}\n";
        }
    }
};

}
