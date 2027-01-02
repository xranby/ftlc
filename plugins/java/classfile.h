// MIT License, see LICENSE
// Java's class files, and the jar, zip and jmod files they come in: read into the same declarations as source.
#pragma once
#include <algorithm>
#include <fstream>
#include <memory>
#include "parse.h"

namespace JavaAot {

// ---- archives
struct Inflate {  // RFC 1951
    const uint8_t *p, *e;
    string& o;
    uint32_t bits = 0;
    int n = 0;
    bool bad = false;
    struct Codes { uint16_t count[16]{}, symbol[288]{}; };
    Inflate(const uint8_t* b, size_t len, string& out) : p(b), e(b + len), o(out) {}
    uint32_t take(int k) {
        while (n < k) { if (p >= e) { bad = true; return 0; } bits |= uint32_t(*p++) << n, n += 8; }
        const uint32_t v = bits & ((1u << k) - 1);
        bits >>= k, n -= k;
        return v;
    }
    static void build(Codes& c, const uint8_t* len, int k) {
        c = {};
        for (int i = 0; i < k; ++i) ++c.count[len[i]];
        c.count[0] = 0;
        uint16_t at[16]{};
        for (int i = 1; i < 15; ++i) at[i + 1] = uint16_t(at[i] + c.count[i]);
        for (int i = 0; i < k; ++i) if (len[i]) c.symbol[at[len[i]]++] = uint16_t(i);
    }
    int decode(const Codes& c) {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len < 16 && !bad; ++len) {
            code |= int(take(1));
            const int k = c.count[len];
            if (code - k < first) return c.symbol[index + code - first];
            index += k, first = (first + k) << 1, code <<= 1;
        }
        bad = true;
        return 0;
    }
    bool run() {
        static const uint16_t lens[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258, 0, 0},
                              dists[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577, 0, 0};
        for (bool last = false; !last && !bad;) {
            last = take(1);
            const uint32_t kind = take(2);
            if (kind == 0) {
                bits = 0, n = 0;
                if (e - p < 4) return false;
                const size_t k = p[0] | p[1] << 8;
                p += 4;
                if (size_t(e - p) < k) return false;
                o.append((const char*)p, k), p += k;
                continue;
            }
            if (kind == 3) return false;
            uint8_t len[320]{};
            int nl = 288, nd = 30;
            Codes lit, dist;
            if (kind == 1) {
                for (int i = 0; i < 288; ++i) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
                for (int i = 0; i < 30; ++i) len[288 + i] = 5;
            } else {
                static const uint8_t order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
                nl = int(take(5)) + 257, nd = int(take(5)) + 1;
                const int nc = int(take(4)) + 4;
                uint8_t cl[19]{};
                for (int i = 0; i < nc; ++i) cl[order[i]] = uint8_t(take(3));
                Codes c;
                build(c, cl, 19);
                for (int i = 0; i < nl + nd && !bad;) {
                    const int s = decode(c);
                    if (s < 16) { len[i++] = uint8_t(s); continue; }
                    const uint8_t v = s == 16 && i ? len[i - 1] : 0;
                    for (int k = s == 16 ? 3 + int(take(2)) : s == 17 ? 3 + int(take(3)) : 11 + int(take(7)); k-- && i < 320;) len[i++] = v;
                }
            }
            build(lit, len, nl), build(dist, len + nl, nd);
            while (!bad) {
                int s = decode(lit);
                if (s < 256) { o += char(s); continue; }
                if (s == 256) break;
                s -= 257;
                const size_t k = lens[s] + take(s < 8 || s == 28 ? 0 : (s - 4) / 4);
                const int d = decode(dist);
                const size_t back = dists[d] + take(d < 4 ? 0 : (d - 2) / 2);
                if (back > o.size()) return false;
                for (size_t i = 0; i < k; ++i) o += o[o.size() - back];
            }
        }
        return !bad;
    }
};
// A jar, a zip with source such as OpenJDK's src.zip, or a jmod
struct Archive {
    struct Entry { uint32_t at, packed, size; int how; };
    string path, bytes;
    std::unordered_map<string, Entry> entries;
    uint32_t u(size_t i, int k) const { uint32_t v = 0; while (k--) v = v << 8 | uint8_t(bytes[i + size_t(k)]); return v; }
    bool open(const string& file) {
        path = file;
        std::ifstream f(file, std::ios::binary);
        if (!f) return false;
        bytes.assign(std::istreambuf_iterator<char>(f), {});
        if (bytes.size() < 22) return false;
        size_t end = bytes.size() - 22;
        while (end && u(end, 4) != 0x06054b50) --end;
        if (u(end, 4) != 0x06054b50) return false;
        // (what is before the first entry, as a jmod has, counts in the offsets or not)
        const uint32_t n = u(end + 10, 2), size = u(end + 12, 4), dir = u(end + 16, 4);
        const size_t shift = end - size >= dir ? end - size - dir : 0;
        struct Name { string s; Entry e; };
        vector<Name> all;
        std::set<string> modules;
        for (size_t p = end - size, i = 0; i < n && p + 46 <= end && u(p, 4) == 0x02014b50; ++i) {
            const size_t k = u(p + 28, 2);
            string s = bytes.substr(p + 46, k);
            if (s.ends_with("/module-info.java")) modules.insert(s.substr(0, s.size() - 16));
            if (!s.ends_with("/")) all.push_back({s, {uint32_t(u(p + 42, 4) + shift), u(p + 20, 4), u(p + 24, 4), int(u(p + 10, 2))}});
            p += 46 + k + u(p + 30, 2) + u(p + 32, 2);
        }
        std::unordered_map<string, int> version;
        for (Name& q : all) {
            string& s = q.s;
            int v = 0;
            if (s.starts_with("classes/") && file.ends_with(".jmod")) s = s.substr(8);
            else if (s.starts_with("META-INF/versions/")) {  // for a newer Java: the newest counts
                v = atoi(s.c_str() + 18);
                if (v > 25) continue;
                s = s.substr(s.find('/', 18) + 1);
            } else if (size_t d = s.find('/'); d != string::npos && modules.contains(s.substr(0, d + 1))) s = s.substr(d + 1);
            if (auto i = version.find(s); i != version.end() && i->second >= v) continue;
            version[s] = v, entries[s] = q.e;
        }
        return true;
    }
    bool read(const string& name, string& out) const {
        auto i = entries.find(name);
        if (i == entries.end()) return false;
        const Entry& e = i->second;
        const size_t at = e.at + 30 + u(e.at + 26, 2) + u(e.at + 28, 2);
        if (at + e.packed > bytes.size()) return false;
        out.clear();
        if (e.how == 0) { out = bytes.substr(at, e.packed); return true; }
        out.reserve(e.size);
        Inflate z((const uint8_t*)bytes.data() + at, e.packed, out);
        return e.how == 8 && z.run();
    }
    static bool is(const string& s) { return s.ends_with(".jar") || s.ends_with(".zip") || s.ends_with(".jmod"); }
};

