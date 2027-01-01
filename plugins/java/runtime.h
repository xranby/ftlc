// MIT License, see LICENSE
// What every Java program gets in C++: the heap with its garbage collector, arrays, arithmetic, and the native methods
// of the library in library.java.
#pragma once

namespace JavaAot {

// (No macros in these: no preprocessor runs over what a plugin writes. So the numbers of Linux are here, which x86-64 and
// arm64 share.)
inline const char* const runtime_before = R"RT(
struct O { int id, h; };
struct A : O { int n, pad; };
struct KI { const char* name; int arr, elem; unsigned size; const uint16_t* refs; bool (*store)(O*); int flags, super; O* (*values)(int); };
extern const KI kinfo[];
// An exception on its way: the collector must know it, and C++ keeps it where that does not look.
struct Ex {
    O* o; Ex *p, *n;
    static inline Ex* first;
    void link() { p = nullptr, n = first; if (n) n->p = this; first = this; }
    explicit Ex(O* x) : o(x) { link(); }
    Ex(const Ex& e) : o(e.o) { link(); }
    Ex& operator=(const Ex&) = delete;
    ~Ex() { if (n) n->p = p; if (p) p->n = n; else first = n; }
};
[[noreturn]] static void throw_new(int k, const char* m);
enum { NPE, AIOOBE, AE, CCE, NASE, OOM, AME, ASE, ME, NFE, IOOBE, CNSE };
[[noreturn, gnu::cold, gnu::noinline]] static void npe() { throw_new(NPE, nullptr); }
[[noreturn, gnu::cold, gnu::noinline]] static void throw_match() { throw_new(ME, nullptr); }
[[noreturn, gnu::cold, gnu::noinline]] static void bounds(int i, int n) { char b[80]; snprintf(b, sizeof b, "Index %d out of bounds for length %d", i, n); throw_new(AIOOBE, b); }
static inline O* nn(O* o) { if (!o) [[unlikely]] npe(); return o; }
[[noreturn]] static void jthrow(O* o) { throw Ex(nn(o)); }

// ---- the heap: blocks of 64 KB with objects of one size, or large objects of whole blocks
struct Free { int id, h; Free* next; };
static constexpr size_t block_size = 65536, small_max = 16384;
static char *heap_lo, *heap_hi;             // the address space there is
static size_t blocks_used, blocks_max, max_heap;
static uint32_t* block_kind;                // 0 free, a cell's size, large_first | blocks, or large_more | back
static constexpr uint32_t large_first = 0x80000000u, large_more = 0x40000000u;
static uint8_t* mark_bits;                  // one for 16 bytes
static uint8_t* block_new;                  // taken since the last collection: it has no marks, all in it is alive
static constexpr int class_count = 73;
static Free* free_cells[class_count];
static size_t sweep_at[class_count];
static size_t since_gc, next_gc, live_bytes, gc_count;
static char* stack_base;
static inline int class_of(size_t n) {  // n is a multiple of 16
    if (n <= 1024) [[likely]] return int(n >> 4);
    return n <= 1360 ? 65 : n <= 2048 ? 66 : n <= 2720 ? 67 : n <= 4096 ? 68 : n <= 6544 ? 69 : n <= 8192 ? 70 : n <= 13104 ? 71 : 72;
}
static size_t class_size(int c) { static const int s[] = {1360, 2048, 2720, 4096, 6544, 8192, 13104, 16384}; return c <= 64 ? size_t(c) * 16 : size_t(s[c - 65]); }
static inline bool marked(size_t cell) { return mark_bits[cell >> 3] & (1 << (cell & 7)); }
static O** mark_stack; static size_t mark_n, mark_cap;
static inline void mark(O* o) {
    const size_t at = size_t((char*)o - heap_lo);
    if (at >= blocks_used * block_size) return;
    const size_t cell = at >> 4;
    if (marked(cell)) return;
    mark_bits[cell >> 3] |= uint8_t(1 << (cell & 7));
    if (mark_n == mark_cap) mark_cap = mark_cap ? mark_cap * 2 : 65536, mark_stack = (O**)realloc(mark_stack, mark_cap * 8);
    mark_stack[mark_n++] = o;
}
static void mark_maybe(uintptr_t v) {  // a word that may be a pointer to an object or into one
    size_t at = v - uintptr_t(heap_lo);
    if (at >= blocks_used * block_size) return;
    size_t b = at / block_size;
    uint32_t k = block_kind[b];
    if (!k) return;
    if (k & large_more) b -= k & ~large_more, k = block_kind[b];
    char* base = heap_lo + b * block_size;
    O* o = k & large_first ? (O*)base : (O*)(base + (at % block_size) / k * k);
    if (!(k & large_first) && (at % block_size) / k >= block_size / k) return;
    if (o->id) mark(o);
}
static size_t bytes_of(O* o) { const KI& k = kinfo[o->id]; return k.flags == 2 ? 16 + size_t(((A*)o)->n) * k.size : k.size; }
static void sweep_block(size_t b, int c) {
    const size_t n = class_size(c);
    char* base = heap_lo + b * block_size;
    for (size_t i = 0; i + n <= block_size; i += n) {
        Free* f = (Free*)(base + i);
        if (f->id && marked((b * block_size + i) >> 4)) continue;
        if (f->id) since_gc += n;
        f->id = 0, f->next = free_cells[c], free_cells[c] = f;
    }
}
static bool sweep_some(int c) {
    const uint32_t n = uint32_t(class_size(c));
    while (sweep_at[c] < blocks_used) {
        size_t b = sweep_at[c]++;
        if (block_kind[b] != n || block_new[b]) continue;
        sweep_block(b, c);
        if (free_cells[c]) return true;
    }
    return false;
}
extern O** const roots[];
[[gnu::noinline]] static void collect_now() {
    // All registers: ftlc knows which of them a function really uses, and keeps values in the others across a call of it.
    uintptr_t regs[32] = {};
    alignas(16) uintptr_t saved[sizeof(jmp_buf) / 8 + 1] = {};
#AR64#
    setjmp(*(jmp_buf*)saved);  // (and the ones a call may change are on the stack: see collector)
#X64#
    __asm__ volatile("movq %%rax,%0" : "=m"(regs[0]));
    __asm__ volatile("movq %%rcx,%0" : "=m"(regs[1]));
    __asm__ volatile("movq %%rdx,%0" : "=m"(regs[2]));
    __asm__ volatile("movq %%rbx,%0" : "=m"(regs[3]));
    __asm__ volatile("movq %%rbp,%0" : "=m"(regs[4]));
    __asm__ volatile("movq %%rsi,%0" : "=m"(regs[5]));
    __asm__ volatile("movq %%rdi,%0" : "=m"(regs[6]));
    __asm__ volatile("movq %%r8,%0" : "=m"(regs[7]));
    __asm__ volatile("movq %%r9,%0" : "=m"(regs[8]));
    __asm__ volatile("movq %%r10,%0" : "=m"(regs[9]));
    __asm__ volatile("movq %%r11,%0" : "=m"(regs[10]));
    __asm__ volatile("movq %%r12,%0" : "=m"(regs[11]));
    __asm__ volatile("movq %%r13,%0" : "=m"(regs[12]));
    __asm__ volatile("movq %%r14,%0" : "=m"(regs[13]));
    __asm__ volatile("movq %%r15,%0" : "=m"(regs[14]));
#END#
    ++gc_count;
    memset(mark_bits, 0, blocks_used * (block_size / 128)), memset(block_new, 0, blocks_used);
    for (uintptr_t r : regs) mark_maybe(r);
    for (uintptr_t r : saved) mark_maybe(r);
    for (char* p = (char*)(uintptr_t(&regs) & ~uintptr_t(7)); p < stack_base; p += 8) mark_maybe(*(uintptr_t*)p);
    for (O** const* r = roots; *r; ++r) mark(**r);
    for (Ex* e = Ex::first; e; e = e->n) mark(e->o);
    live_bytes = 0;
    while (mark_n) {
        O* o = mark_stack[--mark_n];
        const KI& k = kinfo[o->id];
        live_bytes += bytes_of(o);
        if (k.flags == 2) { if (k.elem >= 10) { O** d = (O**)((char*)o + 16); for (int i = 0, n = ((A*)o)->n; i < n; ++i) if (d[i]) mark(d[i]); } }
        else if (k.refs) for (const uint16_t* r = k.refs; *r; ++r) if (O* q = *(O**)((char*)o + *r)) mark(q);
    }
    for (size_t b = 0; b < blocks_used; ++b) {
        uint32_t k = block_kind[b];
        if (!(k & large_first)) continue;
        size_t n = k & ~large_first;
        if (marked(b * block_size >> 4)) { b += n - 1; continue; }
        memset(block_kind + b, 0, n * 4);
        madvise(heap_lo + b * block_size, n * block_size, 4);
        b += n - 1;
    }
    for (int c = 0; c < class_count; ++c) free_cells[c] = nullptr, sweep_at[c] = 0;
    since_gc = 0;
    next_gc = live_bytes > (size_t(32) << 20) ? live_bytes : size_t(32) << 20;
}
// Called through a pointer, which ftlc cannot see through: all that a call may change is saved then.
static void (*volatile collector)() = collect_now;
static void collect() { collector(); }
static size_t free_from;
static char* take_blocks(size_t n) {
    if (n == 1 || blocks_used > 1024)
        for (size_t b = free_from, run = 0; b < blocks_used; ++b) {
            run = block_kind[b] ? 0 : run + 1;
            if (run == n) { if (n == 1) free_from = b + 1; return heap_lo + (b + 1 - n) * block_size; }
        }
    if (n == 1) free_from = blocks_used;
    if (blocks_used + n > blocks_max) return nullptr;
    char* p = heap_lo + blocks_used * block_size;
    blocks_used += n;
    return p;
}
[[gnu::noinline]] static O* alloc_slow(size_t n) {
    if (since_gc > next_gc) collect(), free_from = 0;
    if (live_bytes + since_gc + n > max_heap) {
        collect(), free_from = 0;
        if (live_bytes + n > max_heap) throw_new(OOM, "Java heap space");
    }
    if (n > small_max) {
        const size_t k = (n + block_size - 1) / block_size;
        char* p = take_blocks(k);
        if (!p) collect(), free_from = 0, p = take_blocks(k);
        if (!p) throw_new(OOM, "Java heap space");
        const size_t b = size_t(p - heap_lo) / block_size;
        block_kind[b] = large_first | uint32_t(k);
        for (size_t i = 1; i < k; ++i) block_kind[b + i] = large_more | uint32_t(i);
        since_gc += k * block_size;
        return (O*)p;
    }
    const int c = class_of(n);
    if (!free_cells[c] && !sweep_some(c)) {
        char* p = take_blocks(1);
        if (!p) { collect(), free_from = 0; if (!sweep_some(c) && !(p = take_blocks(1))) throw_new(OOM, "Java heap space"); }
        if (p) {
            const size_t s = class_size(c);
            block_kind[size_t(p - heap_lo) / block_size] = uint32_t(s), block_new[size_t(p - heap_lo) / block_size] = 1;
            Free* f = nullptr;
            for (size_t i = block_size / s; i-- > 0;) { Free* q = (Free*)(p + i * s); q->id = 0, q->next = f, f = q; }
            free_cells[c] = f;
            since_gc += block_size;
        }
    }
    Free* f = free_cells[c];
    free_cells[c] = f->next;
    memset(f, 0, n);
    return (O*)f;
}
static inline O* alloc(size_t n) {
    n = (n + 15) & ~size_t(15);
    if (n <= 1024) [[likely]] if (Free* f = free_cells[n >> 4]) [[likely]] { free_cells[n >> 4] = f->next; memset(f, 0, n); return (O*)f; }
    return alloc_slow(n);
}
static inline O* mk_obj(size_t n, int id) { O* o = alloc(n); o->id = id; return o; }

// ---- arrays
template <class T> static inline T* ad(O* a) { return (T*)((char*)a + 16); }
static inline int len(O* a) { return ((A*)nn(a))->n; }
template <class T> static inline T& at(O* a, int i) {
    if (!a) [[unlikely]] npe();
    if (unsigned(i) >= unsigned(((A*)a)->n)) [[unlikely]] bounds(i, ((A*)a)->n);
    return ad<T>(a)[i];
}
[[noreturn, gnu::cold, gnu::noinline]] static void bad_store(O* v) { throw_new(ASE, kinfo[v->id].name); }
static inline O* aset(O* a, int i, O* v) {
    O*& p = at<O*>(a, i);
    if (v) if (auto* s = kinfo[a->id].store; s && !s(v)) [[unlikely]] bad_store(v);
    return p = v;
}
static O* new_array(int id, int n, size_t width) {
    if (n < 0) [[unlikely]] { char b[16]; snprintf(b, sizeof b, "%d", n); throw_new(NASE, b); }
    O* o = alloc(16 + size_t(n) * width);
    o->id = id, ((A*)o)->n = n;
    return o;
}
template <class T> static inline O* newarr(int id, int n) { return new_array(id, n, sizeof(T)); }
template <class T> static inline O* arrlit(int id, const T* k, int n) { O* o = newarr<T>(id, n); memcpy(ad<T>(o), k, size_t(n) * sizeof(T)); return o; }
static O* newmulti(const int* id, const int* n, int k) {
    for (int i = 0; i < k; ++i) if (n[i] < 0) { char b[16]; snprintf(b, sizeof b, "%d", n[i]); throw_new(NASE, b); }
    O* o = new_array(id[0], n[0], kinfo[id[0]].size);
    if (k > 1) for (int i = 0; i < n[0]; ++i) ad<O*>(o)[i] = newmulti(id + 1, n + 1, k - 1);
    return o;
}
static O* arrclone(O* a) { nn(a); const size_t n = bytes_of(a); O* o = alloc(n); memcpy(o, a, n); o->h = 0; return o; }

// ---- arithmetic
[[noreturn, gnu::cold, gnu::noinline]] static void by_zero() { throw_new(AE, "/ by zero"); }
template <class T> static inline T jdiv(T a, T b) { if (b == 0) [[unlikely]] by_zero(); return b == -1 ? T(0 - uint64_t(a)) : T(a / b); }
template <class T> static inline T jrem(T a, T b) { if (b == 0) [[unlikely]] by_zero(); return b == -1 ? T(0) : T(a % b); }
static inline int32_t d2i(double d) { return d != d ? 0 : d <= -2147483648.0 ? (-2147483647 - 1) : d >= 2147483647.0 ? 2147483647 : int32_t(d); }
static inline int64_t d2l(double d) { return d != d ? 0 : d <= -9223372036854775808.0 ? (-9223372036854775807LL - 1) : d >= 9223372036854775808.0 ? 9223372036854775807LL : int64_t(d); }
)RT";

