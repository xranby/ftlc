// MIT License, see LICENSE
// Reads Java source (Java 25, without annotations' meaning) into a tree.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace JavaAot {

using std::string;
using std::vector;
using Ustr = std::u16string;

struct Module;
struct Source {
    Module* mod = nullptr;  // the module it is of
    string path, text, pkg;
    bool user = false, main = false;
    vector<std::pair<string, bool>> imports, static_imports;  // the name, and whether it ends in .*
};
struct Failure {
    const Source* src;
    int pos;
    string text;
};
[[noreturn]] inline void fail(const Source* s, int pos, const string& text) { throw Failure{s, pos, text}; }

enum class K : uint8_t {
    TName, TPrim, TArr, TWild, TInter, TVar,                                                     // types
    Lit, Name, Field, Call, New, NewArr, ArrInit, Index, Un, Post, Bin, Assign, Cond, Cast, InstOf, Lambda, MRef,
    Switch, ClassLit,                                                                            // expressions
    PType, PRec, PAny,                                                                           // patterns
    Block, Local, LocalClass, ExprS, If, While, Do, For, ForEach, Return, Break, Continue, Yield, Throw, Try, Catch,
    Label, Sync, Assert, Empty, Case, Param, CtorCall                                            // statements
};
enum Mod : uint32_t {
    Static = 1, Final = 2, Abstract = 4, Native = 8, Default = 16, Private = 32, Public = 64, Protected = 128,
    Varargs = 256, Arrow = 512, Diamond = 1024, HasDefault = 2048, Volatile = 4096, EnumConst = 8192, Sync_ = 16384,
    Parens = 32768, BlockBody = 65536, Synthetic = 131072, Compact = 262144, Bridge = 524288
};
struct ClassDecl;
struct ClassFile;
struct BinCode;
struct N {
    K k;
    char lit = 0;  // i l f d c s z n
    uint32_t mods = 0;
    int pos = 0;
    int n = 0;
    string s;
    Ustr u;
    N *l = nullptr, *r = nullptr, *x = nullptr, *ty = nullptr;
    vector<N*> c, d;
    ClassDecl* cls = nullptr;
};
struct FieldDecl {
    string name;
    N* ty;
    N* init;
    uint32_t mods;
    int pos;
};
struct MethodDecl {
    string name;
    vector<N*> tparams, params;
    N* ret = nullptr;
    N* body = nullptr;
    uint32_t mods = 0;
    int pos = 0;
    string desc;                    // of a class file: its parameters and result,
    const BinCode* code = nullptr;  // and its instructions
};
struct Member {
    enum Kind : uint8_t { Field, Method, Ctor, Init, Class } kind;
    FieldDecl* f = nullptr;
    MethodDecl* m = nullptr;
    N* init = nullptr;
    ClassDecl* c = nullptr;
    uint32_t mods = 0;
};
struct ClassDecl {
    enum Kind : uint8_t { Class, Interface, Enum, Record, Annotation } kind = Class;
    string name;
    uint32_t mods = 0;
    vector<N*> tparams;
    N* ext = nullptr;
    vector<N*> impls;
    vector<Member> members;
    vector<N*> comps;       // of a record
    vector<string> consts;  // of an enum
    int pos = 0;
    Source* src = nullptr;
    const ClassFile* bin = nullptr;  // if it is from a class file
};

struct Tok {
    enum Kind : uint8_t { End, Ident, Num, Chr, Str, Op } k;
    char num = 0;
    int pos, end;
    string s;
    Ustr u;
};

inline void put_utf16(Ustr& o, uint32_t c) {
    if (c >= 0x10000) o += char16_t(0xd800 + ((c - 0x10000) >> 10)), o += char16_t(0xdc00 + ((c - 0x10000) & 0x3ff));
    else o += char16_t(c);
}