// ---- class files
struct ClassFile {
    struct Ref { string cls, name, desc; int kind = 0; bool iface = false; };
    struct Boot { Ref m; vector<int> args; };
    string b, name;  // java/util/Map$Entry
    vector<uint32_t> cp;
    vector<uint8_t> tag;
    vector<Boot> boots;
    size_t end = 0;  // of the constants
    uint32_t u(size_t i, int k) const { uint32_t v = 0; for (int q = 0; q < k; ++q) v = v << 8 | uint8_t(i + size_t(q) < b.size() ? b[i + size_t(q)] : 0); return v; }
    string utf(int i) const { return i > 0 && size_t(i) < cp.size() ? b.substr(cp[size_t(i)] + 2, u(cp[size_t(i)], 2)) : string(); }
    string str(int i) const { return utf(int(u(cp[size_t(i)], 2))); }  // of a class, a string, a method type
    int64_t j(int i) const { return int64_t(uint64_t(u(cp[size_t(i)], 4)) << 32 | u(cp[size_t(i)] + 4, 4)); }
    Ref ref(int i) const {
        const uint32_t at = cp[size_t(i)], nt = cp[u(at + 2, 2)];
        Ref r;
        if (tag[size_t(i)] >= 9 && tag[size_t(i)] <= 11) r.cls = str(int(u(at, 2)));
        r.name = utf(int(u(nt, 2))), r.desc = utf(int(u(nt + 2, 2))), r.iface = tag[size_t(i)] == 11;
        return r;
    }
    Ref handle(int i) const { Ref r = ref(int(u(cp[size_t(i)] + 1, 2))); r.kind = int(u(cp[size_t(i)], 1)); return r; }
    static Ustr ustr(const string& s) {  // (Java's own UTF-8)
        Ustr o;
        for (size_t i = 0; i < s.size();) {
            const uint8_t c = uint8_t(s[i]);
            auto at = [&](size_t k) { return uint32_t(uint8_t(i + k < s.size() ? s[i + k] : 0) & 0x3f); };
            if (c < 0x80) o += char16_t(c), ++i;
            else if (c < 0xe0) o += char16_t((c & 0x1f) << 6 | at(1)), i += 2;
            else o += char16_t((c & 0x0fu) << 12 | at(1) << 6 | at(2)), i += 3;
        }
        return o;
    }
};
struct BinCode {
    const ClassFile* f;
    size_t at, len;  // the instructions
    int locals;
    struct Handler { int from, to, at, type; };
    vector<Handler> handlers;
};