inline const char* const runtime_after = R"RT(
using Str = C_java_lang_String;
static inline char16_t* chars(O* s) { return ad<char16_t>(((Str*)s)->f_value); }
static inline int slen(O* s) { return ((A*)((Str*)s)->f_value)->n; }
static O* str_of(O* chars_) { O* s = mk_obj(sizeof(Str), ID_java_lang_String); ((Str*)s)->f_value = chars_; return s; }
static O* ascii(const char* b, int n) { O* a = newarr<char16_t>(ID_A_PC, n); for (int i = 0; i < n; ++i) ad<char16_t>(a)[i] = (unsigned char)b[i]; return str_of(a); }
static O* from_utf8(const char* s, size_t n) {
    std::u16string u;
    for (size_t i = 0; i < n;) {
        unsigned char c = (unsigned char)s[i++];
        int k = c < 0x80 ? 0 : c >= 0xf0 && c < 0xf8 ? 3 : c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xc2 && c < 0xe0 ? 1 : -1;
        if (k < 0) { u += u'\xfffd'; continue; }
        uint32_t v = k ? c & (0x3f >> k) : c;
        for (; k > 0 && i < n && (s[i] & 0xc0) == 0x80; --k) v = v << 6 | (s[i++] & 0x3f);
        if (k) { u += u'\xfffd'; continue; }
        if (v >= 0x10000) u += char16_t(0xd800 + ((v - 0x10000) >> 10)), u += char16_t(0xdc00 + ((v - 0x10000) & 0x3ff));
        else u += char16_t(v);
    }
    O* a = newarr<char16_t>(ID_A_PC, int(u.size()));
    memcpy(ad<char16_t>(a), u.data(), u.size() * 2);
    return str_of(a);
}
static std::string to_utf8(const char16_t* s, int n) {
    std::string o;
    for (int i = 0; i < n; ++i) {
        uint32_t c = s[i];
        if (c >= 0xd800 && c < 0xdc00 && i + 1 < n && s[i + 1] >= 0xdc00 && s[i + 1] < 0xe000) c = 0x10000 + ((c - 0xd800) << 10) + (s[++i] - 0xdc00);
        else if (c >= 0xd800 && c < 0xe000) c = '?';
        if (c < 0x80) o += char(c);
        else if (c < 0x800) o += char(0xc0 | c >> 6), o += char(0x80 | (c & 0x3f));
        else if (c < 0x10000) o += char(0xe0 | c >> 12), o += char(0x80 | (c >> 6 & 0x3f)), o += char(0x80 | (c & 0x3f));
        else o += char(0xf0 | c >> 18), o += char(0x80 | (c >> 12 & 0x3f)), o += char(0x80 | (c >> 6 & 0x3f)), o += char(0x80 | (c & 0x3f));
    }
    return o;
}
static std::string utf8(O* s) { return to_utf8(chars(s), slen(s)); }
static O* jstr(const char* s) { return from_utf8(s, strlen(s)); }
static std::string dots(const char* n) {  // [Ljava.lang.String; as String[]
    std::string s = n;
    int d = 0;
    while (s[0] == '[') s.erase(0, 1), ++d;
    if (d) {
        if (s[0] == 'L') s = s.substr(1, s.size() - 2);
        else s = s == "Z" ? "boolean" : s == "B" ? "byte" : s == "S" ? "short" : s == "C" ? "char" : s == "I" ? "int" : s == "J" ? "long" : s == "F" ? "float" : "double";
    }
    while (d--) s += "[]";
    return s;
}
static void bad_cast(O* o, int id) { throw_new(CCE, ("class " + std::string(kinfo[o->id].name) + " cannot be cast to class " + kinfo[id].name).c_str()); }
static O* V_M_java_lang_Object_toString(O*);
static O* null_str() { static const struct { int id, h, n, pad; char16_t d[5]; } v = {ID_A_PC, 0, 4, 0, {'n', 'u', 'l', 'l', 0}}; static Str s = {{{ID_java_lang_String, 0}}, (O*)&v, 0}; return (O*)&s; }
static inline O* strn(O* s) { return s ? s : null_str(); }
static O* strof(O* o) { return o ? strn(V_M_java_lang_Object_toString(o)) : null_str(); }
static O* S_Z(bool b) { return b ? ascii("true", 4) : ascii("false", 5); }
static O* S_C(char16_t c) { O* a = newarr<char16_t>(ID_A_PC, 1); ad<char16_t>(a)[0] = c; return str_of(a); }
static O* S_J(int64_t v) { char b[24]; auto r = std::to_chars(b, b + 24, v); return ascii(b, int(r.ptr - b)); }
static O* S_I(int32_t v) { return S_J(v); }
template <class T> static std::string shortest(T d, int& x) {  // the digits, and the exponent of the first
    char b[40];
    auto r = std::to_chars(b, b + 40, d, std::chars_format::scientific);
    std::string s(b, size_t(r.ptr - b)), g;
    size_t e = s.find('e');
    x = atoi(s.c_str() + e + 1);
    for (char c : s.substr(0, e)) if (c != '.' && c != '-') g += c;
    if (g.size() == 1 && (x < -300 || x > 300 || sizeof(T) == 4)) {  // (one digit: Java looks for the nearest with two)
        snprintf(b, sizeof b, "%.1e", double(d < 0 ? -d : d));
        if (b[2] != '0') g = {b[0], b[2]}, x = atoi(strchr(b, 'e') + 1);
    }
    return g;
}
template <class T> static std::string float_str(T d) {
    if (d != d) return "NaN";
    if (d == 0) return __builtin_signbit(d) ? "-0.0" : "0.0";
    std::string sign = d < 0 ? "-" : "";
    if (d - d != 0) return sign + "Infinity";
    int x;
    std::string g = shortest(d, x);
    if (x >= -3 && x < 7) {
        if (x < 0) return sign + "0." + std::string(size_t(-x - 1), '0') + g;
        while (int(g.size()) < x + 2) g += '0';
        return sign + g.substr(0, size_t(x) + 1) + "." + g.substr(size_t(x) + 1);
    }
    return sign + g[0] + "." + (g.size() > 1 ? g.substr(1) : "0") + "E" + std::to_string(x);
}
static O* S_D(double d) { std::string s = float_str(d); return ascii(s.data(), int(s.size())); }
static O* S_F(float d) { std::string s = float_str(d); return ascii(s.data(), int(s.size())); }
static O* catn(O** p, int k) {
    int64_t n = 0;
    for (int i = 0; i < k; ++i) n += slen(p[i]);
    if (n > 2147483647) throw_new(OOM, "Overflow: String length out of range");
    O* a = newarr<char16_t>(ID_A_PC, int(n));
    char16_t* d = ad<char16_t>(a);
    for (int i = 0; i < k; ++i) { const int m = slen(p[i]); memcpy(d, chars(p[i]), size_t(m) * 2); d += m; }
    return str_of(a);
}
static bool streq(O* a, O* b) { return a == b || (a && slen(a) == slen(b) && memcmp(chars(a), chars(b), size_t(slen(a)) * 2) == 0); }