struct Lexer {
    const Source* src;
    const string& t;
    int p = 0;
    vector<Tok> out;
    explicit Lexer(const Source* s) : src(s), t(s->text) {}
    static bool id_start(unsigned char c) { return isalpha(c) || c == '_' || c == '$' || c >= 0x80; }
    uint32_t utf8() {
        unsigned char c = t[p++];
        if (c < 0x80) return c;
        int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
        uint32_t v = c & (0x3f >> n);
        while (n-- && p < int(t.size())) v = v << 6 | (t[p++] & 0x3f);
        return v;
    }
    void escape(Ustr& o) {
        char c = t[p++];
        switch (c) {
            case 'n': o += u'\n'; break;
            case 't': o += u'\t'; break;
            case 'r': o += u'\r'; break;
            case 'b': o += u'\b'; break;
            case 'f': o += u'\f'; break;
            case 's': o += u' '; break;
            case '\n': break;
            case 'u': {
                while (t[p] == 'u') ++p;
                uint32_t v = uint32_t(strtoul(t.substr(p, 4).c_str(), nullptr, 16));
                p += 4;
                if (v == '\\' && t[p] != '\\') return escape(o);  // (\u005c then begins an escape)
                if (v == '\\') ++p;
                o += char16_t(v);
                break;
            }
            default:
                if (c >= '0' && c <= '7') {
                    int v = c - '0', max = c <= '3' ? 2 : 1;
                    while (max-- && t[p] >= '0' && t[p] <= '7') v = v * 8 + t[p++] - '0';
                    o += char16_t(v);
                } else o += char16_t(c);
        }
    }
    void block_text(Ustr& o) {
        int q = p;
        while (q < int(t.size()) && t.compare(q, 3, "\"\"\"") != 0) q += t[q] == '\\' ? 2 : 1;
        int b = int(t.find('\n', p)) + 1;
        vector<string> lines;
        for (int i = b; i <= q;) {
            int e = i;
            while (e < q && t[e] != '\n') ++e;
            lines.push_back(t.substr(i, e - i)), i = e + 1;
        }
        size_t ind = 1000000;
        for (size_t i = 0; i < lines.size(); ++i) {
            size_t k = lines[i].find_first_not_of(" \t\r");
            if (k != string::npos) ind = std::min(ind, k);
            else if (i + 1 == lines.size()) ind = std::min(ind, lines[i].size());
        }
        string body;
        for (size_t i = 0; i < lines.size(); ++i) {
            string l = lines[i].size() > ind ? lines[i].substr(ind) : "";
            while (!l.empty() && (l.back() == ' ' || l.back() == '\t' || l.back() == '\r')) l.pop_back();
            body += l;
            if (i + 1 < lines.size()) body += '\n';
        }
        Source tmp;
        tmp.text = body;
        Lexer x(&tmp);
        while (x.p < int(body.size()))
            if (body[x.p] == '\\') ++x.p, x.escape(o);
            else put_utf16(o, x.utf8());
        p = q + 3;
    }
    void run() {
        const int n = int(t.size());
        for (;;) {
            while (p < n && isspace((unsigned char)t[p])) ++p;
            if (p >= n || t[p] == 0x1a) break;
            int b = p;
            unsigned char c = t[p];
            if (c == '/' && p + 1 < n && t[p + 1] == '/') {
                while (p < n && t[p] != '\n') ++p;
                continue;
            }
            if (c == '/' && p + 1 < n && t[p + 1] == '*') {
                size_t e = t.find("*/", p + 2);
                p = e == string::npos ? n : int(e) + 2;
                continue;
            }
            Tok k{Tok::Op, 0, b, 0, {}, {}};
            if (id_start(c)) {
                while (p < n && (id_start(t[p]) || isdigit((unsigned char)t[p]))) ++p;
                k.k = Tok::Ident, k.s = t.substr(b, p - b);
            } else if (isdigit(c) || (c == '.' && p + 1 < n && isdigit((unsigned char)t[p + 1]))) {
                number(k);
            } else if (c == '"') {
                k.k = Tok::Str;
                if (t.compare(p, 3, "\"\"\"") == 0) p += 3, block_text(k.u);
                else {
                    ++p;
                    while (p < n && t[p] != '"') {
                        if (t[p] == '\n') fail(src, b, "this string does not end on its line");
                        if (t[p] == '\\') ++p, escape(k.u);
                        else put_utf16(k.u, utf8());
                    }
                    ++p;
                }
            } else if (c == '\'') {
                k.k = Tok::Chr, ++p;
                if (t[p] == '\\') ++p, escape(k.u);
                else put_utf16(k.u, utf8());
                if (t[p] != '\'') fail(src, b, "this character literal does not end");
                ++p;
            } else {
                static const char* const ops[] = {"...", "<<=", "->", "::", "++", "--", "&&", "||", "==", "!=", "<=", "+=",
                                                  "-=", "*=", "/=", "&=", "|=", "^=", "%=", "<<"};
                k.s = string(1, char(c)), ++p;
                for (const char* o : ops)
                    if (t.compare(b, strlen(o), o) == 0) {
                        k.s = o, p = b + int(strlen(o));
                        break;
                    }
            }
            k.end = p;
            out.push_back(std::move(k));
        }
        out.push_back({Tok::End, 0, n, n, {}, {}});
    }
    void number(Tok& k) {
        int b = p;
        const int n = int(t.size());
        bool hex = t[p] == '0' && p + 1 < n && (t[p + 1] | 32) == 'x', bin = t[p] == '0' && p + 1 < n && (t[p + 1] | 32) == 'b';
        bool flt = false;
        if (hex || bin) p += 2;
        bool exponent = false;
        for (; p < n; ++p) {
            char c = t[p];
            if (exponent && !isdigit((unsigned char)c) && c != '_') break;
            if (c == '_' || isdigit((unsigned char)c)) continue;
            if (hex && isxdigit((unsigned char)c)) continue;
            if (c == '.' && p + 1 < n && !id_start(t[p + 1]) && t[p + 1] != '.') { flt = true; continue; }
            if (c == '.' && p + 1 < n && (strchr("dDfFeE", t[p + 1]) != nullptr)) { flt = true; continue; }
            if (!hex && !bin && (c | 32) == 'e') { flt = true; if (t[p + 1] == '+' || t[p + 1] == '-') ++p; continue; }
            if (hex && (c | 32) == 'p') { flt = exponent = true; if (t[p + 1] == '+' || t[p + 1] == '-') ++p; continue; }
            break;
        }
        string s;
        for (int i = b; i < p; ++i)
            if (t[i] != '_') s += t[i];
        k.k = Tok::Num, k.num = flt ? 'd' : 'i';
        if (p < n && (t[p] | 32) == 'l') k.num = 'l', ++p;
        else if (p < n && (t[p] | 32) == 'f') k.num = 'f', ++p;
        else if (p < n && (t[p] | 32) == 'd') k.num = 'd', ++p;
        k.s = s;
    }
};

struct Parser {
    Source* src;
    vector<Tok> t;
    int p = 0;
    static inline std::deque<N> nodes;
    static inline std::deque<ClassDecl> classes;
    static inline std::deque<MethodDecl> methods;
    static inline std::deque<FieldDecl> fields;

