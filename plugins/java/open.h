// MIT License, see LICENSE
// (a part of struct Program) Programs that stay open: classes that were not there when they were compiled are compiled as they are
// asked for, to a library, and loaded. A program tells by name what it has; a module has the rest, and tells of it in turn.
//
// No exception can leave a library that ftlc has made, and no library sees a program's symbols. So each function is given away as
// one that puts its exception aside (X_...), and whoever calls it looks there, and throws it again.

    struct Runtime { const char *ret, *name, *params, *args; };
    static constexpr Runtime runtime_functions[] = {
        {"void", "throw_new", "int k,const char* m", "k,m"}, {"O*", "mk_obj", "size_t n,int id", "n,id"}, {"O*", "gmk_obj", "size_t n,int id", "n,id"},
        {"O*", "new_array", "int id,int n,size_t w", "id,n,w"}, {"O*", "newmulti", "const int* id,const int* n,int k", "id,n,k"}, {"O*", "arrclone", "O* a", "a"},
        {"O*", "catn", "O** p,int k", "p,k"}, {"O*", "S_Z", "bool v", "v"}, {"O*", "S_C", "char16_t v", "v"}, {"O*", "S_J", "int64_t v", "v"}, {"O*", "S_I", "int32_t v", "v"},
        {"O*", "S_D", "double v", "v"}, {"O*", "S_F", "float v", "v"}, {"O*", "strof", "O* o", "o"}, {"O*", "strn", "O* o", "o"}, {"bool", "streq", "O* a,O* b", "a,b"},
        {"O*", "class_obj", "int id", "id"}, {"void", "bad_cast", "O* o,int id", "o,id"}, {"void", "monitor_enter", "O* o,int n", "o,n"}, {"int", "monitor_exit", "O* o,bool all", "o,all"},
        {"void", "leave", "", ""}, {"void", "enter_again", "", ""}, {"void", "jni_check", "", ""}, {"void", "jni_start", "", ""}, {"void*", "jni_find", "const char* a,const char* b", "a,b"},
        {"void*", "rt_impl", "int id,int k,const char* n", "id,k,n"}, {"bool", "rt_is", "int id,int t", "id,t"}, {"void", "rt_class", "int id,const KI* k,void* s,void* v", "id,k,s,v"}, {"bool", "rt_fits", "int id,O* v", "id,v"}, {"void", "rt_array", "int e,int a", "e,a"},
        {"void", "rt_add", "int k,int id,void* p", "k,id,p"}, {"void", "rt_name", "const char* n,void* p", "n,p"}, {"void", "rt_root", "O** p", "p"}, {"void", "rt_field", "const FI* f", "f"},
        {"void", "rt_method", "const MI* m,void* c", "m,c"}, {"void", "rt_text", "const char* s", "s"}, {"void", "rt_init_begin", "Init* i,int* mine", "i,mine"}, {"void", "rt_init_end", "Init* i", "i"}};

    string given_away(const string& ret, const string& name, const string& ps, const string& as) {
        const bool v = ret == "void";
        return "static " + ret + " X_" + name + "(" + ps + "){try{" + (v ? "" : "return ") + name + "(" + as + ");}catch(Ex& e){" + (base.on ? "*rt_pending_" : "rt_pending") + "=e.o;" + (v ? "" : "return (" + ret + ")0;") + "}}\n";
    }
    static string asked_for(const string& ret, const string& name, const string& ps, const string& as) {
        const bool v = ret == "void";
        return "static void* h_" + name + ";static " + ret + " " + name + "(" + ps + "){" + (v ? "" : "const auto r=") + "((" + ret + "(*)(" + ps + "))h_" + name + ")(" + as + ");rt_check();" + (v ? "" : "return r;") + "}\n";
    }
    // An address that the other side can call: in a library each is, in a program it has to be asked for. (ftlc's builtin does not
    // prepare a thread that is new to a library.)
    string callable(const string& f) { return base.on || shared ? f : "__builtin_ftl_callback(" + f + ")"; }
    struct Sign { string ps, as; };
    Sign sign(Meth* m, bool self) {
        Sign s;
        if (self) s.ps = ",O* o", s.as = ",o";
        for (size_t i = 0; i < m->ps.size(); ++i) s.ps += "," + cty(m->ps[i]) + " a" + std::to_string(i), s.as += ",a" + std::to_string(i);
        if (!s.ps.empty()) s.ps.erase(0, 1), s.as.erase(0, 1);
        return s;
    }

    // ---- a program that others can come to
    void open_up() {
        jni_used = enum_values = true;
        size_t seen = 0, made_ = 0;
        do {
            settle();
            // The program's own classes may be all that a module knows of it.
            for (; seen < used_list.size(); ++seen) {
                Cls* c = used_list[seen];
                if (!c->d || c->local || c->lambda || !c->src || !(c->src->user || c->src->path.starts_with(roots[0]))) continue;
                need_ctors(c);
                for (auto& [n, v] : c->meths) for (Meth* m : v) { sig_of(m); if (m->is(Static | Private)) reach(m); else { virt(m); if (!m->is(Abstract)) reach(m); } }
                for (Meth* m : c->ctors) sig_of(m), reach(m);
                for (Fld* f : c->field_list) if (f->mods & Static) use_static(f);
                want_init(c);
            }
            // What cannot be named has to do all that its interfaces ask for.
            for (; made_ < made_list.size(); ++made_) {
                Cls* c = made_list[made_];
                if (!c->lambda && !c->local && (!c->d || !c->d->bin || c->outer || c->binary.find('$') == string::npos)) continue;
                if (base.on && base.ids.contains(c->c)) continue;
                for (Cls* i : vector<Cls*>(above(c).begin(), above(c).end()))
                    for (auto& [n, v] : i->meths) if (i->iface) for (Meth* m : v) if (m->is(Abstract)) sig_of(m), virt(m);
            }
        } while (!work.empty() || seen < used_list.size() || made_ < made_list.size());
    }
    string state_of(const vector<Cls*>& classes, const std::map<T*, int>& arr_ids, const vector<string>& names, int next) {
        string s;
        for (Cls* c : classes) {
            s += "C " + std::to_string(ids[c].first) + " " + c->c + " " + (c->binary.empty() ? "?" : c->binary) + " " + (c->made ? "m" : "-") + (c->lambda || c->local || c->anon ? "l" : "-") + " " + std::to_string(c->sup ? ids[c->sup->c].first : 0);
            for (T* i : c->ifs) if (auto k = ids.find(i->c); k != ids.end() && k->second.first) s += " " + std::to_string(k->second.first);
            s += "\n";
        }
        for (auto& [t, i] : arr_ids) if (i && !(base.on && base.ids.contains("A " + std::to_string(i)))) s += "A " + std::to_string(i) + " " + java_name(t) + "\n";
        for (Meth* m : virt_list) if (!base.virts.contains(m->c)) s += "V " + std::to_string(virt_no[m]) + " " + m->c + "\n";
        for (const string& n : names) s += "N " + n + "\n";
        return s + "I " + std::to_string(next) + " " + std::to_string(base.next_virt + int(virt_no.size())) + " " + std::to_string(uid) + "\n";
    }
    static string text_literal(const string& s) {
        string o;
        for (size_t i = 0; i < s.size(); i += 2000) {
            o += "\"";
            for (char c : s.substr(i, 2000)) { if (c == '\n') o += "\\n"; else { if (c == '"' || c == '\\') o += '\\'; o += c; } }
            o += "\"\n";
        }
        return o.empty() ? "\"\"" : o;
    }
    void give(string& o, string& rows, vector<string>& names, const string& ret, const string& name, const string& ps, const string& as) {
        o += given_away(ret, name, ps, as), rows += "rt_name(\"" + name + "\",(void*)" + callable("X_" + name) + ");\n", names.push_back(name);
    }
    void give_methods(string& o, string& rows, vector<string>& names) {
        for (Fld* f : static_work) rows += "rt_name(\"" + f->c + "\",(void*)&" + f->c + ");\n", names.push_back(f->c);
        for (Cls* c : init_list) {  // (one that does nothing is not worth it)
            auto i = inits.find(c);
            if (!base.has("ci_" + c->c) && (!base.on || (i != inits.end() && !i->second.empty()))) give(o, rows, names, "void", "ci_" + c->c, "", "");
        }
        // Functions have no state: a later module makes its own of those of another.
        if (base.on) { give_called(o); return; }
        for (Meth* m : reached_list) {
            if (m->c.starts_with("N_") && string(runtime_after).find(" " + m->c + "(") != string::npos) continue;
            const Sign s = sign(m, !m->is(Static));
            give(o, rows, names, cty(m->ret), m->c, s.ps, s.as);
        }
        for (Cls* c : made_list) if (c->lambda && c->d == nullptr && !c->ctors.empty()) { const Sign s = sign(c->ctors[0], true); give(o, rows, names, cty(c->ctors[0]->ret), c->ctors[0]->c, s.ps, s.as); }
        for (Meth* m : virt_list) { const Sign s = sign(m, true); give(o, rows, names, cty(m->ret), "V_" + m->c, s.ps, s.as); }
    }
    std::set<Meth*> called_back;  // by the program, when it calls a method virtually
    void give_called(string& o) { for (Meth* m : called_back) { const Sign s = sign(m, !m->is(Static)); o += given_away(cty(m->ret), m->c, s.ps, s.as); } }
    vector<string> state_head;  // lines that say where the classes are from
    string exports_out(const vector<Cls*>& order, const std::map<T*, int>& arr_ids) {
        string o, rows;
        vector<string> names;
        vector<string> none;
        for (const Runtime& r : runtime_functions) give(o, rows, none, r.ret, r.name, r.params, r.args);
        for (const char* p : {"ex_first", "kinfo", "rt_pending", "jni_table", "jni_env"}) rows += string("rt_name(\"") + p + "\",(void*)&" + (p[0] == 'e' ? "Ex::first" : p) + ");";
        // The native methods of the runtime, as it declares them
        const string t = runtime_after;
        std::set<string> had;
        for (size_t i = t.find("\nstatic "); i != string::npos; i = t.find("\nstatic ", i + 1)) {
            size_t b = i + 8;
            if (t.compare(b, 7, "inline ") == 0) b += 7;
            const size_t n = t.find(" N_", b), p = t.find('(', b), q = t.find(") {", b), e = t.find('\n', i + 1);
            if (n == string::npos || n > p || p > e || q == string::npos || q > e) continue;
            const string name = t.substr(n + 1, p - n - 1), ret = t.substr(b, n - b);
            string ps = t.substr(p + 1, q - p - 1), as, typed;
            if (!had.insert(name).second || ps.find('(') != string::npos) continue;
            int k = 0;
            for (size_t at = 0; at < ps.size();) {
                const size_t c = std::min(ps.find(',', at), ps.size());
                string one = ps.substr(at, c - at);
                while (one[0] == ' ') one.erase(0, 1);
                size_t w = one.find(' ');  // (the type is the first word)
                typed += (k ? "," : "") + one.substr(0, w) + " a" + std::to_string(k), as += (k ? ",a" : "a") + std::to_string(k), ++k;
                at = c + 1;
            }
            give(o, rows, names, ret, name, typed, as);
        }
        give_methods(o, rows, names);
        string state;
        for (const string& h : state_head) state += h + "\n";
        state += state_of(order, arr_ids, names, int(by_id.size()));
        resources.push_back({"META-INF/ftlc/state", state});  // (it may be megabytes: as a literal in pieces ftlc would copy it again and again)
        // (by code: only there is a function's address one that others can call)
        if (shared) {  // In a library an address is one that others can call: thousands of them are better in a table than in a function.
            for (const auto& [from, to] : {std::pair<string, string>{"rt_name(", "{"}, {");", "},"}}) for (size_t i = 0; (i = rows.find(from, i)) != string::npos; i += to.size()) rows.replace(i, from.size(), to);
            o += "static const struct{const char*n;void*p;}rt_rows[]={" + rows + "};\n", rows = "for(const auto&r:rt_rows)rt_name(r.n,r.p);";
        }
        return o + "static void rt_exports(){" + rows + "}\n";
    }

    // ---- a module
    vector<Cls*> known;  // the program's classes
    std::set<Cls*> known_made;
    std::set<Meth*> virt_used;
    std::map<T*, int> known_arrays;
    // Only the program gives its virtual calls away. Of those of an earlier module there are the numbers: this one makes its own calls.
    bool theirs(Meth* m) { return base.has("V_" + m->c); }
    void note_virtual(Meth* m) override {
        if (!virt_used.insert(m).second || !base.virts.contains(m->c) || theirs(m)) return;
        for (size_t i = 0; i < made_list.size(); ++i) if (is_a(made_list[i], m->cls)) if (Meth* r = impl(made_list[i], m); r && !r->c.empty() && !r->d == !made_list[i]->d) reach(r);
    }
    static bool nameless(Cls* c) { return c->lambda || c->local || c->anon; }
    void load_base(const string& text) {
        struct Row { int id; string c, binary, flags; vector<int> up; };
        vector<Row> rows;
        vector<std::pair<int, string>> arrs, vs;
        std::stringstream ss(text);
        for (string l; std::getline(ss, l);) {
            std::stringstream w(l.size() > 2 ? l.substr(2) : "");
            switch (l[0]) {
                case 'C': { Row r; w >> r.id >> r.c >> r.binary >> r.flags; for (int k; w >> k;) r.up.push_back(k); rows.push_back(r); break; }
                case 'A': { int i; string n; w >> i >> n; arrs.push_back({i, n}); break; }
                case 'V': { int i; string n; w >> i >> n; vs.push_back({i, n}), base.virts[n] = i; break; }
                case 'N': base.names.insert(l.substr(2)); break;
                case 'I': w >> base.next >> base.next_virt >> uid; break;
                default: break;
            }
        }
        std::map<int, Cls*> by;
        std::map<string, Cls*> nameless;
        Source* none = new Source;
        none->path = "?";
        for (const Row& r : rows) {
            Cls*& c = by[r.id];
            if (r.flags[1] != 'l') {
                string n = r.binary;
                std::replace(n.begin(), n.end(), '.', '/');
                if (Cls* q = binary(n); q && q->c == r.c) c = q;
                else if (!c && r.c != r.binary) skips.push_back("the program's class " + r.binary + " is not found as it was");
            }
            if (c) continue;
            c = new Cls;
            c->c = r.c, c->full = c->binary = r.binary, c->simple = r.binary.substr(r.binary.rfind('.') + 1), c->lambda = true, c->header = 2, c->src = none, c->sup = Object_;
            nameless[r.binary] = c;
            if (base.names.contains("M_" + r.c)) c->ctors.push_back(new Meth{"lambda", "M_" + r.c, c, nullptr, 0});
        }
        for (const Row& r : rows) {
            Cls* c = by[r.id];
            base.ids[r.c] = r.id, ids[c] = {r.id, r.id}, known.push_back(c);
            if (!c->d) for (size_t i = 0; i < r.up.size(); ++i) if (auto q = by.find(r.up[i]); q != by.end()) { if (i) c->ifs.push_back(mk('L', q->second)); else c->sup = mk('L', q->second); }
        }
        for (const Row& r : rows) if (r.flags[0] == 'm') by[r.id]->made = true, known_made.insert(by[r.id]), made_list.push_back(by[r.id]);
        for (auto& [i, n] : arrs) {
            string d = n;
            std::replace(d.begin(), d.end(), '.', '/');
            size_t p = 0;
            T* t = nullptr;
            if (const size_t l = n.rfind("[L"); l != string::npos && nameless.contains(n.substr(l + 2, n.size() - l - 3))) { t = mk('L', nameless[n.substr(l + 2, n.size() - l - 3)]); for (size_t k = 0; k <= l; ++k) t = arr(t); }
            else t = soft_type(d, p);
            known_arrays.emplace(t, i), base.ids["A " + std::to_string(i)] = i;
        }
        std::unordered_map<string, Meth*> ms;
        for (Cls* c : known) for (auto& [n, v] : c->meths) for (Meth* m : v) ms[m->c] = m;
        for (auto& [k, n] : vs) if (auto i = ms.find(n); i != ms.end()) { Meth* m = i->second; sig_of(m), m->virt = true, virt_no[m] = k, virt_list.push_back(m); }
    }
    string build_module(const string& text, const string& name) {
        base.on = open = true;
        load_base(text);
        string in = name;
        std::replace(in.begin(), in.end(), '.', '/');
        Cls* c = binary(in);
        if (!c) err("the class " + name + " is not found");
        {
            Saved s(*this);
            enter(c, true, V);
            use(Object_->c), use(String_->c), use(need("java.lang.Enum"));
            array_id(arr(C));
            header(c);
            Mirror m{c->full, {"<init>"}};
            for (auto& [n, v] : c->meths) m.methods.push_back(n);
            mirrors.push_back(m);
            mirror();
        }
        open_up();
        return failures.empty() ? output_module() : string();
    }
    string output_module() {
        // Numbers for what is new
        int next = base.next;
        vector<Cls*> fresh;
        for (Cls* c : used_list) if (!ids.contains(c) || !ids[c].first) ids[c] = {next, next}, ++next, fresh.push_back(c);
        std::map<T*, int> arr_ids = known_arrays;
        vector<T*> new_arrays;
        for (auto& [t, n] : arrays) if (!arr_ids.contains(t)) arr_ids[t] = next++, new_arrays.push_back(t);
        by_id.assign(size_t(next), nullptr);
        for (Cls* c : known) by_id[size_t(ids[c].first)] = mk('L', c);
        for (Cls* c : fresh) by_id[size_t(ids[c].first)] = mk('L', c);
        for (auto& [t, i] : arr_ids) by_id[size_t(i)] = t;
        int k = base.next_virt;
        for (Meth* m : virt_list) if (!virt_no.contains(m)) virt_no[m] = k++;

        const string before = runtime_before;
        string o = before.substr(0, before.find("struct Ex {"));
        o += R"RT(struct Ex {
    O* o; Ex *p, *n;
    static inline Ex** first;  // the program's
    void link() { p = nullptr, n = *first; if (n) n->p = this; *first = this; }
    explicit Ex(O* x) : o(x) { link(); }
    Ex(const Ex& e) : o(e.o) { link(); }
    Ex& operator=(const Ex&) = delete;
    ~Ex() { if (n) n->p = p; if (p) p->n = n; else *first = n; }
};
enum { NPE, AIOOBE, AE, CCE, NASE, OOM, AME, ASE, ME, NFE, IOOBE, CNSE, IMSE, UOE, ULE };
struct Init { bool done; void* by; };
static O** rt_pending_;
static KI* kinfo;
static void** jni_table;
static void** jni_env_;
[[noreturn]] static void jthrow(O* o);
static inline void rt_check() { if (*rt_pending_) [[unlikely]] { O* e = *rt_pending_; *rt_pending_ = nullptr; jthrow(e); } }
)RT";
        if (const size_t x = o.find("#IF open#\nstatic KI* kinfo;"); x != string::npos) o.erase(x, o.find("#END#\n", x) + 6 - x);
        string finds;
        for (const Runtime& r : runtime_functions) {
            string f = asked_for(r.ret, r.name, r.params, r.args);
            if (string(r.name) == "throw_new" || string(r.name) == "bad_cast") f = f.substr(0, f.find(";static ") + 1) + "[[noreturn,gnu::cold,gnu::noinline]] " + f.substr(f.find(";static ") + 1), f.insert(f.rfind('}'), "__builtin_unreachable();");
            if (string(r.name) == "monitor_enter") f = f.replace(f.find("int n){"), 7, "int n=1){");
            if (string(r.name) == "monitor_exit") f = f.replace(f.find("bool all){"), 10, "bool all=false){");
            o += f, finds += string("h_") + r.name + "=find(\"" + r.name + "\");";
        }
        o += R"RT([[noreturn, gnu::cold, gnu::noinline]] static void npe() { throw_new(NPE, nullptr); }