// ---- files and the process
struct Writer {
    std::string b; int fd; bool tty;
    void put(const char* s, size_t n) { b.append(s, n); if (b.size() > 32768 || (tty && memchr(s, '\n', n))) flush(); }
    void flush() { size_t at = 0; while (at < b.size()) { ssize_t k = write(fd, b.data() + at, b.size() - at); if (k <= 0) break; at += size_t(k); } b.clear(); }
};
static Writer& writer(int fd) { static Writer o{{}, 1, isatty(1) != 0}, e{{}, 2, true}; return fd == 2 ? e : o; }
static void N_java_io_PrintStream_put(int32_t fd, O* s) { std::string u = utf8(s); writer(fd).put(u.data(), u.size()); }
static void N_java_io_PrintStream_bytes(int32_t fd, O* a, int32_t off, int32_t n) { writer(fd).put((char*)ad<int8_t>(a) + off, size_t(n)); }
static void N_java_io_PrintStream_flush0(int32_t fd) { writer(fd).flush(); }
static int32_t N_java_lang_System_read(int32_t fd, O* a, int32_t off, int32_t n) {
    writer(1).flush();
    if (off < 0 || n < 0 || off + n > len(a)) bounds(off + n, len(a));
    return n ? int32_t(read(fd, ad<int8_t>(a) + off, size_t(n))) : 0;
}
static int32_t N_java_lang_System_open0(O* path, int32_t how) { return open(utf8(nn(path)).c_str(), how == 0 ? 0 : how == 1 ? 01101 : 02101, 0666); }
static int32_t N_java_lang_System_write0(int32_t fd, O* a, int32_t off, int32_t n) { return int32_t(write(fd, ad<int8_t>(a) + off, size_t(n))); }
static void N_java_lang_System_close0(int32_t fd) { close(fd); }
static int64_t N_java_lang_System_nanoTime() { timespec t; clock_gettime(1, &t); return int64_t(t.tv_sec) * 1000000000 + t.tv_nsec; }
static int64_t N_java_lang_System_currentTimeMillis() { timespec t; clock_gettime(0, &t); return int64_t(t.tv_sec) * 1000 + t.tv_nsec / 1000000; }
static int32_t id_hash(O* o) { if (!o->h) { static uint32_t x = 0x9e3779b9u; x ^= x << 13, x ^= x >> 17, x ^= x << 5; o->h = int32_t(x & 0x7fffffff) | 1; } return o->h; }
static int32_t N_java_lang_System_identityHashCode(O* o) { return o ? id_hash(o) : 0; }
static void N_java_lang_System_exit0(int32_t c) { writer(1).flush(); _exit(c); }
static void N_java_lang_System_gc() { collect(), free_from = 0; }
static int64_t N_java_lang_System_heap(int32_t k) { return k == 0 ? int64_t(max_heap) : k == 1 ? int64_t(blocks_used * block_size) : k == 2 ? int64_t(live_bytes + since_gc) : int64_t(gc_count); }
static int32_t N_java_lang_System_cpus() { const long n = sysconf(84); return n > 0 ? int32_t(n) : 1; }
static void N_java_lang_System_sleep0(int64_t ns) { writer(1).flush(); timespec t{time_t(ns / 1000000000), long(ns % 1000000000)}; while (nanosleep(&t, &t) != 0) {} }
static O* N_java_lang_System_getenv(O* n) { const char* v = getenv(utf8(nn(n)).c_str()); return v ? jstr(v) : nullptr; }
static void N_java_lang_System_arraycopy(O* a, int32_t i, O* b, int32_t j, int32_t n) {
    nn(a), nn(b);
    const KI &x = kinfo[a->id], &y = kinfo[b->id];
    if (x.flags != 2 || y.flags != 2 || ((x.elem < 10 || y.elem < 10) && x.elem != y.elem)) throw_new(ASE, "arraycopy: type mismatch");
    const int an = ((A*)a)->n, bn = ((A*)b)->n;
    if (i < 0 || j < 0 || n < 0 || int64_t(i) + n > an || int64_t(j) + n > bn) {
        char m[160];
        if (n < 0) snprintf(m, sizeof m, "arraycopy: length %d is negative", n);
        else if (i < 0 || int64_t(i) + n > an) snprintf(m, sizeof m, "arraycopy: last source index %lld out of bounds for length %d", (long long)i + n, an);
        else snprintf(m, sizeof m, "arraycopy: last destination index %lld out of bounds for length %d", (long long)j + n, bn);
        throw_new(AIOOBE, m);
    }
    const size_t w = x.size;
    if (y.store && a->id != b->id) { for (int k = 0; k < n; ++k) aset(b, j + k, ad<O*>(a)[i + k]); return; }
    memmove((char*)b + 16 + size_t(j) * w, (char*)a + 16 + size_t(i) * w, size_t(n) * w);
}