    explicit Parser(Source* s) : src(s) {
        Lexer l(s);
        l.run();
        t = std::move(l.out);
    }
    N* mk(K k, int pos) {
        nodes.emplace_back();
        nodes.back().k = k, nodes.back().pos = pos;
        return &nodes.back();
    }
    N* mk(K k) { return mk(k, t[p].pos); }
    bool is(const char* s, int o = 0) const {
        const Tok& k = t[std::min<size_t>(p + o, t.size() - 1)];
        return (k.k == Tok::Ident || k.k == Tok::Op) && k.s == s;
    }
    bool ident(int o = 0) const { return t[std::min<size_t>(p + o, t.size() - 1)].k == Tok::Ident && !keyword(t[p + o].s); }
    static bool keyword(const string& s) {
        static const std::unordered_set<string> w = {
            "abstract", "assert", "boolean", "break", "byte", "case", "catch", "char", "class", "const", "continue", "default",
            "do", "double", "else", "enum", "extends", "final", "finally", "float", "for", "goto", "if", "implements", "import",
            "instanceof", "int", "interface", "long", "native", "new", "package", "private", "protected", "public", "return",
            "short", "static", "strictfp", "super", "switch", "synchronized", "this", "throw", "throws", "transient", "try",
            "void", "volatile", "while", "true", "false", "null"};
        return w.contains(s);
    }
    static bool prim(const string& s) {
        static const std::unordered_set<string> w = {"boolean", "byte", "short", "char", "int", "long", "float", "double", "void"};
        return w.contains(s);
    }
    bool accept(const char* s) { return is(s) ? ++p, true : false; }
    void expect(const char* s) {
        if (!accept(s)) fail(src, t[p].pos, string("expected '") + s + "'" + (t[p].k == Tok::End ? " before the end of the file" : ", not '" + t[p].s + "'"));
    }
    string name() {
        if (!ident()) fail(src, t[p].pos, "expected a name" + (t[p].s.empty() ? "" : ", not '" + t[p].s + "'"));
        return t[p++].s;
    }
    bool touching(int o) const { return t[p + o].end == t[p + o + 1].pos; }

    // ---- looking ahead: the index after a type at i, or -1
    int skip_annotation(int i) const {
        while (t[i].s == "@" && t[i].k == Tok::Op && t[i + 1].s != "interface") {
            i += 2;
            while (t[i].s == "." && t[i].k == Tok::Op) i += 2;
            if (t[i].k == Tok::Op && t[i].s == "(") i = skip_group(i);
        }
        return i;
    }
    int skip_group(int i) const {
        int d = 0;
        for (; t[i].k != Tok::End; ++i) {
            if (t[i].k != Tok::Op) continue;
            if (t[i].s == "(" || t[i].s == "[" || t[i].s == "{") ++d;
            else if ((t[i].s == ")" || t[i].s == "]" || t[i].s == "}") && --d == 0) return i + 1;
        }
        return i;
    }
    int skip_args(int i) const {  // at '<'
        ++i;
        if (t[i].s == ">" && t[i].k == Tok::Op) return i + 1;
        for (;;) {
            i = skip_annotation(i);
            if (t[i].s == "?" && t[i].k == Tok::Op) {
                ++i;
                if (t[i].s == "extends" || t[i].s == "super") i = skip_type(i + 1);
            } else i = skip_type(i);
            if (i < 0) return -1;
            while (t[i].s == "&" && t[i].k == Tok::Op)
                if ((i = skip_type(i + 1)) < 0) return -1;
            if (t[i].k != Tok::Op) return -1;
            if (t[i].s == ">") return i + 1;
            if (t[i].s != ",") return -1;
            ++i;
        }
    }
    int skip_type(int i) const {
        i = skip_annotation(i);
        if (t[i].k != Tok::Ident) return -1;
        if (prim(t[i].s)) ++i;
        else {
            for (;;) {
                i = skip_annotation(i);
                if (t[i].k != Tok::Ident || keyword(t[i].s)) return -1;
                ++i;
                if (t[i].s == "<" && t[i].k == Tok::Op && (i = skip_args(i)) < 0) return -1;
                if (!(t[i].s == "." && t[i].k == Tok::Op && (t[i + 1].k == Tok::Ident || t[i + 1].s == "@") && !keyword(t[i + 1].s))) break;
                ++i;
            }
        }
        for (;;) {
            int j = skip_annotation(i);
            if (!(t[j].s == "[" && t[j].k == Tok::Op && t[j + 1].s == "]" && t[j + 1].k == Tok::Op)) return i;
            i = j + 2;
        }
    }

    // ---- types
    void type_args(N* into) {  // at '<'
        expect("<");
        if (accept(">")) { into->mods |= Diamond; return; }
        do {
            p = skip_annotation(p);
            if (is("?")) {
                N* w = mk(K::TWild);
                ++p;
                if (is("extends") || is("super")) w->s = t[p++].s, w->l = type();
                into->c.push_back(w);
            } else into->c.push_back(type());
        } while (accept(","));
        expect(">");
    }
    N* type(bool arrays = true) {
        p = skip_annotation(p);
        N* r;
        if (t[p].k == Tok::Ident && prim(t[p].s)) r = mk(K::TPrim), r->s = t[p++].s;
        else {
            r = nullptr;
            do {
                p = skip_annotation(p);
                N* q = mk(K::TName);
                q->s = name(), q->l = r;
                if (is("<")) type_args(q);
                r = q;
            } while (is(".") && (t[p + 1].k == Tok::Ident || t[p + 1].s == "@") && !keyword(t[p + 1].s) && ++p);
        }
        return arrays ? dims(r) : r;
    }
    N* dims(N* r) {
        for (;;) {
            int j = skip_annotation(p);
            if (!(t[j].s == "[" && t[j].k == Tok::Op && t[j + 1].s == "]" && t[j + 1].k == Tok::Op)) return r;
            p = j + 2;
            N* a = mk(K::TArr, r->pos);
            a->l = r, r = a;
        }
    }
    vector<N*> type_params() {
        vector<N*> v;
        if (!accept("<")) return v;
        do {
            p = skip_annotation(p);
            N* q = mk(K::TVar);
            q->s = name();
            if (accept("extends"))
                do q->c.push_back(type());
                while (accept("&"));
            v.push_back(q);
        } while (accept(","));
        expect(">");
        return v;
    }