[[noreturn, gnu::cold, gnu::noinline]] static void throw_match() { throw_new(ME, nullptr); }
[[noreturn, gnu::cold, gnu::noinline]] static void bounds(int i, int n) { char b[80]; snprintf(b, sizeof b, "Index %d out of bounds for length %d", i, n); throw_new(AIOOBE, b); }
static inline O* nn(O* o) { if (!o) [[unlikely]] npe(); return o; }
[[noreturn]] static void jthrow(O* o) { nn(o); throw Ex(o); }
struct Initializing {
    Init& i; int mine = 0;
    explicit Initializing(Init& x) : i(x) { rt_init_begin(&i, &mine); }
    Initializing(const Initializing&) = delete;
    ~Initializing() { if (mine) rt_init_end(&i); }
};
struct Synchronized { O* o; explicit Synchronized(O* x) : o(x) { monitor_enter(x); } Synchronized(const Synchronized&) = delete; ~Synchronized() { monitor_exit(o); } };
template <class T> static inline O* newarr(int id, int n) { return new_array(id, n, sizeof(T)); }
template <class T> static inline O* gnewarr(int id, int n) { return new_array(id, n, sizeof(T)); }
static inline O* gnewmulti(const int* id, const int* n, int k) { return newmulti(id, n, k); }
)RT";
        for (size_t i = before.find("//[shared"); i != string::npos; i = before.find("//[shared", i + 1)) o += before.substr(i + 9, before.find("//shared]", i) - i - 9);
        o += "static inline O* aset(O* a, int i, O* v) { O*& p = at<O*>(a, i); if (v && kinfo[a->id].store && !rt_fits(a->id, v)) [[unlikely]] bad_store(v); return p = v; }\n";
        o += "template <class T> static inline O* garrlit(int id, const T* k, int n) { O* o = newarr<T>(id, n); memcpy(ad<T>(o), k, size_t(n) * sizeof(T)); return o; }\n";
        // Numbers of classes, and objects
        o += "enum:int{";
        for (int i = 0; i < 8; ++i) o += string("ID_P_") + "ZBSCIJFD"[i] + "=" + std::to_string(i + 1) + ",";
        o += "ID_P_V=9,";
        for (Cls* c : used_list) o += "ID_" + c->c + "=" + std::to_string(ids[c].first) + ",";
        for (auto& [t, n] : arrays) o += "ID_" + n + "=" + std::to_string(arr_ids[t]) + ",";
        o += "ID_MAX=" + std::to_string(next) + "};\n";
        std::set<Cls*> out_;
        std::function<void(Cls*)> object = [&](Cls* c) {
            if (c->iface || !out_.insert(c).second) return;
            if (c->sup) object(c->sup->c);
            o += "struct " + c->cname() + ":" + (c == Object_->c ? "O" : c->sup->c->cname()) + "{";
            if (c->inner) o += "O*o0;";
            for (Var* v : c->caps) o += cty(v->t) + " c_" + v->c + ";";
            for (Fld* f : c->field_list) if (!(f->mods & Static)) o += cty(field_t(f)) + " " + f->c + ";";
            o += "};\n";
        };
        for (Cls* c : used_list) object(c);
        // What the program has
        for (Meth* m : imported) { const Sign s = sign(m, !m->is(Static)); o += asked_for(cty(m->ret), m->c, s.ps, s.as), finds += "h_" + m->c + "=find(\"" + m->c + "\");"; }
        for (Cls* c : known) if (c->lambda && !c->ctors.empty() && c->ctors[0]->resolved) { Meth* m = c->ctors[0]; const Sign s = sign(m, true); o += asked_for(cty(m->ret), m->c, s.ps, s.as), finds += "h_" + m->c + "=find(\"" + m->c + "\");"; }
        for (Fld* f : imported_statics) { const string n = f->c.substr(4, f->c.size() - 5); o += "static " + cty(f->t) + "* h_" + n + ";\n", finds += "h_" + n + "=(" + cty(f->t) + "*)find(\"" + n + "\");"; }
        for (Meth* m : virt_list) if (theirs(m) && virt_used.contains(m)) { const Sign s = sign(m, true); o += asked_for(cty(m->ret), "V_" + m->c, s.ps, s.as), finds += "h_V_" + m->c + "=find(\"V_" + m->c + "\");"; }
        // And what is new
        string reg;
        for (Fld* f : static_work) { o += "static " + cty(f->t) + " " + f->c + ";\n"; if (ref(f->t)) reg += "rt_root(&" + f->c + ");"; }
        for (auto& [s, i] : literals) {
            const string n = std::to_string(i);
            string d;
            for (char16_t c : s) d += std::to_string(unsigned(c)) + ",";
            o += "static struct{int id,h,n,pad;char16_t d[" + std::to_string(s.size() + 1) + "];}LD" + n + "={ID_A_PC,0," + std::to_string(s.size()) + ",0,{" + d + "0}};static C_java_lang_String LO" + n + "={{{ID_java_lang_String,0}},(O*)&LD" + n + ",0};\n";
        }
        for (Cls* c : used_list) if (c->lambda && c->caps.empty() && !c->inner) o += "static C_" + c->c + " LO_" + c->c + "={{{ID_" + c->c + ",0}}};\n";
        o += protos;
        for (Cls* c : init_list) o += "static void ci_" + c->c + "();\n";
        string t;
        tests_out(t, {}, arr_ids, next);
        if (const size_t x = t.find("[[noreturn,gnu::cold,gnu::noinline]] static void bad_cast(O*,int);\n"); x != string::npos) t.erase(x, 67);
        o += t;
        for (Meth* m : virt_list) if (!theirs(m) && virt_used.contains(m)) o += "static " + cty(m->ret) + " V_" + m->c + "(O*" + params(m, false) + ");\n";
        for (Meth* m : virt_list) {
            const bool numbered = base.virts.contains(m->c), ours = !theirs(m) && virt_used.contains(m);
            vector<std::pair<int, Meth*>> to;
            for (int i = 10; i < next; ++i) {
                T* q = by_id[size_t(i)];
                Meth* r = nullptr;
                if (!q) continue;
                if (q->k == 'A') { if (m->cls == Object_->c && ours) r = m; }
                else if (q->c->made && is_a(q->c, m->cls) && (ours || !known_made.contains(q->c))) r = impl(q->c, m);
                if (!r || (!r->reached && !base.has(r->c)) || r->c.empty()) continue;
                to.push_back({i, r});
            }
            // Who calls it elsewhere asks by its number: for new classes, and if the number is new, for those that nobody else can compile
            for (auto& [i, r] : to) {
                T* q = by_id[size_t(i)];
                if (q->k != 'L' || known_made.contains(q->c) || (!numbered && !nameless(q->c))) continue;
                if (!base.has(r->c)) called_back.insert(r);
                reg += "rt_add(" + std::to_string(virt_no[m]) + "," + std::to_string(i) + "," + (base.has(r->c) ? "h_" + r->c : "(void*)X_" + r->c) + ");";
            }
            if (!ours) continue;
            string as;
            for (size_t i = 0; i < m->ps.size(); ++i) as += ",a" + std::to_string(i);
            o += "static " + cty(m->ret) + " V_" + m->c + "(O* o" + params(m, true) + "){nn(o);";
            open_dispatch(o, m, to, as);
        }
        {   // Initializers: a class of the program may have fields that only the module asks for
            vector<Cls*> all_ = init_list, ours;
            for (Cls* c : all_) if (!base.has("ci_" + c->c)) ours.push_back(c);
            init_list = ours;
            string q;
            inits_out(q);
            for (size_t x; (x = q.find("static inline void ci_")) != string::npos;) q.erase(x + 7, 7);
            o += q, init_list = all_;
            for (Cls* c : all_)
                if (base.has("ci_" + c->c)) {
                    string more;
                    if (auto i = inits.find(c); i != inits.end()) for (auto& [n, f] : i->second) more += f + "();";
                    o += "static void* h_ci_" + c->c + ";static Init st_" + c->c + ";static void ci_" + c->c + "(){((void(*)())h_ci_" + c->c + ")();rt_check();" + (more.empty() ? "" : "if(!st_" + c->c + ".done){Initializing in(st_" + c->c + ");if(in.mine){" + more + "}}") + "}\n";
                    finds += "h_ci_" + c->c + "=find(\"ci_" + c->c + "\");";
                }
        }
        factories_out(o);
        o += bodies;
        string tables = tables_out();
        for (const char* x : {"const FI field_table0[]=", "const MI method_table0[]="}) tables.replace(tables.find(x), strlen(x), x[6] == 'F' ? "static const FI new_fields[]=" : "static const MI new_methods[]=");
        o += tables;
        string body, rows, gives;
        vector<string> names;
        vector<Cls*> tell;
        for (Cls* c : used_list) if (c->made ? !known_made.contains(c) : std::find(fresh.begin(), fresh.end(), c) != fresh.end()) {
            tell.push_back(c);
            const string n = std::to_string(ids[c].first);
            body += "", rows = info_row(mk('L', c), arr_ids, body);
            body += "static const KI ki_" + n + "=" + rows + ";\n", reg += "rt_class(" + n + ",&ki_" + n + "," + row_store + "," + row_values + ");";
        }
        for (T* a : new_arrays) {
            const string n = std::to_string(arr_ids[a]);
            rows = info_row(a, arr_ids, body);
            body += "static const KI ki_" + n + "=" + rows + ";\n", reg += "rt_class(" + n + ",&ki_" + n + "," + row_store + "," + row_values + ");rt_array(" + std::to_string(prim(a->e) ? int(string("ZBSCIJFD").find(a->e->k)) + 1 : id_of(a->e, arr_ids)) + "," + n + ");";
        }
        o += body;
        string given_;
        rows.clear();
        give_methods(given_, rows, names);
        o += given_ + "static void new_names(){" + rows + "}\n";
        for (Cls* c : tell) if (std::find(known.begin(), known.end(), c) == known.end()) {}
        virt_no_new();
        const string state = state_of(tell, arr_ids, names, next);
        o += "extern \"C\" __attribute__((visibility(\"default\"))) void ftlc_java_module(void*(*find)(const char*)){Ex::first=(Ex**)find(\"ex_first\");kinfo=*(KI**)find(\"kinfo\");rt_pending_=(O**)find(\"rt_pending\");jni_table=(void**)find(\"jni_table\");jni_env_=(void**)find(\"jni_env\");\n"
            + finds + "\n" + reg + "\nnew_names();for(const FI* f=new_fields;f->name;++f)rt_field(f);" + method_calls + "\nrt_text(" + text_literal(state) + ");}\n";
        return o;
    }
    void virt_no_new() { std::erase_if(virt_no, [&](auto& q) { return base.virts.contains(q.first->c); }); }