// ---- classes
static O* class_obj(int id) {
    static C_java_lang_Class* k = (C_java_lang_Class*)calloc(size_t(ID_MAX), sizeof(C_java_lang_Class));
    k[id].id = ID_java_lang_Class, k[id].f_num = id;
    return (O*)&k[id];
}
static O* N_java_lang_Object_getClass(O* o) { return class_obj(o->id); }
static int32_t N_java_lang_Object_hashCode(O* o) { return id_hash(o); }
static O* N_java_lang_Object_clone(O* o) { return arrclone(o); }
static O* N_java_lang_Class_name0(int32_t id) { return jstr(kinfo[id].name); }
static O* N_java_lang_Class_shown0(int32_t id) { return jstr(dots(kinfo[id].name).c_str()); }
static int32_t N_java_lang_Class_elem0(int32_t id) { return kinfo[id].flags == 2 ? kinfo[id].elem : 0; }
static int32_t N_java_lang_Class_super0(int32_t id) { return kinfo[id].super; }
static int32_t N_java_lang_Class_flags0(int32_t id) { return kinfo[id].flags; }
static O* N_java_lang_Class_of0(int32_t id) { return class_obj(id); }
static bool N_java_lang_Class_is0(int32_t id, O* o) { return is_kind(o, id); }
static O* N_java_lang_Class_values0(int32_t id) { return kinfo[id].values ? kinfo[id].values(id) : nullptr; }
static O* N_java_lang_Class_array0(int32_t id, int32_t n) {
    const int a = kinfo[id].arr;
    if (!a) return newarr<O*>(ID_A_java_lang_Object, n);  // (an array type the program never names)
    return new_array(a, n, kinfo[a].size);
}