    // ---- expressions
    N* expr() {
        N* l = ternary();
        static const char* const ops[] = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<="};
        string op;
        int n = 0;
        for (const char* o : ops)
            if (is(o)) op = o, n = 1;
        if (!n && is(">") && is(">", 1) && touching(0)) {
            if (is(">", 2) && is("=", 3) && touching(1) && touching(2)) op = ">>>=", n = 4;
            else if (is("=", 2) && touching(1)) op = ">>=", n = 3;
        }
        if (!n) return l;
        N* a = mk(K::Assign);
        p += n;
        a->s = op.substr(0, op.size() - 1), a->l = l, a->r = expr();
        return a;
    }
    bool in_label = false;
    bool at_lambda() {
        if (in_label) return false;
        if (ident() && is("->", 1)) return true;
        return is("(") && t[skip_group(p)].s == "->" && t[skip_group(p)].k == Tok::Op;
    }
    N* lambda() {
        N* f = mk(K::Lambda);
        if (ident()) {
            N* q = mk(K::Param);
            q->s = name(), f->c.push_back(q);
        } else {
            expect("(");
            while (!accept(")")) {
                modifiers();
                N* q = mk(K::Param);
                if (ident() && (is(",", 1) || is(")", 1))) q->s = name();
                else {
                    q->ty = type();
                    if (accept("...")) { N* a = mk(K::TArr); a->l = q->ty, q->ty = a; }
                    q->s = name();
                    q->ty = dims(q->ty);
                    if (q->ty->k == K::TName && q->ty->s == "var" && !q->ty->l) q->ty = nullptr;
                }
                f->c.push_back(q);
                accept(",");
            }
        }
        expect("->");
        if (is("{")) f->mods |= BlockBody, f->l = block();
        else f->l = expr();
        return f;
    }
    N* ternary() {
        if (at_lambda()) return lambda();
        N* l = binary(0);
        if (!is("?")) return l;
        N* c = mk(K::Cond);
        ++p;
        c->l = l, c->r = at_lambda() ? lambda() : expr();
        expect(":");
        c->x = at_lambda() ? lambda() : ternary();
        return c;
    }
    int binary_op(string& op, int& n) {
        n = 1;
        if (t[p].k == Tok::Ident) return t[p].s == "instanceof" ? op = "instanceof", 6 : -1;
        if (t[p].k != Tok::Op) return -1;
        op = t[p].s;
        if (op == ">") {
            if (is("=", 1) && touching(0)) return op = ">=", n = 2, 6;
            if (is(">", 1) && touching(0)) {
                if (is(">", 2) && touching(1)) {
                    if (is("=", 3) && touching(2)) return -1;
                    return op = ">>>", n = 3, 7;
                }
                if (is("=", 2) && touching(1)) return -1;
                return op = ">>", n = 2, 7;
            }
            return 6;
        }
        static const std::unordered_map<string, int> pr = {{"||", 0}, {"&&", 1}, {"|", 2}, {"^", 3}, {"&", 4}, {"==", 5}, {"!=", 5},
                                                           {"<", 6}, {"<=", 6}, {"<<", 7}, {"+", 8}, {"-", 8}, {"*", 9}, {"/", 9}, {"%", 9}};
        auto it = pr.find(op);
        return it == pr.end() ? -1 : it->second;
    }
    N* binary(int min) {
        N* l = unary();
        for (;;) {
            string op;
            int n, q = binary_op(op, n);
            if (q < min) return l;
            N* b = mk(op == "instanceof" ? K::InstOf : K::Bin);
            p += n;
            b->s = op, b->l = l;
            if (b->k == K::InstOf) {
                modifiers();
                int e = skip_type(p);
                if (e > 0 && ((t[e].k == Tok::Ident && !keyword(t[e].s)) || t[e].s == "(")) b->r = pattern();
                else b->ty = type();
            } else b->r = binary(q + 1);
            l = b;
        }
    }
    N* pattern() {
        modifiers();
        N* q = mk(K::PType);
        if (is("_") && !is("(", 1) && !ident(1)) { ++p; q->k = K::PAny; return q; }
        q->ty = type();
        if (accept("(")) {
            q->k = K::PRec;
            while (!accept(")")) q->c.push_back(pattern()), accept(",");
            if (ident() && !is("when")) q->s = name();
        } else q->s = name();
        if (q->ty->k == K::TName && q->ty->s == "var" && !q->ty->l && q->k == K::PType) q->ty = nullptr;
        return q;
    }
    bool at_cast() {
        if (!is("(")) return false;
        int e = skip_type(p + 1);
        if (e < 0) return false;
        bool prim_only = prim(t[p + 1].s) && e == p + 2;
        while (t[e].s == "&" && t[e].k == Tok::Op)
            if ((e = skip_type(e + 1)) < 0) return false;
        if (!(t[e].s == ")" && t[e].k == Tok::Op)) return false;
        if (prim_only) return true;
        const Tok& n = t[e + 1];
        if (n.k == Tok::Num || n.k == Tok::Chr || n.k == Tok::Str) return true;
        if (n.k == Tok::Op) return n.s == "(" || n.s == "!" || n.s == "~";
        if (n.k != Tok::Ident) return false;
        return !keyword(n.s) || n.s == "this" || n.s == "super" || n.s == "new" || n.s == "switch" || n.s == "true" || n.s == "false"
            || n.s == "null" || prim(n.s);
    }
    N* unary() {
        for (const char* o : {"+", "-", "++", "--", "!", "~"})
            if (is(o)) {
                N* u = mk(K::Un);
                u->s = o, ++p;
                if (u->s == "-" && t[p].k == Tok::Num && !(is(".", 1))) {
                    N* l = primary();
                    if (l->k == K::Lit) {
                        l->s = "-" + l->s, l->pos = u->pos;
                        return l;
                    }
                    u->l = l;
                    return u;
                }
                u->l = unary();
                return u;
            }
        if (at_cast()) {
            N* c = mk(K::Cast);
            ++p;
            c->ty = type();
            if (is("&")) {
                N* i = mk(K::TInter);
                i->c.push_back(c->ty);
                while (accept("&")) i->c.push_back(type());
                c->ty = i;
            }
            expect(")");
            c->l = at_lambda() ? lambda() : unary();
            return c;
        }
        N* e = primary();
        while (is("++") || is("--")) {
            N* q = mk(K::Post);
            q->s = t[p++].s, q->l = e, e = q;
        }
        return e;
    }
    vector<N*> args() {
        vector<N*> v;
        expect("(");
        while (!accept(")")) {
            v.push_back(expr());
            if (!is(")")) expect(",");
        }
        return v;
    }
    N* array_init() {
        N* a = mk(K::ArrInit);
        expect("{");
        while (!accept("}")) {
            a->c.push_back(is("{") ? array_init() : expr());
            if (!is("}")) expect(",");
        }
        return a;
    }
    N* creator(N* outer) {
        N* q = mk(K::New);
        expect("new");
        N* dummy = mk(K::TName);
        if (is("<")) type_args(dummy);
        N* ty = type(false);
        p = skip_annotation(p);
        if (is("[")) {
            q->k = K::NewArr, q->ty = ty;
            while (is("[") || is("@")) {
                p = skip_annotation(p);
                if (!accept("[")) break;
                if (accept("]")) ++q->n;
                else q->c.push_back(expr()), expect("]");
            }
            if (is("{")) q->r = array_init();
            return q;
        }
        q->ty = ty, q->l = outer;
        q->c = args();
        if (is("{")) {
            ClassDecl* c = new_class(ClassDecl::Class, "", 0);
            class_body(c);
            q->cls = c;
        }
        return q;
    }
    N* method_ref(N* l, N* ty) {
        N* m = mk(K::MRef);
        expect("::");
        m->l = l, m->ty = ty;
        N* targs = mk(K::TName);
        if (is("<")) type_args(targs);
        m->d = targs->c;
        m->s = accept("new") ? "new" : name();
        return m;
    }
    N* primary() {
        const Tok& k = t[p];
        N* e;
        if (k.k == Tok::Num || k.k == Tok::Chr || k.k == Tok::Str) {
            e = mk(K::Lit);
            e->lit = k.k == Tok::Num ? k.num : k.k == Tok::Chr ? 'c' : 's', e->s = k.s, e->u = k.u, ++p;
        } else if (is("(")) {
            ++p;
            e = expr();
            expect(")");
            if (e->k == K::Lit || e->k == K::Name) {  // ((a) is not a name that begins a qualified one)
                N* q = mk(e->k, e->pos);
                *q = *e, e = q;
            }
            e->mods |= Parens;
        } else if (is("new")) e = creator(nullptr);
        else if (is("switch")) e = switch_();
        else if (is("true") || is("false") || is("null")) {
            e = mk(K::Lit);
            e->lit = is("null") ? 'n' : 'z', e->s = k.s, ++p;
        } else if (k.k == Tok::Ident && prim(k.s)) {
            N* ty = type();
            if (is("::")) e = method_ref(nullptr, ty);
            else expect("."), expect("class"), e = mk(K::ClassLit), e->ty = ty;
        } else if (is("this") || is("super")) {
            e = mk(K::Name);
            e->s = k.s, ++p;
            if (is("(")) {
                N* c = mk(K::CtorCall, e->pos);
                c->s = e->s, c->c = args();
                return c;
            }
        } else if (is("<")) {  // <T>this(...)
            N* d = mk(K::TName);
            type_args(d);
            e = mk(K::CtorCall);
            e->s = t[p++].s, e->c = args();
            return e;
        } else if (ident()) {
            int i = skip_type(p);
            if (i > 0 && (t[i - 1].s == ">" || t[i - 1].s == "]") && t[i - 1].k == Tok::Op && (t[i].s == "::" || (t[i].s == "." && t[i + 1].s == "class"))) {
                N* ty = type();
                if (is("::")) e = method_ref(nullptr, ty);
                else p += 2, e = mk(K::ClassLit), e->ty = ty;
            } else if (is("(", 1)) {
                e = mk(K::Call);
                e->s = name(), e->c = args();
            } else e = mk(K::Name), e->s = name();
        } else fail(src, k.pos, k.k == Tok::End ? "the file ends inside an expression" : "expected an expression, not '" + k.s + "'");
        for (;;) {
            if (is(".")) {
                ++p;
                if (is("new")) { e = creator(e); continue; }
                if (is("class")) {
                    N* c = mk(K::ClassLit);
                    ++p, c->ty = as_type(e), e = c;
                    continue;
                }
                vector<N*> targs;
                if (is("<")) { N* d = mk(K::TName); type_args(d); targs = d->c; }
                N* f = mk(K::Field);
                if (is("super") && is("(", 1)) {
                    f->k = K::CtorCall, f->s = "super", f->l = e, ++p, f->c = args();
                    return f;
                }
                if (is("this") || is("super")) f->s = t[p++].s;
                else f->s = name();
                f->l = e;
                if (is("(")) f->k = K::Call, f->c = args(), f->d = targs;
                e = f;
            } else if (is("[")) {
                N* i = mk(K::Index);
                ++p;
                i->l = e, i->r = expr();
                expect("]");
                e = i;
            } else if (is("::")) e = method_ref(e, nullptr);
            else return e;
        }
    }
    N* as_type(N* e) {
        N* q = mk(K::TName, e->pos);
        q->s = e->s;
        if (e->k == K::Field) q->l = as_type(e->l);
        else if (e->k != K::Name) fail(src, e->pos, "expected a type before '.class'");
        return q;
    }
    N* switch_() {
        N* s = mk(K::Switch);
        expect("switch"), expect("("), s->l = expr(), expect(")"), expect("{");
        while (!accept("}")) {
            N* c = mk(K::Case);
            if (accept("default")) c->mods |= HasDefault;
            else {
                expect("case");
                do {
                    if (accept("default")) { c->mods |= HasDefault; continue; }
                    int e = is("(") ? -1 : skip_type(is("final") ? p + 1 : p);
                    if (e > 0 && ((t[e].k == Tok::Ident && !keyword(t[e].s)) || (t[e].s == "(" && t[e].k == Tok::Op))) c->c.push_back(pattern());
                    else in_label = true, c->c.push_back(ternary()), in_label = false;
                } while (accept(","));
                if (accept("when")) c->x = expr();
            }
            if (accept("->")) {
                c->mods |= Arrow;
                if (is("{")) c->d.push_back(block());
                else if (is("throw")) c->d.push_back(stmt());
                else {
                    N* y = mk(K::ExprS);
                    y->l = expr(), y->mods |= Arrow;
                    expect(";");
                    c->d.push_back(y);
                }
            } else {
                expect(":");
                while (!is("case") && !is("default") && !is("}")) c->d.push_back(stmt());
            }
            s->c.push_back(c);
        }
        return s;
    }