struct ClassReader {
    const std::function<bool(const string&, string&)>& get;  // a class file by its name
    string pkg;
    explicit ClassReader(const std::function<bool(const string&, string&)>& g) : get(g) {}

    static N* name(const string& s, char how = 'f') { N* n = new N{K::TName}; n->s = s, n->lit = how; return n; }
    static N* prim(const char* s) { N* n = new N{K::TPrim}; n->s = s; return n; }
    static N* array(N* e) { N* n = new N{K::TArr}; n->l = e; return n; }
    // Descriptors and signatures
    static N* type(const string& s, size_t& p) {
        switch (s[p++]) {
            case 'Z': return prim("boolean"); case 'B': return prim("byte"); case 'S': return prim("short"); case 'C': return prim("char");
            case 'I': return prim("int"); case 'J': return prim("long"); case 'F': return prim("float"); case 'D': return prim("double");
            case 'V': return prim("void");
            case '[': return array(type(s, p));
            case 'T': { const size_t e = s.find(';', p); N* n = name(s.substr(p, e - p), 'v'); p = e + 1; return n; }
            case 'L': {
                size_t b = p;
                while (p < s.size() && !strchr("<;.", s[p])) ++p;
                N* n = name(s.substr(b, p - b));
                for (;;) {
                    if (s[p] == '<') {
                        for (++p; s[p] != '>';) {
                            if (s[p] == '*') { ++p; n->c.push_back(new N{K::TWild}); continue; }
                            if (s[p] == '+' || s[p] == '-') { N* w = new N{K::TWild}; w->s = s[p] == '+' ? "extends" : "super", ++p, w->l = type(s, p), n->c.push_back(w); continue; }
                            n->c.push_back(type(s, p));
                        }
                        ++p;
                    }
                    if (s[p] != '.') break;
                    b = ++p;
                    while (!strchr("<;.", s[p])) ++p;
                    N* in = new N{K::TName};
                    in->s = s.substr(b, p - b), in->l = n, n = in;
                }
                ++p;
                return n;
            }
            default: return name("java/lang/Object");
        }
    }
    static vector<N*> variables(const string& s, size_t& p) {
        vector<N*> v;
        if (s[p] != '<') return v;
        for (++p; s[p] != '>';) {
            const size_t e = s.find(':', p);
            N* n = new N{K::TVar};
            n->s = s.substr(p, e - p), p = e;
            while (s[p] == ':') if (s[++p] != ':') n->c.push_back(type(s, p));
            v.push_back(n);
        }
        ++p;
        return v;
    }
    static vector<N*> params(const string& d, size_t& p) {
        vector<N*> v;
        if (d[p] == '(') for (++p; p < d.size() && d[p] != ')';) v.push_back(type(d, p));
        ++p;
        return v;
    }
    static uint32_t mods(uint32_t a) {
        return (a & 1 ? Public : 0u) | (a & 2 ? Private : 0u) | (a & 4 ? Protected : 0u) | (a & 8 ? Static : 0u) | (a & 16 ? Final : 0u) | (a & 0x400 ? Abstract : 0u);
    }
    static string name_of(const string& bytes, const Source* s) {  // of the class in a file
        ClassFile f;
        f.b = bytes;
        if (bytes.size() < 24 || f.u(0, 4) != 0xcafebabe) fail(s, 0, "this is not a class file");
        pool(f, s);
        return f.str(int(f.u(f.end + 2, 2)));
    }
    static void pool(ClassFile& f, const Source* src) {
        size_t p = 8;
        const int n = int(f.u(p, 2));
        p += 2, f.cp.resize(size_t(n)), f.tag.resize(size_t(n));
        for (int i = 1; i < n; ++i) {
            const int t = int(f.u(p++, 1));
            f.tag[size_t(i)] = uint8_t(t), f.cp[size_t(i)] = uint32_t(p);
            switch (t) {
                case 1: p += 2 + f.u(p, 2); break;
                case 3: case 4: case 9: case 10: case 11: case 12: case 17: case 18: p += 4; break;
                case 5: case 6: p += 8, ++i; break;
                case 7: case 8: case 16: case 19: case 20: p += 2; break;
                case 15: p += 3; break;
                default: fail(src, 0, "this class file is damaged");
            }
        }
        f.end = p;
    }