// ---- numbers
static O* N_java_lang_Double_toString(double d) { return S_D(d); }
static O* N_java_lang_Float_toString(float d) { return S_F(d); }
static O* N_java_lang_Long_toString(int64_t d) { return S_J(d); }
static O* N_java_lang_Integer_toString(int32_t d) { return S_I(d); }
static int64_t N_java_lang_Double_doubleToRawLongBits(double d) { return __builtin_bit_cast(int64_t, d); }
static double N_java_lang_Double_longBitsToDouble(int64_t d) { return __builtin_bit_cast(double, d); }
static int32_t N_java_lang_Float_floatToRawIntBits(float d) { return __builtin_bit_cast(int32_t, d); }
static float N_java_lang_Float_intBitsToFloat(int32_t d) { return __builtin_bit_cast(float, d); }
static double parse_double(O* s, bool f) {
    std::string t = utf8(nn(s)), e;
    while (!t.empty() && (unsigned char)t.back() <= ' ') t.pop_back();
    size_t b = 0;
    while (b < t.size() && (unsigned char)t[b] <= ' ') ++b;
    t = t.substr(b);
    if (t.empty()) throw_new(NFE, "empty String");
    if (t.size() > 1 && strchr("dDfF", t.back()) && t.find('x') == std::string::npos) t.pop_back();
    char* end;
    const char* p = t.c_str();
    const char* q = p + (*p == '-' || *p == '+');
    if (!isdigit((unsigned char)*q) && *q != '.' && strcmp(q, "NaN") != 0 && strcmp(q, "Infinity") != 0) throw_new(NFE, ("For input string: \"" + utf8(s) + "\"").c_str());
    double d = f ? double(strtof(p, &end)) : strtod(p, &end);
    if (*end || end == p) throw_new(NFE, ("For input string: \"" + utf8(s) + "\"").c_str());
    return d;
}
static double N_java_lang_Double_parseDouble(O* s) { return parse_double(s, false); }
static float N_java_lang_Float_parseFloat(O* s) { return float(parse_double(s, true)); }
static O* N_java_lang_Double_fixed(double d, int32_t digits, bool sci) {  // %.nf and %.ne: rounded half up, as Java does, from the shortest digits
    int x = 0;
    std::string g = d == 0 ? "0" : shortest(d < 0 ? -d : d, x), o;
    auto round = [&](int keep) {
        if (keep < 0) { g = "0"; return true; }
        if (int(g.size()) <= keep) return false;
        const bool up = g[size_t(keep)] >= '5';
        g.resize(size_t(keep));
        if (up) {
            int i = keep - 1;
            while (i >= 0 && g[size_t(i)] == '9') g[size_t(i--)] = '0';
            if (i >= 0) ++g[size_t(i)];
            else g.insert(0, "1"), ++x;
        }
        return false;
    };
    if (sci) {
        round(digits + 1);
        while (int(g.size()) < digits + 1) g += '0';
        g.resize(size_t(digits) + 1);
        char e[16];
        snprintf(e, sizeof e, "e%c%02d", x < 0 ? '-' : '+', x < 0 ? -x : x);
        o = g.substr(0, 1) + (digits ? "." + g.substr(1) : "") + e;
    } else {
        if (round(x + 1 + digits)) x = 0;
        if (g.empty()) g = "0", x = 0;
        std::string whole = x < 0 ? "0" : g.substr(0, size_t(x) + 1), frac = x < 0 ? std::string(size_t(-x - 1), '0') + g : int(g.size()) > x + 1 ? g.substr(size_t(x) + 1) : "";
        if (x >= 0) while (int(whole.size()) < x + 1) whole += '0';
        while (int(frac.size()) < digits) frac += '0';
        frac.resize(size_t(digits));
        o = whole + (digits ? "." + frac : "");
    }
    return ascii(o.data(), int(o.size()));
}
static O* N_java_lang_String_utf8(O* s) { std::string u = utf8(s); O* a = newarr<int8_t>(ID_A_PB, int(u.size())); memcpy(ad<int8_t>(a), u.data(), u.size()); return a; }
static O* N_java_lang_String_decode(O* a, int32_t off, int32_t n) { return ((Str*)from_utf8((char*)ad<int8_t>(a) + off, size_t(n)))->f_value; }
static bool N_java_lang_String_same(O* a, O* b) { return streq(a, b); }
static void N_java_lang_String_copy(O* a, int32_t i, O* b, int32_t j, int32_t n) { memmove(ad<char16_t>(b) + j, ad<char16_t>(a) + i, size_t(n) * 2); }
static inline double N_java_lang_Math_sin(double a) { return __builtin_sin(a); }
static inline double N_java_lang_Math_cos(double a) { return __builtin_cos(a); }
static inline double N_java_lang_Math_tan(double a) { return __builtin_tan(a); }
static inline double N_java_lang_Math_asin(double a) { return __builtin_asin(a); }
static inline double N_java_lang_Math_acos(double a) { return __builtin_acos(a); }
static inline double N_java_lang_Math_atan(double a) { return __builtin_atan(a); }
static inline double N_java_lang_Math_exp(double a) { return __builtin_exp(a); }
static inline double N_java_lang_Math_log(double a) { return __builtin_log(a); }
static inline double N_java_lang_Math_log10(double a) { return __builtin_log10(a); }
static inline double N_java_lang_Math_cbrt(double a) { return __builtin_cbrt(a); }
static inline double N_java_lang_Math_sinh(double a) { return __builtin_sinh(a); }
static inline double N_java_lang_Math_cosh(double a) { return __builtin_cosh(a); }
static inline double N_java_lang_Math_tanh(double a) { return __builtin_tanh(a); }
static inline double N_java_lang_Math_expm1(double a) { return __builtin_expm1(a); }
static inline double N_java_lang_Math_log1p(double a) { return __builtin_log1p(a); }
static inline double N_java_lang_Math_pow(double a, double b) { return __builtin_pow(a, b); }
static inline double N_java_lang_Math_atan2(double a, double b) { return __builtin_atan2(a, b); }
static inline double N_java_lang_Math_hypot(double a, double b) { return __builtin_hypot(a, b); }
static inline double N_java_lang_Math_IEEEremainder(double a, double b) { return __builtin_remainder(a, b); }
static void N_java_util_DualPivotQuicksort_sortI(O* a, int32_t lo, int32_t hi) { std::sort(ad<int32_t>(a) + lo, ad<int32_t>(a) + hi); }
static void N_java_util_DualPivotQuicksort_sortL(O* a, int32_t lo, int32_t hi) { std::sort(ad<int64_t>(a) + lo, ad<int64_t>(a) + hi); }
static void N_java_util_DualPivotQuicksort_sortS(O* a, int32_t lo, int32_t hi) { std::sort(ad<int16_t>(a) + lo, ad<int16_t>(a) + hi); }
static void N_java_util_DualPivotQuicksort_sortC(O* a, int32_t lo, int32_t hi) { std::sort(ad<char16_t>(a) + lo, ad<char16_t>(a) + hi); }
static void N_java_util_DualPivotQuicksort_sortB(O* a, int32_t lo, int32_t hi) { std::sort(ad<int8_t>(a) + lo, ad<int8_t>(a) + hi); }
static void N_java_util_DualPivotQuicksort_sortF(O* a, int32_t lo, int32_t hi) { std::sort(ad<float>(a) + lo, ad<float>(a) + hi, [](float x, float y) { return x < y || (x != y && x == x) || (x == y && __builtin_signbit(x) && !__builtin_signbit(y)) ? !(x > y) : false; }); }
static void N_java_util_DualPivotQuicksort_sortD(O* a, int32_t lo, int32_t hi) { std::sort(ad<double>(a) + lo, ad<double>(a) + hi, [](double x, double y) { return x < y || (x != y && x == x) || (x == y && __builtin_signbit(x) && !__builtin_signbit(y)) ? !(x > y) : false; }); }
static inline double N_java_lang_Math_sqrt(double a) { return __builtin_sqrt(a); }
static inline double N_java_lang_Math_floor(double a) { return __builtin_floor(a); }
static inline double N_java_lang_Math_ceil(double a) { return __builtin_ceil(a); }
static inline double N_java_lang_Math_rint(double a) { return __builtin_rint(a); }
static inline double N_java_lang_Math_fma(double a, double b, double c) { return __builtin_fma(a, b, c); }
static inline double N_java_lang_Math_copySign(double a, double b) { return __builtin_copysign(a, b); }
static inline int64_t N_java_lang_Math_multiplyHigh(int64_t a, int64_t b) { return int64_t(((__int128)a * b) >> 64); }