    // ---- statements
    N* block() {
        N* b = mk(K::Block);
        expect("{");
        while (!accept("}")) b->c.push_back(stmt());
        return b;
    }
    N* locals(uint32_t mods) {  // a declaration without its ';'
        N* d = mk(K::Local);
        N* ty = type();
        bool var = ty->k == K::TName && ty->s == "var" && !ty->l && ty->c.empty();
        d->mods = mods;
        do {
            N* v = mk(K::Param);
            v->s = name(), v->mods = mods;
            v->ty = var ? nullptr : dims(ty);
            if (accept("=")) v->r = is("{") ? array_init() : expr();
            d->c.push_back(v);
        } while (accept(","));
        return d;
    }
    bool at_local() {
        int e = skip_type(p);
        return e > 0 && t[e].k == Tok::Ident && !keyword(t[e].s) && !(t[p].s == "yield" && e == p + 1 && false)
            && (t[e + 1].k == Tok::Op && (t[e + 1].s == "=" || t[e + 1].s == ";" || t[e + 1].s == "," || t[e + 1].s == ":" || t[e + 1].s == "["));
    }
    N* stmt() {
        N* s = mk(K::Empty);
        if (accept(";")) return s;
        if (is("{")) return block();
        if (t[p].k == Tok::Ident && is(":", 1) && !keyword(t[p].s)) {
            s->k = K::Label, s->s = name(), ++p, s->l = stmt();
            return s;
        }
        if (accept("if")) {
            s->k = K::If, expect("("), s->l = expr(), expect(")"), s->r = stmt();
            if (accept("else")) s->x = stmt();
            return s;
        }
        if (accept("while")) { s->k = K::While, expect("("), s->l = expr(), expect(")"), s->r = stmt(); return s; }
        if (accept("do")) { s->k = K::Do, s->r = stmt(), expect("while"), expect("("), s->l = expr(), expect(")"), expect(";"); return s; }
        if (accept("for")) {
            expect("(");
            int q = p;
            uint32_t m = modifiers();
            if (at_local()) {
                int e = skip_type(p);
                if (t[e + 1].s == ":") {
                    s->k = K::ForEach, s->ty = type(), s->s = name(), ++p, s->l = expr(), expect(")"), s->r = stmt();
                    if (s->ty->k == K::TName && s->ty->s == "var" && !s->ty->l) s->ty = nullptr;
                    return s;
                }
                s->c.push_back(locals(m));
            } else {
                p = q;
                while (!is(";")) {
                    N* e = mk(K::ExprS);
                    e->l = expr(), s->c.push_back(e), accept(",");
                }
            }
            s->k = K::For, expect(";");
            if (!is(";")) s->l = expr();
            expect(";");
            while (!is(")")) s->d.push_back(expr()), accept(",");
            expect(")"), s->r = stmt();
            return s;
        }
        if (accept("return")) { s->k = K::Return; if (!is(";")) s->l = expr(); expect(";"); return s; }
        if (accept("break")) { s->k = K::Break; if (ident()) s->s = name(); expect(";"); return s; }
        if (accept("continue")) { s->k = K::Continue; if (ident()) s->s = name(); expect(";"); return s; }
        if (accept("throw")) { s->k = K::Throw, s->l = expr(), expect(";"); return s; }
        if (is("yield") && !is("=", 1) && !is(".", 1) && !is("[", 1) && !is("++", 1) && !is("--", 1) && !is("+=", 1)) {
            ++p, s->k = K::Yield, s->l = expr(), expect(";");
            return s;
        }
        if (accept("assert")) { s->k = K::Assert, s->l = expr(); if (accept(":")) s->r = expr(); expect(";"); return s; }
        if (is("synchronized") && is("(", 1)) { ++p, ++p, s->k = K::Sync, s->l = expr(), expect(")"), s->r = block(); return s; }
        if (accept("try")) {
            s->k = K::Try;
            if (accept("(")) {
                while (!accept(")")) {
                    uint32_t m = modifiers();
                    if (at_local()) s->c.push_back(locals(m));
                    else { N* e = mk(K::ExprS); e->l = expr(), s->c.push_back(e); }
                    accept(";");
                }
            }
            s->l = block();
            while (is("catch")) {
                N* c = mk(K::Catch);
                ++p, expect("("), modifiers();
                do c->c.push_back(type());
                while (accept("|"));
                c->s = name(), expect(")"), c->l = block();
                s->d.push_back(c);
            }
            if (accept("finally")) s->x = block();
            return s;
        }
        if (is("switch")) {
            N* e = expr();
            if (e->k == K::Switch) { e->mods |= BlockBody; return e; }  // (a statement)
            s->k = K::ExprS, s->l = e, expect(";");
            return s;
        }
        int q = p;
        uint32_t m = modifiers();
        if (class_ahead()) {
            s->k = K::LocalClass, s->cls = class_decl(m);
            return s;
        }
        if (at_local()) {
            N* d = locals(m);
            expect(";");
            return d;
        }
        p = q;
        s->k = K::ExprS, s->l = expr();
        if (s->l->k != K::CtorCall || !is("}")) expect(";");
        return s;
    }