    // The class, with those that are its members. null: it is a member itself, and outer says of which.
    ClassDecl* read(const string& bytes, Source* src, string& outer, const string& want = {}) {
        ClassFile* f = new ClassFile;
        f->b = bytes;
        if (bytes.size() < 24 || f->u(0, 4) != 0xcafebabe) fail(src, 0, "this is not a class file");
        pool(*f, src);
        size_t p = f->end;
        const uint32_t acc = f->u(p, 2);
        f->name = f->str(int(f->u(p + 2, 2)));
        const string super = f->u(p + 4, 2) ? f->str(int(f->u(p + 4, 2))) : "";
        p += 6;
        vector<string> ifs;
        for (uint32_t k = f->u(p, 2); k--;) p += 2, ifs.push_back(f->str(int(f->u(p, 2))));
        p += 2;
        ClassDecl* d = new ClassDecl;
        d->src = src, d->bin = f;
        const size_t slash = f->name.rfind('/');
        d->name = slash == string::npos ? f->name : f->name.substr(slash + 1);
        d->mods = mods(acc);
        d->kind = acc & 0x2000 ? ClassDecl::Annotation : acc & 0x200 ? ClassDecl::Interface : super == "java/lang/Enum" ? ClassDecl::Enum : super == "java/lang/Record" ? ClassDecl::Record : ClassDecl::Class;
        // The attributes of the class are at the end
        const size_t fields = p;
        auto skip_attrs = [&](size_t& q) { for (uint32_t k = f->u(q, 2), i = (q += 2, 0); i < k; ++i) q += 6 + f->u(q + 2, 4); };
        for (int part = 0; part < 2; ++part) for (uint32_t k = f->u(p, 2), i = (p += 2, 0); i < k; ++i) p += 6, skip_attrs(p);
        string sig;
        vector<string> members;
        vector<std::pair<string, uint32_t>> nested;
        for (uint32_t k = f->u(p, 2), i = (p += 2, 0); i < k; ++i) {
            const string a = f->utf(int(f->u(p, 2)));
            const size_t q = p + 6;
            if (a == "Signature") sig = f->utf(int(f->u(q, 2)));
            else if (a == "BootstrapMethods") {
                size_t r = q + 2;
                for (uint32_t m = f->u(q, 2); m--;) {
                    ClassFile::Boot bt;
                    bt.m = f->handle(int(f->u(r, 2)));
                    const uint32_t c = f->u(r + 2, 2);
                    for (uint32_t x = 0; x < c; ++x) bt.args.push_back(int(f->u(r + 4 + 2 * x, 2)));
                    r += 4 + 2 * c, f->boots.push_back(bt);
                }
            } else if (a == "InnerClasses") {
                for (uint32_t m = 0; m < f->u(q, 2); ++m) {
                    const size_t r = q + 2 + 8 * m;
                    const string in = f->str(int(f->u(r, 2))), out = f->u(r + 2, 2) ? f->str(int(f->u(r + 2, 2))) : "";
                    if (out.empty() || !f->u(r + 4, 2)) { if (in == f->name) d->mods = mods(f->u(r + 6, 2)) | Static; continue; }
                    if (in == f->name) {
                        if (out != want) { outer = out; return nullptr; }
                        d->name = f->utf(int(f->u(r + 4, 2))), d->mods = mods(f->u(r + 6, 2));
                    } else if (out == f->name) nested.push_back({in, f->u(r + 6, 2)});
                }
            } else if (a == "Record") {
                size_t r = q + 2;
                for (uint32_t m = f->u(q, 2); m--;) {
                    N* c = new N{K::Param};
                    c->s = f->utf(int(f->u(r, 2)));
                    size_t z = 0;
                    c->ty = type(f->utf(int(f->u(r + 2, 2))), z);
                    r += 4;
                    for (uint32_t x = f->u(r, 2), y = (r += 2, 0); y < x; ++y) {
                        if (f->utf(int(f->u(r, 2))) == "Signature") z = 0, c->ty = type(f->utf(int(f->u(r + 6, 2))), z);
                        r += 6 + f->u(r + 2, 4);
                    }
                    d->comps.push_back(c);
                }
            }
            p = q + f->u(p + 2, 4);
        }
        if (!sig.empty()) {
            size_t q = 0;
            d->tparams = variables(sig, q);
            N* e = type(sig, q);
            if (d->kind != ClassDecl::Interface && d->kind != ClassDecl::Annotation && !super.empty()) d->ext = e;
            while (q < sig.size()) d->impls.push_back(type(sig, q));
        } else {
            if (d->kind != ClassDecl::Interface && d->kind != ClassDecl::Annotation && !super.empty()) d->ext = name(super);
            for (const string& s : ifs) d->impls.push_back(name(s));
        }
        p = fields;
        for (uint32_t k = f->u(p, 2), i = (p += 2, 0); i < k; ++i) {
            const uint32_t a = f->u(p, 2);
            const string nm = f->utf(int(f->u(p + 2, 2))), ds = f->utf(int(f->u(p + 4, 2)));
            FieldDecl* x = new FieldDecl{nm, nullptr, nullptr, mods(a) | (a & 0x40 ? Volatile : 0u), 0};
            size_t z = 0;
            x->ty = type(ds, z);
            p += 6;
            for (uint32_t m = f->u(p, 2), j = (p += 2, 0); j < m; ++j) {
                const string at = f->utf(int(f->u(p, 2)));
                if (at == "Signature") z = 0, x->ty = type(f->utf(int(f->u(p + 6, 2))), z);
                if (at == "ConstantValue" && a & 8) x->init = constant(f, int(f->u(p + 6, 2)), ds);
                p += 6 + f->u(p + 2, 4);
            }
            if (a & 0x4000) d->consts.push_back(nm);
            d->members.push_back({Member::Field, x, nullptr, nullptr, nullptr, x->mods});
        }
        for (uint32_t k = f->u(p, 2), i = (p += 2, 0); i < k; ++i) {
            const uint32_t a = f->u(p, 2);
            const string nm = f->utf(int(f->u(p + 2, 2))), ds = f->utf(int(f->u(p + 4, 2)));
            MethodDecl* m = new MethodDecl;
            m->name = nm, m->desc = ds;
            m->mods = mods(a) | (a & 0x20 ? Sync_ : 0u) | (a & 0x80 ? Varargs : 0u) | (a & 0x100 ? Native : 0u) | (a & 0x40 ? Bridge : 0u);
            size_t z = 0;
            vector<N*> ps = params(ds, z);
            m->ret = type(ds, z);
            p += 6;
            for (uint32_t q = f->u(p, 2), j = (p += 2, 0); j < q; ++j) {
                const string at = f->utf(int(f->u(p, 2)));
                if (at == "Signature") {
                    const string s = f->utf(int(f->u(p + 6, 2)));
                    z = 0;
                    vector<N*> tv = variables(s, z), g = params(s, z);
                    // (it does not tell of parameters that the compiler has added)
                    if (g.size() == ps.size()) m->tparams = tv, ps = g, m->ret = type(s, z);
                } else if (at == "Code") {
                    const size_t c = p + 6;
                    BinCode* bc = new BinCode{f, c + 8, f->u(c + 4, 4), int(f->u(c + 2, 2)), {}};
                    size_t h = bc->at + bc->len;
                    for (uint32_t e = f->u(h, 2), y = (h += 2, 0); y < e; ++y, h += 8) bc->handlers.push_back({int(f->u(h, 2)), int(f->u(h + 2, 2)), int(f->u(h + 4, 2)), int(f->u(h + 6, 2))});
                    m->code = bc;
                }
                p += 6 + f->u(p + 2, 4);
            }
            for (size_t x = 0; x < ps.size(); ++x) { N* q = new N{K::Param}; q->s = "p" + std::to_string(x), q->ty = ps[x]; m->params.push_back(q); }
            if (nm == "<clinit>") { d->members.push_back({Member::Init, nullptr, m, nullptr, nullptr, Static}); continue; }
            if (nm == "<init>") m->ret = nullptr;
            d->members.push_back({nm == "<init>" ? Member::Ctor : Member::Method, nullptr, m, nullptr, nullptr, m->mods});
        }
        for (auto& [in, a2] : nested) {
            string t, o;
            if (!get(in + ".class", t)) continue;
            if (ClassDecl* c = read(t, src, o, f->name)) d->members.push_back({Member::Class, nullptr, nullptr, nullptr, c, c->mods});
        }
        return d;
    }
    static N* constant(const ClassFile* f, int i, const string& desc) {
        N* n = new N{K::Lit};
        char b[40];
        switch (f->tag[size_t(i)]) {
            case 3: {
                const int32_t v = int32_t(f->u(f->cp[size_t(i)], 4));
                n->lit = 'i', n->s = std::to_string(v);
                if (desc == "Z") n->lit = 'z', n->s = v ? "true" : "false";
                if (desc == "C") n->lit = 'c', n->u = Ustr(1, char16_t(v));
                return n;
            }
            case 4: { const uint32_t v = f->u(f->cp[size_t(i)], 4); float x; memcpy(&x, &v, 4); snprintf(b, sizeof b, "%a", double(x)); n->lit = 'f', n->s = b; return n; }
            case 5: n->lit = 'l', n->s = std::to_string(f->j(i)); return n;
            case 6: { const int64_t v = f->j(i); double x; memcpy(&x, &v, 8); snprintf(b, sizeof b, "%a", x); n->lit = 'd', n->s = b; return n; }
            case 8: n->lit = 's', n->u = ClassFile::ustr(f->str(i)); return n;
            default: return nullptr;
        }
    }
};

}