static int8_t N_jdk_internal_misc_Unsafe_getByte(O*, O* o, int64_t at) { int8_t v; memcpy(&v, (char*)o + at, sizeof v); return v; }
static void N_jdk_internal_misc_Unsafe_putByte(O*, O* o, int64_t at, int8_t v) { memcpy((char*)o + at, &v, sizeof v); }
static int16_t N_jdk_internal_misc_Unsafe_getShort(O*, O* o, int64_t at) { int16_t v; memcpy(&v, (char*)o + at, sizeof v); return v; }
static void N_jdk_internal_misc_Unsafe_putShort(O*, O* o, int64_t at, int16_t v) { memcpy((char*)o + at, &v, sizeof v); }
static char16_t N_jdk_internal_misc_Unsafe_getChar(O*, O* o, int64_t at) { char16_t v; memcpy(&v, (char*)o + at, sizeof v); return v; }
static void N_jdk_internal_misc_Unsafe_putChar(O*, O* o, int64_t at, char16_t v) { memcpy((char*)o + at, &v, sizeof v); }
static int32_t N_jdk_internal_misc_Unsafe_getInt(O*, O* o, int64_t at) { int32_t v; memcpy(&v, (char*)o + at, sizeof v); return v; }
static void N_jdk_internal_misc_Unsafe_putInt(O*, O* o, int64_t at, int32_t v) { memcpy((char*)o + at, &v, sizeof v); }
static int64_t N_jdk_internal_misc_Unsafe_getLong(O*, O* o, int64_t at) { int64_t v; memcpy(&v, (char*)o + at, sizeof v); return v; }
static void N_jdk_internal_misc_Unsafe_putLong(O*, O* o, int64_t at, int64_t v) { memcpy((char*)o + at, &v, sizeof v); }
static bool N_jdk_internal_misc_Unsafe_getBoolean(O*, O* o, int64_t at) { bool v; memcpy(&v, (char*)o + at, sizeof v); return v; }
static void N_jdk_internal_misc_Unsafe_putBoolean(O*, O* o, int64_t at, bool v) { memcpy((char*)o + at, &v, sizeof v); }
static float N_jdk_internal_misc_Unsafe_getFloat(O*, O* o, int64_t at) { float v; memcpy(&v, (char*)o + at, sizeof v); return v; }
static void N_jdk_internal_misc_Unsafe_putFloat(O*, O* o, int64_t at, float v) { memcpy((char*)o + at, &v, sizeof v); }
static double N_jdk_internal_misc_Unsafe_getDouble(O*, O* o, int64_t at) { double v; memcpy(&v, (char*)o + at, sizeof v); return v; }
static void N_jdk_internal_misc_Unsafe_putDouble(O*, O* o, int64_t at, double v) { memcpy((char*)o + at, &v, sizeof v); }