    // ---- declarations
    uint32_t modifiers() {
        uint32_t m = 0;
        static const std::unordered_map<string, uint32_t> w = {
            {"static", Static}, {"final", Final}, {"abstract", Abstract}, {"native", Native}, {"default", Default}, {"private", Private},
            {"public", Public}, {"protected", Protected}, {"volatile", Volatile}, {"transient", 0}, {"strictfp", 0}, {"synchronized", Sync_}};
        for (;;) {
            int j = skip_annotation(p);
            if (j != p) { p = j; continue; }
            if (t[p].k != Tok::Ident) return m;
            if ((is("sealed") || is("non")) && (is("-", 1) || t[p + 1].k == Tok::Ident)) {
                if (is("non") && is("-", 1) && is("sealed", 2)) { p += 3; continue; }
                if (is("sealed") && (keyword(t[p + 1].s) || t[p + 1].s == "interface")) { ++p; continue; }
            }
            auto it = w.find(t[p].s);
            if (it == w.end() || (is("default") && (is(":", 1) || is("->", 1))) || (is("synchronized") && is("(", 1))) return m;
            m |= it->second, ++p;
        }
    }
    bool class_ahead() {
        return is("class") || is("interface") || is("enum") || (is("@") && is("interface", 1))
            || (is("record") && t[p + 1].k == Tok::Ident && (is("(", 2) || is("<", 2)));
    }
    ClassDecl* new_class(ClassDecl::Kind k, const string& name, uint32_t mods) {
        classes.emplace_back();
        ClassDecl* c = &classes.back();
        c->kind = k, c->name = name, c->mods = mods, c->pos = t[p].pos, c->src = src;
        return c;
    }
    ClassDecl* class_decl(uint32_t mods) {
        ClassDecl::Kind k = ClassDecl::Class;
        int pos = t[p].pos;
        if (accept("@")) ++p, k = ClassDecl::Annotation;
        else if (accept("interface")) k = ClassDecl::Interface;
        else if (accept("enum")) k = ClassDecl::Enum;
        else if (accept("record")) k = ClassDecl::Record;
        else expect("class");
        ClassDecl* c = new_class(k, name(), mods);
        c->pos = pos;
        c->tparams = type_params();
        if (k == ClassDecl::Record) {
            c->mods |= Final | Static;
            expect("(");
            while (!accept(")")) c->comps.push_back(param()), accept(",");
        }
        if (accept("extends")) {
            if (k == ClassDecl::Interface)
                do c->impls.push_back(type());
                while (accept(","));
            else c->ext = type();
        }
        if (accept("implements"))
            do c->impls.push_back(type());
            while (accept(","));
        if (is("permits")) {
            ++p;
            do type();
            while (accept(","));
        }
        class_body(c);
        return c;
    }
    N* param() {
        N* q = mk(K::Param);
        q->mods = modifiers();
        q->ty = type();
        p = skip_annotation(p);
        if (accept("...")) { N* a = mk(K::TArr); a->l = q->ty, q->ty = a, q->mods |= Varargs; }
        if (accept("this")) { q->s = "this"; return q; }
        q->s = name();
        if (is(".") ) { ++p, expect("this"), q->s = "this"; return q; }
        q->ty = dims(q->ty);
        return q;
    }
    void method_rest(ClassDecl* c, MethodDecl* m, bool ctor) {
        expect("(");
        while (!accept(")")) {
            N* q = param();
            if (q->s != "this") m->params.push_back(q);
            if (q->mods & Varargs) m->mods |= Varargs;
            accept(",");
        }
        if (m->ret) m->ret = dims(m->ret);
        if (accept("throws"))
            do type();
            while (accept(","));
        if (accept("default")) {  // of an annotation
            if (is("{")) p = skip_group(p);
            else ternary();
        }
        if (is("{")) m->body = block();
        else expect(";");
        c->members.push_back({ctor ? Member::Ctor : Member::Method, nullptr, m, nullptr, nullptr, m->mods});
    }
    void member(ClassDecl* c) {
        if (accept(";")) return;
        uint32_t mods = modifiers();
        const bool iface = c->kind == ClassDecl::Interface || c->kind == ClassDecl::Annotation;
        if (is("{")) {
            Member m{Member::Init, nullptr, nullptr, block(), nullptr, mods};
            c->members.push_back(m);
            return;
        }
        if (class_ahead()) {
            ClassDecl* n = class_decl(mods);
            if (iface || n->kind != ClassDecl::Class) n->mods |= Static;
            c->members.push_back({Member::Class, nullptr, nullptr, nullptr, n, n->mods});
            return;
        }
        methods.emplace_back();
        MethodDecl* m = &methods.back();
        m->mods = mods, m->pos = t[p].pos;
        m->tparams = type_params();
        p = skip_annotation(p);
        if (ident() && t[p].s == c->name && (is("(", 1) || (is("{", 1) && c->kind == ClassDecl::Record))) {
            m->name = "<init>", m->pos = t[p].pos, ++p;
            if (is("{")) {
                m->params = c->comps, m->mods |= Compact;
                m->body = block();
                c->members.push_back({Member::Ctor, nullptr, m, nullptr, nullptr, m->mods});
                return;
            }
            return method_rest(c, m, true);
        }
        N* ty = type();
        int pos = t[p].pos;
        string nm = name();
        if (is("(")) {
            m->name = nm, m->ret = ty, m->pos = pos;
            if (iface && !(m->mods & (Static | Default | Private))) m->mods |= Abstract;
            return method_rest(c, m, false);
        }
        if (iface) mods |= Static | Final;
        for (;;) {
            fields.push_back({nm, dims(ty), nullptr, mods, pos});
            FieldDecl* f = &fields.back();
            if (accept("=")) f->init = is("{") ? array_init() : expr();
            c->members.push_back({Member::Field, f, nullptr, nullptr, nullptr, mods});
            if (!accept(",")) break;
            pos = t[p].pos, nm = name();
        }
        expect(";");
    }
    void class_body(ClassDecl* c) {
        expect("{");
        if (c->kind == ClassDecl::Enum) {
            int k = 0;
            N* self = mk(K::TName);
            self->s = c->name;
            while (!is(";") && !is("}")) {
                p = skip_annotation(p);
                N* q = mk(K::New);
                string nm = name();
                q->ty = self, q->s = nm, q->n = k++, q->mods |= EnumConst;
                if (is("(")) q->c = args();
                if (is("{")) q->cls = new_class(ClassDecl::Class, "", 0), class_body(q->cls);
                fields.push_back({nm, self, q, Static | Final | Public | EnumConst, q->pos});
                c->members.push_back({Member::Field, &fields.back(), nullptr, nullptr, nullptr, Static | Final | Public | EnumConst});
                c->consts.push_back(nm);
                accept(",");
            }
            accept(";");
        }
        while (!accept("}")) {
            if (t[p].k == Tok::End) fail(src, c->pos, "this class does not end");
            member(c);
        }
    }
    // Members written as Java source, for enums and records.
    static void add_members(ClassDecl* c, const string& text) {
        Source* s = new Source(*c->src);
        s->text = text + "}";
        Parser q(s);
        size_t n = c->members.size();
        while (!q.accept("}")) q.member(c);
        for (size_t k = n; k < c->members.size(); ++k) c->members[k].mods |= Synthetic;
    }

    string dotted(bool& star) {
        string s = name();
        star = false;
        while (accept(".")) {
            if (accept("*")) { star = true; break; }
            s += "." + name();
        }
        return s;
    }
    vector<ClassDecl*> file() {
        vector<ClassDecl*> v;
        int q = skip_annotation(p);
        if (t[q].s == "package") {
            p = q + 1;
            bool star;
            src->pkg = dotted(star), expect(";");
        }
        ClassDecl* implicit = nullptr;
        while (t[p].k != Tok::End) {
            if (accept(";")) continue;
            if (accept("import")) {
                bool st = accept("static"), star;
                if (is("module")) { ++p; bool star; src->imports.push_back({"module " + dotted(star), true}); accept(";"); continue; }
                string s = dotted(star);
                expect(";");
                (st ? src->static_imports : src->imports).push_back({s, star});
                continue;
            }
            int b = p;
            uint32_t m = modifiers();
            if (class_ahead()) v.push_back(class_decl(m));
            else {  // a file with methods of its own: Java 25's compact source file
                if (t[p].k != Tok::Ident && !is("<")) fail(src, t[p].pos, "expected a class, not '" + t[p].s + "'");
                p = b;
                if (!implicit) {
                    string n = src->path.substr(src->path.rfind('/') + 1);
                    implicit = new_class(ClassDecl::Class, n.substr(0, n.find('.')), Final);
                    src->imports.push_back({"java.util", true}), src->imports.push_back({"java.util.function", true});
                    src->imports.push_back({"java.util.stream", true});
                }
                member(implicit);
            }
        }
        if (implicit) {
            for (ClassDecl* c : v) c->mods |= Static, implicit->members.push_back({Member::Class, nullptr, nullptr, nullptr, c, c->mods});
            v = {implicit};
        }
        return v;
    }
};

}