// ---- start and end
static void rt_start(int, char**) {
    stack_base = (char*)__builtin_frame_address(0) + 4096;
    extern char** environ;
    if (uintptr_t top = uintptr_t(environ); uintptr_t(stack_base) > top) stack_base = (char*)top;
    for (size_t n = size_t(1) << 36; !heap_lo; n >>= 1) {
        void* p = mmap(nullptr, n, 3, 0x4022, -1, 0);
        if (p == (void*)-1) { if (n < block_size * 16) _exit(1); continue; }
        heap_lo = (char*)((uintptr_t(p) + block_size - 1) & ~(block_size - 1)), blocks_max = n / block_size - 1;
    }
    auto table = [](size_t n) { return mmap(nullptr, n, 3, 0x4022, -1, 0); };
    block_kind = (uint32_t*)table(blocks_max * 4), mark_bits = (uint8_t*)table(blocks_max * (block_size / 128)), block_new = (uint8_t*)table(blocks_max);
    max_heap = size_t(sysconf(85)) * size_t(sysconf(30)) / 2;
    if (const char* m = getenv("JAVA_MAX_HEAP_MB")) max_heap = size_t(atol(m)) << 20;
    next_gc = size_t(32) << 20;
    setlocale(0, "C.UTF-8");
}
static O* rt_args(int argc, char** argv) {
    O* a = newarr<O*>(ID_A_java_lang_String, argc > 0 ? argc - 1 : 0);
    for (int i = 1; i < argc; ++i) ad<O*>(a)[i - 1] = jstr(argv[i]);
    return a;
}
static void rt_end() { M_java_lang_System_flush(); writer(1).flush(); }
)RT";

inline const char* const runtime_headers = R"RT(
#include <csetjmp>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwctype>
#include <cwchar>
#include <algorithm>
#include <charconv>
#include <clocale>
#include <string>
#include <sys/mman.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
)RT";

}
