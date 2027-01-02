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
struct FI { int cls; const char* name; int off; char kind; };
union JV { int64_t j; int32_t i; double d; float f; bool z; int8_t b; int16_t s; char16_t c; O* l; };
struct MI { int cls; const char *name, *params; char ret; bool stat; void (*call)(O*, const JV*, JV*); };
#IF open#
static FI* field_table;
#ELSE#
extern const FI field_table[];
#END#
#IF open#
static MI* method_table;
#ELSE#
extern const MI method_table[];
#END#
struct RI { const char* name; const char* data; int size; };
extern const RI resource_table[];
struct KI { const char* name; int arr, elem; unsigned size; const uint16_t* refs; bool (*store)(O*); int flags, super; O* (*values)(int); const int* above; };
#IF wasm#
typedef O* volatile Ref;  // for the collector, which cannot see the engine's registers
typedef uint32_t Word;
#ELSE#
typedef O* Ref;
typedef uintptr_t Word;
#END#
#IF arm64#
static constexpr const char* java_cpu = "aarch64";
#ELSE#
static constexpr const char* java_cpu = sizeof(void*) == 4 ? "wasm32" : "amd64";
#END#
#IF open#
static KI* kinfo;
static int ids_end;
static O* rt_pending;  // an exception on its way between a program and a module
static bool rt_is(int id, int type);
static void* rt_impl(int id, int k, const char* name);
static void rt_check();
#ELSE#
extern const KI kinfo[];
#END#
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
enum { NPE, AIOOBE, AE, CCE, NASE, OOM, AME, ASE, ME, NFE, IOOBE, CNSE, IMSE, UOE, ULE };
[[noreturn, gnu::cold, gnu::noinline]] static void npe() { throw_new(NPE, nullptr); }
[[noreturn, gnu::cold, gnu::noinline]] static void throw_match() { throw_new(ME, nullptr); }
[[noreturn, gnu::cold, gnu::noinline]] static void bounds(int i, int n) { char b[80]; snprintf(b, sizeof b, "Index %d out of bounds for length %d", i, n); throw_new(AIOOBE, b); }
static inline O* nn(O* o) { if (!o) [[unlikely]] npe(); return o; }
#IF wasm#
__attribute__((import_module("java"), import_name("thrown"))) void page_thrown(const char*);
#END#
[[noreturn]] static void jthrow(O* o) {
    nn(o);
#IF wasm#
    page_thrown(kinfo[o->id].name);
#END#
    throw Ex(o);
}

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
#IF open#
static O** more_roots[65536]; static size_t more_root_n;
#END#

// ---- threads: one runs Java at a time, and hands over where it blocks, or after a while to one that waits
struct Thr {
    O* java = nullptr;
    Thr* next = nullptr;
    char *base = nullptr, *low = nullptr;  // its stack, as far as it was used when it stopped
    uintptr_t regs[32] = {};
    alignas(16) uintptr_t saved[40] = {};
    pthread_cond_t cv = {};
    bool wake = false, permit = false, interrupted = false, notified = false, away = false;
    Thr* queue = nullptr;  // the next that waits for the same
};
static Thr main_thr;
static Thr *threads = &main_thr, *cur = &main_thr;
#IF wasm#
static Thr* me;
// A page has one thread. Each of Java's is a stack of its own there, which the page puts aside and takes up again, and whose
// turn it is the page says (see ftlc_java.js).
__attribute__((import_module("java"), import_name("block"))) void page_block(Thr*, double milliseconds);
__attribute__((import_module("java"), import_name("wake"))) void page_wake(Thr*);
__attribute__((import_module("java"), import_name("start"))) void page_start(Thr*, char* stack);
__attribute__((import_module("java"), import_name("frame"))) void page_frame(Thr*);
static int64_t now_ns() { timespec t; clock_gettime(1, &t); return int64_t(t.tv_sec) * 1000000000 + t.tv_nsec; }
static void out_flush();
static void leave() {}
static void enter_again() {}
static void wake(Thr* t) { t->wake = true; page_wake(t); }
[[gnu::noinline]] static void block(int64_t ns) {
    Thr* t = cur;
    out_flush();
    if (!t->wake) { volatile int here = 0; t->low = (char*)((uintptr_t(&here) & ~uintptr_t(15)) - 256); page_block(t, ns < 0 ? -1 : double(ns) / 1e6); cur = t; }
    t->wake = false;
}
static void yield_turn() { block(0); }
static void save_registers(uintptr_t*, uintptr_t*) {}
// For the code of a program's native methods: what takes time in a page.
extern "C" void ftlc_java_sleep(double ms) { block(ms > 0 ? int64_t(ms * 1e6) : 0); }
extern "C" void ftlc_java_frame() { Thr* t = cur; volatile int here = 0; out_flush(); t->low = (char*)((uintptr_t(&here) & ~uintptr_t(15)) - 256); page_frame(t); cur = t; }
#ELSE#
static __thread Thr* me;
static pthread_mutex_t gate = {};
static pthread_cond_t turn = {};
static uint64_t tickets = 1, serving = 0;
static int64_t turn_since;
static int64_t now_ns() { timespec t; clock_gettime(1, &t); return int64_t(t.tv_sec) * 1000000000 + t.tv_nsec; }
static void take_turn() {
    Thr* t = me;
    pthread_mutex_lock(&gate);
    const uint64_t mine = tickets++;
    while (serving != mine) pthread_cond_wait(&turn, &gate);
    pthread_mutex_unlock(&gate);
    cur = t, turn_since = now_ns();
}
static void give_turn() {
    pthread_mutex_lock(&gate);
    ++serving;
    pthread_cond_broadcast(&turn);
    pthread_mutex_unlock(&gate);
}
[[gnu::noinline]] static void save_registers(uintptr_t* regs, uintptr_t* saved) {
#IF arm64#
    setjmp(*(jmp_buf*)saved);  // (and the ones a call may change are on the stack: see collector)
#END#
#IF x64#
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
}
static void (*volatile register_saver)(uintptr_t*, uintptr_t*) = save_registers;
[[gnu::noinline]] static void leave_now() {  // lets others run; what this thread holds is seen from here up
    Thr* t = me;
    save_registers(t->regs, t->saved);
    t->low = (char*)(uintptr_t(__builtin_frame_address(0)) - 512);
    t->away = true;
    give_turn();
}
static void (*volatile leaver)() = leave_now;  // (through a pointer, as the collector)
static void leave() { leaver(); }
static void enter_again() { take_turn(); me->away = false; }
static void yield_turn() { if (tickets > serving + 1) leave(), enter_again(); }
static void wake(Thr* t) { pthread_mutex_lock(&gate); t->wake = true; pthread_cond_signal(&t->cv); pthread_mutex_unlock(&gate); }
static void out_flush();
static void block(int64_t ns) {  // until woken, or for a time if it is not negative
    Thr* t = me;
    out_flush();
    leave();
    pthread_mutex_lock(&gate);
    if (ns < 0) { while (!t->wake) pthread_cond_wait(&t->cv, &gate); }
    else {
        timespec e;
        clock_gettime(0, &e);
        const int64_t at = int64_t(e.tv_nsec) + ns % 1000000000;
        e.tv_sec += time_t(ns / 1000000000 + at / 1000000000), e.tv_nsec = long(at % 1000000000);
        while (!t->wake) if (pthread_cond_timedwait(&t->cv, &gate, &e) != 0) break;
    }
    t->wake = false;
    pthread_mutex_unlock(&gate);
    enter_again();
}
#END#
// A class is made ready by one thread, and the others wait for it.
struct Init { bool done; Thr* by; };
struct Initializing {
    Init& i; bool mine = false;
    explicit Initializing(Init& x) : i(x) {
        while (i.by && i.by != cur) block(1000000);
        if (!i.by && !i.done) i.by = cur, mine = true;
    }
    Initializing(const Initializing&) = delete;
    ~Initializing() { if (mine) i.done = true, i.by = nullptr; }
};
struct Monitor { O* o; Monitor* next; Thr* owner; int count; Thr *enter, *waiting; };
static Monitor* monitors[1024];
static Monitor* free_monitors;
static Monitor*& monitor_at(O* o) {
    Monitor** m = &monitors[(uintptr_t(o) >> 4) % 1024];
    while (*m && (*m)->o != o) m = &(*m)->next;
    return *m;
}
static void push_last(Thr*& list, Thr* t) { t->queue = nullptr; Thr** p = &list; while (*p) p = &(*p)->queue; *p = t; }
static void take_out(Thr*& list, Thr* t) { for (Thr** p = &list; *p; p = &(*p)->queue) if (*p == t) { *p = t->queue; return; } }
static void monitor_enter(O* o, int times = 1) {
    nn(o);
    for (;;) {
        Monitor*& m = monitor_at(o);
        if (!m) { Monitor* f = free_monitors; if (f) free_monitors = f->next; else f = (Monitor*)malloc(sizeof(Monitor)); *f = {o, nullptr, nullptr, 0, nullptr, nullptr}; m = f; }
        if (!m->owner || m->owner == cur) { m->owner = cur, m->count += times; return; }
        push_last(m->enter, cur);
        block(-1);
        if (Monitor* k = monitor_at(o)) take_out(k->enter, cur);
    }
}
static int monitor_exit(O* o, bool all = false) {
    Monitor*& m = monitor_at(o);
    if (!m || m->owner != cur) throw_new(IMSE, "current thread is not owner");
    const int had = m->count;
    m->count = all ? 0 : had - 1;
    if (m->count) return had;
    m->owner = nullptr;
    if (m->enter) wake(m->enter);
    else if (!m->waiting) { Monitor* f = m; m = f->next, f->next = free_monitors, free_monitors = f; }
    return had;
}
struct Synchronized { O* o; explicit Synchronized(O* x) : o(x) { monitor_enter(x); } Synchronized(const Synchronized&) = delete; ~Synchronized() { monitor_exit(o); } };
static bool monitor_wait(O* o, int64_t ns) {  // false: interrupted
    Thr* t = cur;
    if (t->interrupted) { t->interrupted = false; return false; }
    const int had = monitor_exit(o, true);
    Monitor*& q = monitor_at(o);
    if (!q) { monitor_enter(o), monitor_at(o)->owner = nullptr, monitor_at(o)->count = 0; }
    Monitor* m = monitor_at(o);
    t->notified = false;
    push_last(m->waiting, t);
    const int64_t end = ns < 0 ? -1 : now_ns() + ns;
    while (!t->notified && !t->interrupted) {
        const int64_t left = ns < 0 ? -1 : end - now_ns();
        if (ns >= 0 && left <= 0) break;
        block(left);
    }
    if (!t->notified) take_out(m->waiting, t);
    monitor_enter(o, had);
    if (t->interrupted && !t->notified) { t->interrupted = false; return false; }
    return true;
}
static void monitor_notify(O* o, bool all) {
    Monitor* m = monitor_at(o);
    if (!m || m->owner != cur) throw_new(IMSE, "current thread is not owner");
    while (Thr* t = m->waiting) { m->waiting = t->queue, t->notified = true, wake(t); if (!all) break; }
}
static void mark_jni();
static O** weak_list; static size_t weak_n, weak_cap;  // references seen while marking
static O* weak_pending;                                 // cleared ones, for their queues
static void clear_references();
static void drain() {
    while (mark_n) {
        O* o = mark_stack[--mark_n];
        const KI& k = kinfo[o->id];
        live_bytes += bytes_of(o);
        if (k.flags == 2) { if (k.elem >= 10) { O** d = (O**)((char*)o + 16); for (int i = 0, n = ((A*)o)->n; i < n; ++i) if (d[i]) mark(d[i]); } }
        else {
            if (k.flags & 8) { if (weak_n == weak_cap) weak_cap = weak_cap ? weak_cap * 2 : 4096, weak_list = (O**)realloc(weak_list, weak_cap * 8); weak_list[weak_n++] = o; }
            if (k.refs) for (const uint16_t* r = k.refs; *r; ++r) if (O* q = *(O**)((char*)o + *r)) mark(q);
        }
    }
}
[[gnu::noinline]] static void collect_now() {
    // All registers: ftlc knows which of them a function really uses, and keeps values in the others across a call of it.
    uintptr_t regs[32] = {};
    alignas(16) uintptr_t saved[40] = {};
    save_registers(regs, saved);
    ++gc_count;
    memset(mark_bits, 0, blocks_used * (block_size / 128)), memset(block_new, 0, blocks_used);
    for (uintptr_t r : regs) mark_maybe(r);
    for (uintptr_t r : saved) mark_maybe(r);
    for (char* p = (char*)(uintptr_t(&regs) & ~uintptr_t(7)); p < cur->base; p += sizeof(Word)) mark_maybe(*(Word*)p);
    for (Thr* t = threads; t; t = t->next) {
        if (t->java) mark(t->java);
        if (t == cur || !t->low) continue;
        for (uintptr_t x : t->regs) mark_maybe(x);
        for (uintptr_t x : t->saved) mark_maybe(x);
        for (char* p = (char*)(uintptr_t(t->low) & ~uintptr_t(7)); p < t->base; p += sizeof(Word)) mark_maybe(*(Word*)p);
    }
    for (Monitor* m : monitors) for (; m; m = m->next) mark(m->o);
    mark_jni();
    if (weak_pending) mark(weak_pending);
    weak_n = 0;
    for (O** const* r = roots; *r; ++r) mark(**r);
#IF open#
    if (rt_pending) mark(rt_pending);
    for (size_t i = 0; i < more_root_n; ++i) mark(*more_roots[i]);
#END#
    for (Ex* e = Ex::first; e; e = e->n) mark(e->o);
    live_bytes = 0;
    drain();
    clear_references();
    drain();
    for (size_t b = 0; b < blocks_used; ++b) {
        uint32_t k = block_kind[b];
        if (!(k & large_first)) continue;
        size_t n = k & ~large_first;
        if (marked(b * block_size >> 4)) { b += n - 1; continue; }
        memset(block_kind + b, 0, n * 4);
        #IF wasm#
        memset(heap_lo + b * block_size, 0, n * block_size);
#ELSE#
        madvise(heap_lo + b * block_size, n * block_size, 4);
#END#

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
static constexpr bool collects_anywhere = sizeof(void*) == 8;
[[gnu::noinline]] static O* alloc_slow(size_t n) {
#IF wasm#
    if (live_bytes + since_gc + n > max_heap) throw_new(OOM, "Java heap space");  // (see gc_poll)
#ELSE#
    if (since_gc > next_gc) collect(), free_from = 0;
    if (tickets > serving + 1 && now_ns() - turn_since > 4000000) yield_turn();
    if (live_bytes + since_gc + n > max_heap) {
        collect(), free_from = 0;
        if (live_bytes + n > max_heap) throw_new(OOM, "Java heap space");
    }
#END#
    if (n > small_max) {
        const size_t k = (n + block_size - 1) / block_size;
        char* p = take_blocks(k);
        if (!p && collects_anywhere) collect(), free_from = 0, p = take_blocks(k);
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
        if (!p) { if (collects_anywhere) collect(), free_from = 0; if (!sweep_some(c) && !(p = take_blocks(1))) throw_new(OOM, "Java heap space"); }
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

// What the program's own code calls. In WebAssembly this is where the collector may run: all the references of that code are in
// memory then, those of the code here may not be.
static int no_gc;
struct NoGc { NoGc() { ++no_gc; } NoGc(const NoGc&) = delete; ~NoGc() { --no_gc; } };
static inline void gc_poll() { if constexpr (!collects_anywhere) if (since_gc > next_gc && !no_gc) [[unlikely]] collect(), free_from = 0; }
static inline O* gmk_obj(size_t n, int id) { gc_poll(); return mk_obj(n, id); }

// ---- arrays
//[shared
template <class T> static inline T* ad(O* a) { return (T*)((char*)a + 16); }
static inline int len(O* a) { return ((A*)nn(a))->n; }
template <class T> static inline T& at(O* a, int i) {
    if (!a) [[unlikely]] npe();
    if (unsigned(i) >= unsigned(((A*)a)->n)) [[unlikely]] bounds(i, ((A*)a)->n);
    return ad<T>(a)[i];
}
[[noreturn, gnu::cold, gnu::noinline]] static void bad_store(O* v) { throw_new(ASE, kinfo[v->id].name); }
//shared]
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
template <class T> static inline O* gnewarr(int id, int n) { gc_poll(); return newarr<T>(id, n); }
template <class T> static inline O* garrlit(int id, const T* k, int n) { gc_poll(); return arrlit<T>(id, k, n); }
static O* gnewmulti(const int* id, const int* n, int k) { gc_poll(); return newmulti(id, n, k); }
static O* arrclone(O* a) { nn(a); const size_t n = bytes_of(a); O* o = alloc(n); memcpy(o, a, n); o->h = 0; return o; }

// ---- arithmetic
//[shared
[[noreturn, gnu::cold, gnu::noinline]] static void by_zero() { throw_new(AE, "/ by zero"); }
template <class T> static inline T jdiv(T a, T b) { if (b == 0) [[unlikely]] by_zero(); return b == -1 ? T(0 - uint64_t(a)) : T(a / b); }
template <class T> static inline T jrem(T a, T b) { if (b == 0) [[unlikely]] by_zero(); return b == -1 ? T(0) : T(a % b); }
static inline int32_t d2i(double d) { return d != d ? 0 : d <= -2147483648.0 ? (-2147483647 - 1) : d >= 2147483647.0 ? 2147483647 : int32_t(d); }
static inline int64_t d2l(double d) { return d != d ? 0 : d <= -9223372036854775808.0 ? (-9223372036854775807LL - 1) : d >= 9223372036854775808.0 ? 9223372036854775807LL : int64_t(d); }
//shared]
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
static void out_flush() { if (!writer(1).b.empty()) writer(1).flush(); }
static void N_java_io_PrintStream_put(int32_t fd, O* s) { std::string u = utf8(s); if (fd == 2) writer(1).flush(); writer(fd).put(u.data(), u.size()); }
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
static int32_t N_java_lang_System_cpus() { const long n = sizeof(void*) == 4 ? 1 : sysconf(84); return n > 0 ? int32_t(n) : 1; }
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
    static C_java_lang_Class* k = (C_java_lang_Class*)calloc(#IF open#65536#ELSE#size_t(ID_MAX)#END#, sizeof(C_java_lang_Class));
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
#IF wasm#
// A browser has these in its compiler, and its JavaScript wants of them what Java does.
__attribute__((import_module("java"), import_name("sin"))) double N_java_lang_Math_sin(double);
__attribute__((import_module("java"), import_name("cos"))) double N_java_lang_Math_cos(double);
__attribute__((import_module("java"), import_name("tan"))) double N_java_lang_Math_tan(double);
__attribute__((import_module("java"), import_name("asin"))) double N_java_lang_Math_asin(double);
__attribute__((import_module("java"), import_name("acos"))) double N_java_lang_Math_acos(double);
__attribute__((import_module("java"), import_name("atan"))) double N_java_lang_Math_atan(double);
__attribute__((import_module("java"), import_name("exp"))) double N_java_lang_Math_exp(double);
__attribute__((import_module("java"), import_name("log"))) double N_java_lang_Math_log(double);
__attribute__((import_module("java"), import_name("pow"))) double N_java_lang_Math_pow(double, double);
__attribute__((import_module("java"), import_name("atan2"))) double N_java_lang_Math_atan2(double, double);
#ELSE#
static inline double N_java_lang_Math_sin(double a) { return __builtin_sin(a); }
static inline double N_java_lang_Math_cos(double a) { return __builtin_cos(a); }
static inline double N_java_lang_Math_tan(double a) { return __builtin_tan(a); }
static inline double N_java_lang_Math_asin(double a) { return __builtin_asin(a); }
static inline double N_java_lang_Math_acos(double a) { return __builtin_acos(a); }
static inline double N_java_lang_Math_atan(double a) { return __builtin_atan(a); }
static inline double N_java_lang_Math_exp(double a) { return __builtin_exp(a); }
static inline double N_java_lang_Math_log(double a) { return __builtin_log(a); }
// (C has 1 for one to the power of anything)
static inline double N_java_lang_Math_pow(double a, double b) { return b != b || (__builtin_fabs(a) == 1 && __builtin_isinf(b)) ? __builtin_nan("") : __builtin_pow(a, b); }
static inline double N_java_lang_Math_atan2(double a, double b) { return __builtin_atan2(a, b); }
#END#
static inline double N_java_lang_Math_log10(double a) { return __builtin_log10(a); }
static inline double N_java_lang_Math_cbrt(double a) { return __builtin_cbrt(a); }
static inline double N_java_lang_Math_sinh(double a) { return __builtin_sinh(a); }
static inline double N_java_lang_Math_cosh(double a) { return __builtin_cosh(a); }
static inline double N_java_lang_Math_tanh(double a) { return __builtin_tanh(a); }
static inline double N_java_lang_Math_expm1(double a) { return __builtin_expm1(a); }
static inline double N_java_lang_Math_log1p(double a) { return __builtin_log1p(a); }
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

// ---- native libraries, by the JNI: a reference there is the object's address, as objects do not move
static O* jni_pending;
static O** jni_refs; static size_t jni_ref_n, jni_ref_cap;
static void mark_jni() { if (jni_pending) mark(jni_pending); for (size_t i = 0; i < jni_ref_n; ++i) if (jni_refs[i]) mark(jni_refs[i]); }
static std::string slashes(const char* n) { std::string s = n; for (char& c : s) if (c == '/') c = '.'; return s; }
static int class_named(const std::string& n) { for (int i = 1; i < #IF open#ids_end#ELSE#ID_MAX#END#; ++i) if (kinfo[i].name && n == kinfo[i].name) return i; return 0; }
static int jclass_id(O* c) { return ((C_java_lang_Class*)c)->f_num; }
static const MI* method_named(int id, const char* n, const std::string& params) {
    for (int k = id; k; k = kinfo[k].super) for (const MI* m = method_table; m->name; ++m) if (m->cls == k && strcmp(m->name, n) == 0 && params == m->params) return m;
    for (const MI* m = method_table; m->name; ++m) if (strcmp(m->name, n) == 0 && params == m->params && (kinfo[m->cls].flags & 4)) return m;
    return nullptr;
}
static const FI* field_named(int id, const char* n) { for (int k = id; k; k = kinfo[k].super) for (const FI* f = field_table; f->name; ++f) if (f->cls == k && strcmp(f->name, n) == 0) return f; return nullptr; }
#IF open#
static void rt_check() { if (rt_pending) [[unlikely]] { O* e = rt_pending; rt_pending = nullptr; jthrow(e); } }
#END#
#JNI#
#IF wasm#
#ELSE#
extern "C" void* dlopen(const char*, int);
extern "C" void* dlsym(void*, const char*);
extern "C" char* dlerror();
static void* jni_libs[64]; static int jni_lib_n;
static void* jni_find(const char* a, const char* b) {
    for (const char* n : {a, b}) for (int i = 0; i < jni_lib_n; ++i) if (void* p = dlsym(jni_libs[i], n)) return p;
    throw_new(ULE, a);
}
#END#
struct JniTurn {  // code of a library may call from where it left others run
    bool had; JniTurn() : had(!me || !me->away) { if (!had) enter_again(); } ~JniTurn() { if (!had) leave(); }
};
static void jni_throw(int k, const char* m) { try { throw_new(k, m); } catch (Ex& e) { jni_pending = e.o; } }
static O* jni_FindClass(void*, const char* n) { JniTurn t; const int i = class_named(slashes(n)); if (!i) { jni_throw(ULE, n); return nullptr; } return class_obj(i); }
static const MI* jni_GetMethodID(void*, O* c, const char* n, const char* sig) {
    JniTurn t;
    const std::string s = sig;
    const MI* m = method_named(jclass_id(c), n, s.substr(1, s.find(')') - 1));
    if (!m) jni_throw(ULE, (std::string(kinfo[jclass_id(c)].name) + "." + n + sig).c_str());
    return m;
}
struct FieldOffset;
static FieldOffset* jni_GetFieldID(void*, O* c, const char* n, const char*) { JniTurn t; const FI* f = field_named(jclass_id(c), n); if (!f) jni_throw(ULE, (std::string(kinfo[jclass_id(c)].name) + "." + n).c_str()); return (FieldOffset*)uintptr_t(f ? f->off : 0); }
static JV jni_run(const MI* m, O* o, const JV* a) { NoGc held; JV r{}; try { m->call(o, a, &r);#IF open# rt_check();#END# } catch (Ex& e) { jni_pending = e.o; } return r; }
static void jni_args(const MI* m, va_list ap, JV* a) {
    for (const char* p = m->params; *p; ++a)
        switch (*p++) {
            case 'J': a->j = va_arg(ap, int64_t); break;
            case 'F': a->f = float(va_arg(ap, double)); break;
            case 'D': a->d = va_arg(ap, double); break;
            case 'Z': case 'B': case 'C': case 'S': case 'I': a->j = 0, a->i = va_arg(ap, int); break;
            case '[': while (*p == '[') ++p; if (*p++ != 'L') { a->l = va_arg(ap, O*); break; } [[fallthrough]];
            default: while (*p++ != ';') {} a->l = va_arg(ap, O*);
        }
}
static O* jni_CallObjectMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return r.l; }
static O* jni_CallObjectMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return r.l; }
static O* jni_CallStaticObjectMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return r.l; }
static O* jni_CallStaticObjectMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return r.l; }
static O* jni_GetObjectField(void*, O* o, FieldOffset* f) { return *(O**)((char*)o + size_t(uintptr_t(f))); }
static void jni_SetObjectField(void*, O* o, FieldOffset* f, O* v) { *(O**)((char*)o + size_t(uintptr_t(f))) = v; }
static uint8_t jni_CallBooleanMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return uint8_t(r.z); }
static uint8_t jni_CallBooleanMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return uint8_t(r.z); }
static uint8_t jni_CallStaticBooleanMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return uint8_t(r.z); }
static uint8_t jni_CallStaticBooleanMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return uint8_t(r.z); }
static uint8_t jni_GetBooleanField(void*, O* o, FieldOffset* f) { return *(uint8_t*)((char*)o + size_t(uintptr_t(f))); }
static void jni_SetBooleanField(void*, O* o, FieldOffset* f, uint8_t v) { *(uint8_t*)((char*)o + size_t(uintptr_t(f))) = v; }
static int8_t jni_CallByteMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return int8_t(r.b); }
static int8_t jni_CallByteMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return int8_t(r.b); }
static int8_t jni_CallStaticByteMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return int8_t(r.b); }
static int8_t jni_CallStaticByteMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return int8_t(r.b); }
static int8_t jni_GetByteField(void*, O* o, FieldOffset* f) { return *(int8_t*)((char*)o + size_t(uintptr_t(f))); }
static void jni_SetByteField(void*, O* o, FieldOffset* f, int8_t v) { *(int8_t*)((char*)o + size_t(uintptr_t(f))) = v; }
static char16_t jni_CallCharMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return char16_t(r.c); }
static char16_t jni_CallCharMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return char16_t(r.c); }
static char16_t jni_CallStaticCharMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return char16_t(r.c); }
static char16_t jni_CallStaticCharMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return char16_t(r.c); }
static char16_t jni_GetCharField(void*, O* o, FieldOffset* f) { return *(char16_t*)((char*)o + size_t(uintptr_t(f))); }
static void jni_SetCharField(void*, O* o, FieldOffset* f, char16_t v) { *(char16_t*)((char*)o + size_t(uintptr_t(f))) = v; }
static int16_t jni_CallShortMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return int16_t(r.s); }
static int16_t jni_CallShortMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return int16_t(r.s); }
static int16_t jni_CallStaticShortMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return int16_t(r.s); }
static int16_t jni_CallStaticShortMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return int16_t(r.s); }
static int16_t jni_GetShortField(void*, O* o, FieldOffset* f) { return *(int16_t*)((char*)o + size_t(uintptr_t(f))); }
static void jni_SetShortField(void*, O* o, FieldOffset* f, int16_t v) { *(int16_t*)((char*)o + size_t(uintptr_t(f))) = v; }
static int32_t jni_CallIntMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return int32_t(r.i); }
static int32_t jni_CallIntMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return int32_t(r.i); }
static int32_t jni_CallStaticIntMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return int32_t(r.i); }
static int32_t jni_CallStaticIntMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return int32_t(r.i); }
static int32_t jni_GetIntField(void*, O* o, FieldOffset* f) { return *(int32_t*)((char*)o + size_t(uintptr_t(f))); }
static void jni_SetIntField(void*, O* o, FieldOffset* f, int32_t v) { *(int32_t*)((char*)o + size_t(uintptr_t(f))) = v; }
static int64_t jni_CallLongMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return int64_t(r.j); }
static int64_t jni_CallLongMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return int64_t(r.j); }
static int64_t jni_CallStaticLongMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return int64_t(r.j); }
static int64_t jni_CallStaticLongMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return int64_t(r.j); }
static int64_t jni_GetLongField(void*, O* o, FieldOffset* f) { return *(int64_t*)((char*)o + size_t(uintptr_t(f))); }
static void jni_SetLongField(void*, O* o, FieldOffset* f, int64_t v) { *(int64_t*)((char*)o + size_t(uintptr_t(f))) = v; }
static float jni_CallFloatMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return float(r.f); }
static float jni_CallFloatMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return float(r.f); }
static float jni_CallStaticFloatMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return float(r.f); }
static float jni_CallStaticFloatMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return float(r.f); }
static float jni_GetFloatField(void*, O* o, FieldOffset* f) { return *(float*)((char*)o + size_t(uintptr_t(f))); }
static void jni_SetFloatField(void*, O* o, FieldOffset* f, float v) { *(float*)((char*)o + size_t(uintptr_t(f))) = v; }
static double jni_CallDoubleMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return double(r.d); }
static double jni_CallDoubleMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return double(r.d); }
static double jni_CallStaticDoubleMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a); return double(r.d); }
static double jni_CallStaticDoubleMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a); return double(r.d); }
static double jni_GetDoubleField(void*, O* o, FieldOffset* f) { return *(double*)((char*)o + size_t(uintptr_t(f))); }
static void jni_SetDoubleField(void*, O* o, FieldOffset* f, double v) { *(double*)((char*)o + size_t(uintptr_t(f))) = v; }
static void jni_CallVoidMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a);  }
static void jni_CallVoidMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a);  }
static void jni_CallStaticVoidMethod(void*, O* o, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); [[maybe_unused]] JV r = jni_run(m, o, a);  }
static void jni_CallStaticVoidMethodA(void*, O* o, const MI* m, const JV* a) { JniTurn t; [[maybe_unused]] JV r = jni_run(m, o, a);  }
static O* jni_NewBooleanArray(void*, int32_t n) { JniTurn t; return new_array(kinfo[ID_P_Z].arr, n, sizeof(uint8_t)); }
static uint8_t* jni_GetBooleanArrayElements(void*, O* a, uint8_t* copy) { if (copy) *copy = 0; return ad<uint8_t>(a); }
static void jni_ReleaseBooleanArrayElements(void*, O*, uint8_t*, int32_t) {}
static void jni_GetBooleanArrayRegion(void*, O* a, int32_t i, int32_t n, uint8_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(d, ad<uint8_t>(a) + i, size_t(n) * sizeof(uint8_t)); }
static void jni_SetBooleanArrayRegion(void*, O* a, int32_t i, int32_t n, const uint8_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(ad<uint8_t>(a) + i, d, size_t(n) * sizeof(uint8_t)); }
static O* jni_NewByteArray(void*, int32_t n) { JniTurn t; return new_array(kinfo[ID_P_B].arr, n, sizeof(int8_t)); }
static int8_t* jni_GetByteArrayElements(void*, O* a, uint8_t* copy) { if (copy) *copy = 0; return ad<int8_t>(a); }
static void jni_ReleaseByteArrayElements(void*, O*, int8_t*, int32_t) {}
static void jni_GetByteArrayRegion(void*, O* a, int32_t i, int32_t n, int8_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(d, ad<int8_t>(a) + i, size_t(n) * sizeof(int8_t)); }
static void jni_SetByteArrayRegion(void*, O* a, int32_t i, int32_t n, const int8_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(ad<int8_t>(a) + i, d, size_t(n) * sizeof(int8_t)); }
static O* jni_NewCharArray(void*, int32_t n) { JniTurn t; return new_array(kinfo[ID_P_C].arr, n, sizeof(char16_t)); }
static char16_t* jni_GetCharArrayElements(void*, O* a, uint8_t* copy) { if (copy) *copy = 0; return ad<char16_t>(a); }
static void jni_ReleaseCharArrayElements(void*, O*, char16_t*, int32_t) {}
static void jni_GetCharArrayRegion(void*, O* a, int32_t i, int32_t n, char16_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(d, ad<char16_t>(a) + i, size_t(n) * sizeof(char16_t)); }
static void jni_SetCharArrayRegion(void*, O* a, int32_t i, int32_t n, const char16_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(ad<char16_t>(a) + i, d, size_t(n) * sizeof(char16_t)); }
static O* jni_NewShortArray(void*, int32_t n) { JniTurn t; return new_array(kinfo[ID_P_S].arr, n, sizeof(int16_t)); }
static int16_t* jni_GetShortArrayElements(void*, O* a, uint8_t* copy) { if (copy) *copy = 0; return ad<int16_t>(a); }
static void jni_ReleaseShortArrayElements(void*, O*, int16_t*, int32_t) {}
static void jni_GetShortArrayRegion(void*, O* a, int32_t i, int32_t n, int16_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(d, ad<int16_t>(a) + i, size_t(n) * sizeof(int16_t)); }
static void jni_SetShortArrayRegion(void*, O* a, int32_t i, int32_t n, const int16_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(ad<int16_t>(a) + i, d, size_t(n) * sizeof(int16_t)); }
static O* jni_NewIntArray(void*, int32_t n) { JniTurn t; return new_array(kinfo[ID_P_I].arr, n, sizeof(int32_t)); }
static int32_t* jni_GetIntArrayElements(void*, O* a, uint8_t* copy) { if (copy) *copy = 0; return ad<int32_t>(a); }
static void jni_ReleaseIntArrayElements(void*, O*, int32_t*, int32_t) {}
static void jni_GetIntArrayRegion(void*, O* a, int32_t i, int32_t n, int32_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(d, ad<int32_t>(a) + i, size_t(n) * sizeof(int32_t)); }
static void jni_SetIntArrayRegion(void*, O* a, int32_t i, int32_t n, const int32_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(ad<int32_t>(a) + i, d, size_t(n) * sizeof(int32_t)); }
static O* jni_NewLongArray(void*, int32_t n) { JniTurn t; return new_array(kinfo[ID_P_J].arr, n, sizeof(int64_t)); }
static int64_t* jni_GetLongArrayElements(void*, O* a, uint8_t* copy) { if (copy) *copy = 0; return ad<int64_t>(a); }
static void jni_ReleaseLongArrayElements(void*, O*, int64_t*, int32_t) {}
static void jni_GetLongArrayRegion(void*, O* a, int32_t i, int32_t n, int64_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(d, ad<int64_t>(a) + i, size_t(n) * sizeof(int64_t)); }
static void jni_SetLongArrayRegion(void*, O* a, int32_t i, int32_t n, const int64_t* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(ad<int64_t>(a) + i, d, size_t(n) * sizeof(int64_t)); }
static O* jni_NewFloatArray(void*, int32_t n) { JniTurn t; return new_array(kinfo[ID_P_F].arr, n, sizeof(float)); }
static float* jni_GetFloatArrayElements(void*, O* a, uint8_t* copy) { if (copy) *copy = 0; return ad<float>(a); }
static void jni_ReleaseFloatArrayElements(void*, O*, float*, int32_t) {}
static void jni_GetFloatArrayRegion(void*, O* a, int32_t i, int32_t n, float* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(d, ad<float>(a) + i, size_t(n) * sizeof(float)); }
static void jni_SetFloatArrayRegion(void*, O* a, int32_t i, int32_t n, const float* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(ad<float>(a) + i, d, size_t(n) * sizeof(float)); }
static O* jni_NewDoubleArray(void*, int32_t n) { JniTurn t; return new_array(kinfo[ID_P_D].arr, n, sizeof(double)); }
static double* jni_GetDoubleArrayElements(void*, O* a, uint8_t* copy) { if (copy) *copy = 0; return ad<double>(a); }
static void jni_ReleaseDoubleArrayElements(void*, O*, double*, int32_t) {}
static void jni_GetDoubleArrayRegion(void*, O* a, int32_t i, int32_t n, double* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(d, ad<double>(a) + i, size_t(n) * sizeof(double)); }
static void jni_SetDoubleArrayRegion(void*, O* a, int32_t i, int32_t n, const double* d) { if (i < 0 || n < 0 || i + n > ((A*)a)->n) return jni_throw(AIOOBE, "region"); memcpy(ad<double>(a) + i, d, size_t(n) * sizeof(double)); }
static O* jni_NewObject(void*, O* c, const MI* m, ...) { JniTurn t; JV a[24]; va_list ap; va_start(ap, m); jni_args(m, ap, a); va_end(ap); O* o = mk_obj(kinfo[jclass_id(c)].size, jclass_id(c)); jni_run(m, o, a); return o; }
static int32_t jni_GetVersion(void*) { return 0x00150000; }
static int32_t jni_Throw(void*, O* o) { jni_pending = o; return 0; }
static int32_t jni_ThrowNew(void*, O* c, const char* m) {
    JniTurn t;
    const MI* k = method_named(jclass_id(c), "<init>", "Ljava/lang/String;");
    if (!k || k->cls != jclass_id(c)) { jni_throw(ULE, (std::string(kinfo[jclass_id(c)].name) + ": " + (m ? m : "")).c_str()); return 0; }
    O* o = mk_obj(kinfo[jclass_id(c)].size, jclass_id(c));
    JV a; a.l = m ? jstr(m) : nullptr;
    jni_run(k, o, &a);
    if (!jni_pending) jni_pending = o;
    return 0;
}
static O* jni_ExceptionOccurred(void*) { return jni_pending; }
static uint8_t jni_ExceptionCheck(void*) { return jni_pending != nullptr; }
static void jni_ExceptionClear(void*) { jni_pending = nullptr; }
static void jni_ExceptionDescribe(void*) { JniTurn t; if (jni_pending) { std::string s = utf8(strof(jni_pending)) + "\n"; writer(2).put(s.data(), s.size()); } }
static void jni_FatalError(void*, const char* m) { writer(1).flush(); writer(2).put(m, strlen(m)), writer(2).put("\n", 1); abort(); }
static int32_t jni_zero() { return 0; }
static int32_t jni_frame(void*, int32_t) { return 0; }
static int32_t jni_lock(void*, O*) { return 0; }
static O* jni_PopLocalFrame(void*, O* o) { return o; }
static O* jni_NewGlobalRef(void*, O* o) {
    if (!o) return nullptr;
    JniTurn t;
    for (size_t i = 0; i < jni_ref_n; ++i) if (!jni_refs[i]) { jni_refs[i] = o; return o; }
    if (jni_ref_n == jni_ref_cap) jni_ref_cap = jni_ref_cap ? jni_ref_cap * 2 : 256, jni_refs = (O**)realloc(jni_refs, jni_ref_cap * 8);
    return jni_refs[jni_ref_n++] = o;
}
static void jni_DeleteGlobalRef(void*, O* o) { JniTurn t; for (size_t i = 0; o && i < jni_ref_n; ++i) if (jni_refs[i] == o) { jni_refs[i] = nullptr; return; } }
static void jni_DeleteLocalRef(void*, O*) {}
static uint8_t jni_IsSameObject(void*, O* a, O* b) { return a == b; }
static O* jni_NewLocalRef(void*, O* o) { return o; }
static O* jni_AllocObject(void*, O* c) { JniTurn t; return mk_obj(kinfo[jclass_id(c)].size, jclass_id(c)); }
static O* jni_GetObjectClass(void*, O* o) { return class_obj(o->id); }
static O* jni_GetSuperclass(void*, O* c) { const int s = kinfo[jclass_id(c)].super; return s ? class_obj(s) : nullptr; }
static uint8_t jni_IsInstanceOf(void*, O* o, O* c) { return !o || is_kind(o, jclass_id(c)); }
static O* jni_NewString(void*, const char16_t* s, int32_t n) { JniTurn t; O* a = newarr<char16_t>(ID_A_PC, n); memcpy(ad<char16_t>(a), s, size_t(n) * 2); return str_of(a); }
static int32_t jni_GetStringLength(void*, O* s) { return slen(s); }
static const char16_t* jni_GetStringChars(void*, O* s, uint8_t* copy) { if (copy) *copy = 0; return chars(s); }
static void jni_ReleaseStringChars(void*, O*, const char16_t*) {}
static O* jni_NewStringUTF(void*, const char* s) { JniTurn t; return s ? jstr(s) : nullptr; }
static int32_t jni_GetStringUTFLength(void*, O* s) { return int32_t(utf8(s).size()); }
static const char* jni_GetStringUTFChars(void*, O* s, uint8_t* copy) { if (copy) *copy = 1; std::string u = utf8(s); char* p = (char*)malloc(u.size() + 1); memcpy(p, u.c_str(), u.size() + 1); return p; }
static void jni_ReleaseStringUTFChars(void*, O*, const char* p) { free((void*)p); }
static int32_t jni_GetArrayLength(void*, O* a) { return ((A*)a)->n; }
static O* jni_NewObjectArray(void*, int32_t n, O* c, O* v) { JniTurn t; const int a = kinfo[jclass_id(c)].arr; O* o = new_array(a ? a : int(ID_A_java_lang_Object), n, sizeof(O*)); for (int i = 0; i < n; ++i) ad<O*>(o)[i] = v; return o; }
static O* jni_GetObjectArrayElement(void*, O* a, int32_t i) { if (unsigned(i) >= unsigned(((A*)a)->n)) { jni_throw(AIOOBE, "element"); return nullptr; } return ad<O*>(a)[i]; }
static void jni_SetObjectArrayElement(void*, O* a, int32_t i, O* v) { if (unsigned(i) >= unsigned(((A*)a)->n)) return jni_throw(AIOOBE, "element"); ad<O*>(a)[i] = v; }
static void* jni_GetPrimitiveArrayCritical(void*, O* a, uint8_t* copy) { if (copy) *copy = 0; return ad<char>(a); }
static void jni_ReleasePrimitiveArrayCritical(void*, O*, void*, int32_t) {}
static void jni_GetStringRegion(void*, O* s, int32_t i, int32_t n, char16_t* d) { memcpy(d, chars(s) + i, size_t(n) * 2); }
static void* jni_GetDirectBufferAddress(void*, O* b) { const FI* f = b ? field_named(b->id, "address") : nullptr; return f ? *(void**)((char*)b + f->off) : nullptr; }
static int64_t jni_GetDirectBufferCapacity(void*, O* b) { const FI* f = field_named(b->id, "capacity"); return f ? *(int32_t*)((char*)b + f->off) : -1; }
static void* jni_vm_table[8]; static void* jni_vm = jni_vm_table;
static int32_t jni_GetJavaVM(void*, void** v) { *v = &jni_vm; return 0; }
static void jni_missing() { const char m[] = "a native library uses a function of the JNI that is not here\n"; (void)!write(2, m, sizeof m - 1); abort(); }
static void* jni_table[236]; static void* jni_env = jni_table;
static int32_t vm_GetEnv(void*, void** e, int32_t) { *e = &jni_env; return 0; }
static void jni_start() {
    for (void*& p : jni_table) p = (void*)jni_missing;
    jni_table[4] = (void*)jni_GetVersion;
    jni_table[6] = (void*)jni_FindClass;
    jni_table[10] = (void*)jni_GetSuperclass;
    jni_table[13] = (void*)jni_Throw;
    jni_table[14] = (void*)jni_ThrowNew;
    jni_table[15] = (void*)jni_ExceptionOccurred;
    jni_table[16] = (void*)jni_ExceptionDescribe;
    jni_table[17] = (void*)jni_ExceptionClear;
    jni_table[18] = (void*)jni_FatalError;
    jni_table[19] = (void*)jni_frame;
    jni_table[20] = (void*)jni_PopLocalFrame;
    jni_table[21] = (void*)jni_NewGlobalRef;
    jni_table[22] = (void*)jni_DeleteGlobalRef;
    jni_table[23] = (void*)jni_DeleteLocalRef;
    jni_table[24] = (void*)jni_IsSameObject;
    jni_table[25] = (void*)jni_NewLocalRef;
    jni_table[26] = (void*)jni_frame;
    jni_table[27] = (void*)jni_AllocObject;
    jni_table[28] = (void*)jni_NewObject;
    jni_table[31] = (void*)jni_GetObjectClass;
    jni_table[32] = (void*)jni_IsInstanceOf;
    jni_table[33] = (void*)jni_GetMethodID;
    jni_table[34] = (void*)jni_CallObjectMethod;
    jni_table[36] = (void*)jni_CallObjectMethodA;
    jni_table[37] = (void*)jni_CallBooleanMethod;
    jni_table[39] = (void*)jni_CallBooleanMethodA;
    jni_table[40] = (void*)jni_CallByteMethod;
    jni_table[42] = (void*)jni_CallByteMethodA;
    jni_table[43] = (void*)jni_CallCharMethod;
    jni_table[45] = (void*)jni_CallCharMethodA;
    jni_table[46] = (void*)jni_CallShortMethod;
    jni_table[48] = (void*)jni_CallShortMethodA;
    jni_table[49] = (void*)jni_CallIntMethod;
    jni_table[51] = (void*)jni_CallIntMethodA;
    jni_table[52] = (void*)jni_CallLongMethod;
    jni_table[54] = (void*)jni_CallLongMethodA;
    jni_table[55] = (void*)jni_CallFloatMethod;
    jni_table[57] = (void*)jni_CallFloatMethodA;
    jni_table[58] = (void*)jni_CallDoubleMethod;
    jni_table[60] = (void*)jni_CallDoubleMethodA;
    jni_table[61] = (void*)jni_CallVoidMethod;
    jni_table[63] = (void*)jni_CallVoidMethodA;
    jni_table[94] = (void*)jni_GetFieldID;
    jni_table[95] = (void*)jni_GetObjectField;
    jni_table[96] = (void*)jni_GetBooleanField;
    jni_table[97] = (void*)jni_GetByteField;
    jni_table[98] = (void*)jni_GetCharField;
    jni_table[99] = (void*)jni_GetShortField;
    jni_table[100] = (void*)jni_GetIntField;
    jni_table[101] = (void*)jni_GetLongField;
    jni_table[102] = (void*)jni_GetFloatField;
    jni_table[103] = (void*)jni_GetDoubleField;
    jni_table[104] = (void*)jni_SetObjectField;
    jni_table[105] = (void*)jni_SetBooleanField;
    jni_table[106] = (void*)jni_SetByteField;
    jni_table[107] = (void*)jni_SetCharField;
    jni_table[108] = (void*)jni_SetShortField;
    jni_table[109] = (void*)jni_SetIntField;
    jni_table[110] = (void*)jni_SetLongField;
    jni_table[111] = (void*)jni_SetFloatField;
    jni_table[112] = (void*)jni_SetDoubleField;
    jni_table[113] = (void*)jni_GetMethodID;
    jni_table[114] = (void*)jni_CallStaticObjectMethod;
    jni_table[116] = (void*)jni_CallStaticObjectMethodA;
    jni_table[117] = (void*)jni_CallStaticBooleanMethod;
    jni_table[119] = (void*)jni_CallStaticBooleanMethodA;
    jni_table[120] = (void*)jni_CallStaticByteMethod;
    jni_table[122] = (void*)jni_CallStaticByteMethodA;
    jni_table[123] = (void*)jni_CallStaticCharMethod;
    jni_table[125] = (void*)jni_CallStaticCharMethodA;
    jni_table[126] = (void*)jni_CallStaticShortMethod;
    jni_table[128] = (void*)jni_CallStaticShortMethodA;
    jni_table[129] = (void*)jni_CallStaticIntMethod;
    jni_table[131] = (void*)jni_CallStaticIntMethodA;
    jni_table[132] = (void*)jni_CallStaticLongMethod;
    jni_table[134] = (void*)jni_CallStaticLongMethodA;
    jni_table[135] = (void*)jni_CallStaticFloatMethod;
    jni_table[137] = (void*)jni_CallStaticFloatMethodA;
    jni_table[138] = (void*)jni_CallStaticDoubleMethod;
    jni_table[140] = (void*)jni_CallStaticDoubleMethodA;
    jni_table[141] = (void*)jni_CallStaticVoidMethod;
    jni_table[143] = (void*)jni_CallStaticVoidMethodA;
    jni_table[163] = (void*)jni_NewString;
    jni_table[164] = (void*)jni_GetStringLength;
    jni_table[165] = (void*)jni_GetStringChars;
    jni_table[166] = (void*)jni_ReleaseStringChars;
    jni_table[167] = (void*)jni_NewStringUTF;
    jni_table[168] = (void*)jni_GetStringUTFLength;
    jni_table[169] = (void*)jni_GetStringUTFChars;
    jni_table[170] = (void*)jni_ReleaseStringUTFChars;
    jni_table[171] = (void*)jni_GetArrayLength;
    jni_table[172] = (void*)jni_NewObjectArray;
    jni_table[173] = (void*)jni_GetObjectArrayElement;
    jni_table[174] = (void*)jni_SetObjectArrayElement;
    jni_table[175] = (void*)jni_NewBooleanArray;
    jni_table[176] = (void*)jni_NewByteArray;
    jni_table[177] = (void*)jni_NewCharArray;
    jni_table[178] = (void*)jni_NewShortArray;
    jni_table[179] = (void*)jni_NewIntArray;
    jni_table[180] = (void*)jni_NewLongArray;
    jni_table[181] = (void*)jni_NewFloatArray;
    jni_table[182] = (void*)jni_NewDoubleArray;
    jni_table[183] = (void*)jni_GetBooleanArrayElements;
    jni_table[184] = (void*)jni_GetByteArrayElements;
    jni_table[185] = (void*)jni_GetCharArrayElements;
    jni_table[186] = (void*)jni_GetShortArrayElements;
    jni_table[187] = (void*)jni_GetIntArrayElements;
    jni_table[188] = (void*)jni_GetLongArrayElements;
    jni_table[189] = (void*)jni_GetFloatArrayElements;
    jni_table[190] = (void*)jni_GetDoubleArrayElements;
    jni_table[191] = (void*)jni_ReleaseBooleanArrayElements;
    jni_table[192] = (void*)jni_ReleaseByteArrayElements;
    jni_table[193] = (void*)jni_ReleaseCharArrayElements;
    jni_table[194] = (void*)jni_ReleaseShortArrayElements;
    jni_table[195] = (void*)jni_ReleaseIntArrayElements;
    jni_table[196] = (void*)jni_ReleaseLongArrayElements;
    jni_table[197] = (void*)jni_ReleaseFloatArrayElements;
    jni_table[198] = (void*)jni_ReleaseDoubleArrayElements;
    jni_table[199] = (void*)jni_GetBooleanArrayRegion;
    jni_table[200] = (void*)jni_GetByteArrayRegion;
    jni_table[201] = (void*)jni_GetCharArrayRegion;
    jni_table[202] = (void*)jni_GetShortArrayRegion;
    jni_table[203] = (void*)jni_GetIntArrayRegion;
    jni_table[204] = (void*)jni_GetLongArrayRegion;
    jni_table[205] = (void*)jni_GetFloatArrayRegion;
    jni_table[206] = (void*)jni_GetDoubleArrayRegion;
    jni_table[207] = (void*)jni_SetBooleanArrayRegion;
    jni_table[208] = (void*)jni_SetByteArrayRegion;
    jni_table[209] = (void*)jni_SetCharArrayRegion;
    jni_table[210] = (void*)jni_SetShortArrayRegion;
    jni_table[211] = (void*)jni_SetIntArrayRegion;
    jni_table[212] = (void*)jni_SetLongArrayRegion;
    jni_table[213] = (void*)jni_SetFloatArrayRegion;
    jni_table[214] = (void*)jni_SetDoubleArrayRegion;
    jni_table[217] = (void*)jni_lock;
    jni_table[218] = (void*)jni_lock;
    jni_table[219] = (void*)jni_GetJavaVM;
    jni_table[220] = (void*)jni_GetStringRegion;
    jni_table[222] = (void*)jni_GetPrimitiveArrayCritical;
    jni_table[223] = (void*)jni_ReleasePrimitiveArrayCritical;
    jni_table[224] = (void*)jni_GetStringChars;
    jni_table[225] = (void*)jni_ReleaseStringChars;
    jni_table[226] = (void*)jni_NewGlobalRef;
    jni_table[227] = (void*)jni_DeleteGlobalRef;
    jni_table[228] = (void*)jni_ExceptionCheck;
    jni_table[230] = (void*)jni_GetDirectBufferAddress;
    jni_table[231] = (void*)jni_GetDirectBufferCapacity;
    for (void*& p : jni_vm_table) p = (void*)jni_zero;
    jni_vm_table[6] = (void*)vm_GetEnv, jni_vm_table[4] = jni_vm_table[7] = (void*)vm_GetEnv;
}
static inline void jni_check() { if (jni_pending) [[unlikely]] { O* o = jni_pending; jni_pending = nullptr; throw Ex(o); } }
#IF wasm#
static int64_t N_java_lang_foreign_Linker_open0(O*) { return 0; }
static int64_t N_java_lang_foreign_Linker_find0(int64_t, O*) { return 0; }
static int64_t N_java_lang_foreign_Linker_call0(int64_t, O*, O*, int32_t) { return 0; }
static O* N_java_lang_System_open1(O*) { if (!jni_table[6]) jni_start(); return nullptr; }  // (they are in the program)
#ELSE#
static int64_t N_java_lang_foreign_Linker_open0(O* n) { return int64_t(uintptr_t(dlopen(utf8(n).c_str(), 2))); }
static int64_t N_java_lang_foreign_Linker_find0(int64_t l, O* n) { return int64_t(uintptr_t(dlsym((void*)l, utf8(n).c_str()))); }
static int64_t N_java_lang_foreign_Linker_call0(int64_t f, O* in, O* fl, int32_t kind) {
    const int64_t* a = ad<int64_t>(in); const double* d = ad<double>(fl);
    if (kind == 'D') return __builtin_bit_cast(int64_t, ((double (*)(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, double, double, double, double, double, double, double, double))f)(a[0], a[1], a[2], a[3], a[4], a[5], d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]));
    if (kind == 'F') return __builtin_bit_cast(int32_t, ((float (*)(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, double, double, double, double, double, double, double, double))f)(a[0], a[1], a[2], a[3], a[4], a[5], d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]));
    return ((int64_t (*)(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, double, double, double, double, double, double, double, double))f)(a[0], a[1], a[2], a[3], a[4], a[5], d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);
}
static O* N_java_lang_System_open1(O* path) {
    const std::string p = utf8(nn(path));
    void* h = dlopen(p.c_str(), 0x102);
    if (!h && NATIVES_LINKED) { if (!jni_table[6]) jni_start(); return nullptr; }  // it is in the program, see FTLC_JAVA_NATIVE
    if (!h) { const char* e = dlerror(); return jstr(e ? e : "cannot be loaded"); }
    for (int i = 0; i < jni_lib_n; ++i) if (jni_libs[i] == h) return nullptr;
    if (jni_lib_n < 64) jni_libs[jni_lib_n++] = h;
    if (!jni_table[6]) jni_start();
    if (void* f = dlsym(h, "JNI_OnLoad")) ((int32_t (*)(void*, void*))f)(&jni_vm, nullptr), jni_check();
    return nullptr;
}

#END#
#ENDJNI#
// ---- reflection, of what the project names
static int32_t N_java_lang_Class_named0(O* n) { return class_named(utf8(nn(n))); }
static int32_t N_java_lang_Class_method0(int32_t id, O* n, O* params) { const MI* m = method_named(id, utf8(nn(n)).c_str(), utf8(params)); return m ? int32_t(m - method_table) : -1; }
static O* N_java_lang_Class_methodParams0(int32_t k) { return jstr(method_table[k].params); }
static int32_t N_java_lang_Class_methodKind0(int32_t k) { return method_table[k].ret | (method_table[k].stat ? 256 : 0); }
static O* N_java_lang_Class_methodName0(int32_t k) { return jstr(method_table[k].name); }
static int32_t N_java_lang_Class_methodClass0(int32_t k) { return method_table[k].cls; }
static O* N_java_lang_Class_make0(int32_t id) { if (kinfo[id].flags & 7) throw_new(UOE, kinfo[id].name); return mk_obj(kinfo[id].size, id); }
static O* N_java_lang_Class_call0(int32_t k, O* o, O* prims, O* refs) {
    const MI& m = method_table[k];
    JV a[24];
    for (int i = 0; i < len(refs); ++i) if (ad<O*>(refs)[i]) a[i].j = 0, a[i].l = ad<O*>(refs)[i]; else a[i].j = ad<int64_t>(prims)[i];
    Ref self = o, kept = prims;  // (the arguments are in refs)
    Ref kept_refs = refs;
    JV r{};
    m.call(o, a, &r);
#IF open#
    rt_check();
#END#
    (void)self, (void)kept, (void)kept_refs;
    if (m.ret == 'L') return r.l;
    if (m.ret != 'V') ad<int64_t>(prims)[len(refs)] = r.j;
    return nullptr;
}
static int64_t N_java_lang_Class_field0(int32_t id, O* n) { const FI* f = field_named(id, utf8(nn(n)).c_str()); return f ? f->off | int64_t(f->kind) << 32 : -1; }
static O* N_java_lang_Class_resource0(O* n) {
    const std::string s = utf8(nn(n));
    for (const RI* r = resource_table; r->name; ++r) if (s == r->name) { O* a = newarr<int8_t>(ID_A_PB, r->size); memcpy(ad<int8_t>(a), r->data, size_t(r->size)); return a; }
    return nullptr;
}

static bool N_java_lang_Class_sub0(int32_t a, int32_t b) {  // (is_kind knows of those that there are objects of)
    for (int k = a; k; k = kinfo[k].super) if (k == b) return true;
    O o{a, 0};
    return is_kind(&o, b);
}
static O* N_java_lang_System_cpu() { return jstr(java_cpu); }

#IF wasm#
static O* N_java_lang_System_programDirectory() { return jstr("/"); }
#ELSE#
static O* N_java_lang_System_programDirectory() { char b[4096]; const ssize_t n = readlink("/proc/self/exe", b, sizeof b - 1); std::string s(b, n > 0 ? size_t(n) : 0); return jstr(s.substr(0, s.rfind('/')).c_str()); }
#END#

static int32_t N_java_lang_Class_methods0() { int n = 0; while (method_table[n].name) ++n; return n; }

// ---- files and processes
static O* N_java_lang_System_directory() { char b[4096]; return jstr(getcwd(b, sizeof b) ? b : "/"); }
static std::string zone_name_() {
    if (const char* z = getenv("TZ"); z && *z && *z != ':') return z;
    char b[512];
    const ssize_t n = readlink("/etc/localtime", b, sizeof b - 1);
    const std::string s(b, n > 0 ? size_t(n) : 0);
    const size_t at = s.find("zoneinfo/");
    return at == std::string::npos ? "UTC" : s.substr(at + 9);
}
static const std::string& zone_name() { static const std::string z = zone_name_(); return z; }  // (TZ is changed below)
static O* N_java_util_TimeZone_name0() { return jstr(zone_name().c_str()); }
static int32_t N_java_util_TimeZone_offset0(O* zone, int64_t second) {
    static std::string now;
    zone_name();
    if (const std::string z = utf8(zone); z != now) now = z, setenv("TZ", z.c_str(), 1), tzset();
    const time_t t = time_t(second);
    tm l;
    localtime_r(&t, &l);
    return int32_t(l.tm_gmtoff);
}
static bool N_java_io_File_stat0(O* p, O* to) { struct stat t; if (stat(utf8(p).c_str(), &t) != 0) return false; int64_t* a = ad<int64_t>(to); a[0] = t.st_mode, a[1] = t.st_size, a[2] = int64_t(t.st_mtime) * 1000; return true; }
static O* N_java_io_File_list0(O* p) {
    DIR* d = opendir(utf8(p).c_str());
    if (!d) return nullptr;
    std::string all; int n = 0;
    while (dirent* e = readdir(d)) if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) all.append(e->d_name, strlen(e->d_name) + 1), ++n;
    closedir(d);
    O* a = newarr<O*>(ID_A_java_lang_String, n);
    const char* q = all.data();
    for (int i = 0; i < n; ++i) { O* s = jstr(q); ad<O*>(a)[i] = s; q += strlen(q) + 1; }
    return a;
}
static bool N_java_io_File_change0(int32_t what, O* a, O* b) {
    const std::string p = utf8(a);
    switch (what) {
        case 0: return unlink(p.c_str()) == 0 || rmdir(p.c_str()) == 0;
        case 1: return mkdir(p.c_str(), 0777) == 0;
        case 2: return rename(p.c_str(), utf8(b).c_str()) == 0;
        default: return access(p.c_str(), what == 5 ? 4 : what == 6 ? 2 : 1) == 0;
    }
}
#IF wasm#
static int32_t N_java_lang_ProcessBuilder_start0(O*, O*, O*, O*, bool) { return -1; }
static int32_t N_java_lang_ProcessBuilder_wait0(int32_t, bool) { return 255; }
static void N_java_lang_ProcessBuilder_kill0(int32_t) {}
static int32_t N_java_lang_ProcessBuilder_pid0() { return 1; }
#ELSE#
static int32_t N_java_lang_ProcessBuilder_start0(O* c, O* dir, O* out, O* err, bool merge) {
    writer(1).flush();
    std::string w, d = dir ? utf8(dir) : "", o = out ? utf8(out) : "", e = err ? utf8(err) : "";
    for (int i = 0; i < len(c); ++i) { const std::string s = utf8(nn(ad<O*>(c)[i])); w.append(s.c_str(), s.size() + 1); }
    char* argv[256]; int n = 0;
    for (size_t i = 0; i < w.size() && n < 255; i += strlen(w.data() + i) + 1) argv[n++] = w.data() + i;
    argv[n] = nullptr;
    const pid_t pid = fork();
    if (pid) return pid;
    if (!d.empty() && chdir(d.c_str()) != 0) _exit(127);
    if (!o.empty()) { const int f = open(o.c_str(), 01101, 0666); if (f < 0) _exit(127); dup2(f, 1); }
    if (merge) dup2(1, 2);
    else if (!e.empty()) { const int f = open(e.c_str(), 01101, 0666); if (f < 0) _exit(127); dup2(f, 2); }
    execvp(argv[0], argv);
    _exit(127);
}
static int32_t N_java_lang_ProcessBuilder_wait0(int32_t pid, bool now) { int s = 0; const pid_t r = waitpid(pid, &s, now ? 1 : 0); return r == 0 ? -1 : r < 0 ? 255 : (s & 0x7f) ? 128 + (s & 0x7f) : (s >> 8) & 255; }
static void N_java_lang_ProcessBuilder_kill0(int32_t pid) { kill(pid, 15); }
static int32_t N_java_lang_ProcessBuilder_pid0() { return getpid(); }
#END#

// ---- threads and references
static void clear_references() {
    size_t k = 0;
    for (size_t i = 0; i < weak_n; ++i) {
        auto* r = (C_java_lang_ref_Reference*)weak_list[i];
        O* o = r->f_referent;
        const size_t at = size_t((char*)o - heap_lo);
        if (!o || at >= blocks_used * block_size || marked(at >> 4)) continue;
        r->f_referent = nullptr;
        if (r->f_queue) r->f_next = weak_pending, weak_pending = (O*)r, ++k;
    }
}
static O* N_java_lang_ref_Reference_pending() { O* o = weak_pending; weak_pending = nullptr; return o; }
struct Start { O* java; };
static void thread_list(Thr* t, bool add) { if (add) t->next = threads, threads = t; else for (Thr** p = &threads; *p; p = &(*p)->next) if (*p == t) { *p = t->next; break; } }
static int live_threads;  // that keep the program running
#IF wasm#
__attribute__((export_name("java_thread"), used)) void java_thread(Thr* t) {
    me = cur = t;
    Ref self = t->java;
    try { M_java_lang_Thread_entry(self); } catch (Ex&) {}
    thread_list(t, false);
}
__attribute__((export_name("java_current"), used)) Thr* java_current() { return cur; }
static void N_java_lang_Thread_start0(O* self) {
    Thr* t = new Thr;
    t->java = self;
    ((C_java_lang_Thread*)self)->f_handle = int64_t(uintptr_t(t));
    thread_list(t, true);
    constexpr size_t size = size_t(1) << 20;
    char* stack = (char*)malloc(size);
    if (!stack) throw_new(OOM, "unable to create native thread");
    t->base = t->low = (char*)((uintptr_t(stack) + size) & ~uintptr_t(15));
    page_start(t, t->base);
}
#ELSE#
static void* thread_main(void* p) {
    Thr* t = (Thr*)p;
    me = t, t->base = (char*)__builtin_frame_address(0);
    take_turn();
    t->away = false;
    try { M_java_lang_Thread_entry(t->java); } catch (Ex&) {}
    thread_list(t, false);
    give_turn();
    return nullptr;
}
static void N_java_lang_Thread_start0(O* self) {
    Thr* t = new Thr;
    pthread_cond_init(&t->cv, nullptr);
    t->java = self, t->away = true;
    ((C_java_lang_Thread*)self)->f_handle = int64_t(uintptr_t(t));
    thread_list(t, true);
    pthread_attr_t a;
    pthread_attr_init(&a), pthread_attr_setdetachstate(&a, 1), pthread_attr_setstacksize(&a, size_t(8) << 20);
    pthread_t h;
    if (pthread_create(&h, &a, thread_main, t) != 0) { thread_list(t, false); throw_new(OOM, "unable to create native thread"); }
}
#END#
static O* N_java_lang_Thread_current0() { return cur->java; }
static void N_java_lang_Thread_main0(O* self) { main_thr.java = self, ((C_java_lang_Thread*)self)->f_handle = int64_t(uintptr_t(&main_thr)); }
static bool N_java_lang_Thread_interrupted0(bool clear) { const bool r = cur->interrupted; if (clear) cur->interrupted = false; return r; }
static void N_java_lang_Thread_interrupt0(int64_t h) { Thr* t = (Thr*)h; t->interrupted = true, wake(t); }
static void N_java_lang_Thread_yield0() { yield_turn(); }
static void N_java_lang_Thread_exits(int32_t n) { live_threads += n; }
static int32_t N_java_lang_Thread_running() { return live_threads; }
static void N_java_lang_System_sleep0(int64_t ns) { Thr* t = cur; for (const int64_t end = now_ns() + ns; !t->interrupted;) { const int64_t left = end - now_ns(); if (left <= 0) return; block(left); } }
static void N_java_util_concurrent_locks_LockSupport_park0(int64_t ns) { Thr* t = cur; if (!t->permit && !t->interrupted) block(ns); t->permit = false; }
static void N_java_util_concurrent_locks_LockSupport_unpark0(int64_t h) { Thr* t = (Thr*)h; t->permit = true, wake(t); }
static void N_java_lang_Object_notify(O* o) { monitor_notify(o, false); }
static void N_java_lang_Object_notifyAll(O* o) { monitor_notify(o, true); }
static bool N_java_lang_Object_wait0(O* o, int64_t ns) { return monitor_wait(o, ns); }
static bool N_java_lang_Thread_holdsLock(O* o) { Monitor* m = monitor_at(nn(o)); return m && m->owner == cur; }
static bool N_jdk_internal_misc_Unsafe_casInt(O*, O* o, int64_t at, int32_t a, int32_t b) { int32_t* p = (int32_t*)((char*)o + at); if (*p != a) return false; *p = b; return true; }
static bool N_jdk_internal_misc_Unsafe_casLong(O*, O* o, int64_t at, int64_t a, int64_t b) { int64_t* p = (int64_t*)((char*)o + at); if (*p != a) return false; *p = b; return true; }
static bool N_jdk_internal_misc_Unsafe_casRef(O*, O* o, int64_t at, O* a, O* b) { O** p = (O**)((char*)o + at); if (*p != a) return false; *p = b; return true; }
static int32_t N_jdk_internal_misc_Unsafe_refSize() { return int32_t(sizeof(O*)); }
static O* N_jdk_internal_misc_Unsafe_getRef(O*, O* o, int64_t at) { return *(O**)((char*)o + at); }
static void N_jdk_internal_misc_Unsafe_putRef(O*, O* o, int64_t at, O* v) { *(O**)((char*)o + at) = v; }
static int64_t N_jdk_internal_misc_Unsafe_allocateMemory(O*, int64_t n) { return int64_t(uintptr_t(calloc(1, size_t(n) + 16))); }
static void N_jdk_internal_misc_Unsafe_freeMemory(O*, int64_t p) { free((void*)p); }
static void N_jdk_internal_misc_Unsafe_copy0(O*, O* a, int64_t i, O* b, int64_t j, int64_t n) { memmove((char*)b + j, (char*)a + i, size_t(n)); }

// ---- start and end
static void rt_open();
static void rt_start(int, char**) {
#IF open#
    rt_open();
#END#
#IF wasm#
    main_thr.base = (char*)uintptr_t(0x10000 + (8 << 20));
    me = &main_thr;
    for (size_t n = size_t(768) << 20; !heap_lo && n > block_size * 64; n -= size_t(64) << 20)
        if (char* p = (char*)malloc(n)) heap_lo = (char*)((uintptr_t(p) + block_size - 1) & ~(block_size - 1)), blocks_max = n / block_size - 1;
    block_kind = (uint32_t*)calloc(blocks_max, 4), mark_bits = (uint8_t*)calloc(blocks_max, block_size / 128), block_new = (uint8_t*)calloc(blocks_max, 1);
    max_heap = blocks_max * block_size;
#ELSE#
    main_thr.base = (char*)__builtin_frame_address(0) + 4096;
    extern char** environ;
    if (uintptr_t top = uintptr_t(environ); uintptr_t(main_thr.base) > top && top > uintptr_t(__builtin_frame_address(0))) main_thr.base = (char*)top;
    me = &main_thr;
    pthread_cond_init(&main_thr.cv, nullptr), pthread_cond_init(&turn, nullptr), pthread_mutex_init(&gate, nullptr);
    for (size_t n = size_t(1) << 36; !heap_lo; n >>= 1) {
        void* p = mmap(nullptr, n, 3, 0x4022, -1, 0);
        if (p == (void*)-1) { if (n < block_size * 16) _exit(1); continue; }
        heap_lo = (char*)((uintptr_t(p) + block_size - 1) & ~(block_size - 1)), blocks_max = n / block_size - 1;
    }
    auto table = [](size_t n) { return mmap(nullptr, n, 3, 0x4022, -1, 0); };
    block_kind = (uint32_t*)table(blocks_max * 4), mark_bits = (uint8_t*)table(blocks_max * (block_size / 128)), block_new = (uint8_t*)table(blocks_max);
    max_heap = size_t(sysconf(85)) * size_t(sysconf(30)) / 2;
#END#
    if (const char* m = getenv("JAVA_MAX_HEAP_MB")) max_heap = size_t(atol(m)) << 20;
    next_gc = size_t(32) << 20;
    setlocale(0, "C.UTF-8");
}
static O* rt_args(int argc, char** argv) {
    O* a = newarr<O*>(ID_A_java_lang_String, argc > 0 ? argc - 1 : 0);
    for (int i = 1; i < argc; ++i) ad<O*>(a)[i - 1] = jstr(argv[i]);
    return a;
}
#IF wasm#
#ELSE#
static void rt_learn(const std::string& name) {  // for a virtual machine, which has it in the program the next time
    if (const char* e = getenv("FTLC_JAVA_LEARN")) if (const int f = open(e, 02101, 0600); f >= 0) { const std::string s = name + "\n"; (void)!write(f, s.data(), s.size()); close(f); }
}
#END#
static void N_java_lang_Class_learn0(O* s) {
    (void)s;
#IF wasm#
#ELSE#
    rt_learn(utf8(s));
#END#
}
#IF open#
// ---- modules: classes that were not there when the program was compiled. ftlc's java plugin makes a library of them for it.
static std::unordered_map<std::string, void*>& rt_names() { static std::unordered_map<std::string, void*> m; return m; }
static std::unordered_map<uint64_t, void*>& rt_impls() { static std::unordered_map<uint64_t, void*> m; return m; }
static std::string& rt_state() { static std::string s; return s; }
static struct { uint64_t key; void* p; } rt_cache[1024];
static void* rt_impl(int id, int k, const char* name) {
    const uint64_t key = uint64_t(unsigned(k)) << 32 | unsigned(id);
    auto& c = rt_cache[(uint64_t(unsigned(k)) * 31 + unsigned(id)) & 1023];
    if (c.key == key && c.p) return c.p;
    auto i = rt_impls().find(key);
    if (i == rt_impls().end()) throw_new(AME, (std::string(kinfo[id].name) + "." + name).c_str());
    c.key = key;
    return c.p = i->second;
}
static bool rt_is(int id, int type) { if (id == type) return true; for (const int* p = kinfo[id].above; p && *p; ++p) if (*p == type) return true; return false; }
static void* rt_find(const char* n) { auto i = rt_names().find(n); return i == rt_names().end() ? nullptr : i->second; }
static void rt_class(int id, const KI* k, void* store, void* values) { const int arr = kinfo[id].arr; kinfo[id] = *k, kinfo[id].store = (bool (*)(O*))store, kinfo[id].values = (O* (*)(int))values; if (!kinfo[id].arr) kinfo[id].arr = arr; if (id >= ids_end) ids_end = id + 1; }
static bool rt_fits(int id, O* v) { return kinfo[id].store(v); }
static void rt_array(int elem, int id) { kinfo[elem].arr = id; }
static void rt_add(int k, int id, void* p) { rt_impls()[uint64_t(unsigned(k)) << 32 | unsigned(id)] = p; }
static void rt_name(const char* n, void* p) { rt_names()[n] = p; }
static void rt_root(O** p) { if (more_root_n < 65536) more_roots[more_root_n++] = p; }
static void rt_field(const FI* f) { int n = 0; while (field_table[n].name) ++n; field_table[n] = *f; }
static void rt_method(const MI* m, void* call) {
    int n = 0;
    for (; method_table[n].name; ++n) if (method_table[n].cls == m->cls && strcmp(method_table[n].name, m->name) == 0 && strcmp(method_table[n].params, m->params) == 0) return;
    method_table[n] = *m, method_table[n].call = (void (*)(O*, const JV*, JV*))call;
}
static void rt_text(const char* s) { rt_state() += s; }
static void rt_init_begin(Init* i, int* mine) { while (i->by && i->by != cur) block(1000000); if (!i->by && !i->done) i->by = cur, *mine = 1; }
static void rt_init_end(Init* i) { i->done = true, i->by = nullptr; }
static void rt_exports();
extern const KI kinfo0[];
extern const FI field_table0[];
extern const MI method_table0[];
static void rt_open() {
    auto table = [](size_t n) { return mmap(nullptr, n, 3, 0x4022, -1, 0); };
    kinfo = (KI*)table(65536 * sizeof(KI)), memcpy(kinfo, kinfo0, size_t(ID_MAX) * sizeof(KI)), ids_end = ID_MAX;
    field_table = (FI*)table(1000000 * sizeof(FI)), method_table = (MI*)table(1000000 * sizeof(MI));
    for (int i = 0; field_table0[i].name; ++i) field_table[i] = field_table0[i];
    for (int i = 0; method_table0[i].name; ++i) method_table[i] = method_table0[i];
}
static std::string rt_option(const char* name) {  // -Dname=... of JAVA_OPTIONS
    const char* o = getenv("JAVA_OPTIONS");
    // One on each line, or with spaces between them
    std::string s = o ? o : "";
    const char end = s.find('\n') != std::string::npos ? '\n' : ' ';
    s = end + s;
    const std::string key = end + std::string("-D") + name + "=";
    const size_t i = s.find(key);
    return i == std::string::npos ? "" : s.substr(i + key.size(), s.find(end, i + key.size()) - i - key.size());
}
static std::string rt_class_path() { std::string p = rt_option("java.class.path"); if (const char* e = getenv("CLASSPATH"); p.empty() && e) p = e; return p.empty() ? "." : p; }
static const RI* rt_resource(const char* n) { for (const RI* r = resource_table; r->name; ++r) if (strcmp(r->name, n) == 0) return r; return nullptr; }
static int rt_load(const std::string& name, const std::string& where) {
    if (rt_names().empty()) rt_exports(), rt_state() = std::string(rt_resource("META-INF/ftlc/state")->data, size_t(rt_resource("META-INF/ftlc/state")->size));
    rt_learn(name);
    char dir[] = "/tmp/ftlc-java-XXXXXX";
    if (!mkdtemp(dir)) return 0;
    const std::string d = dir, in = d + "/module.javamodule", so = d + "/" + name + ".so", log = d + "/log";
    auto put = [](const std::string& file, const char* p, size_t n) { const int f = open(file.c_str(), 01101, 0700); if (f < 0) return false; while (n) { const ssize_t k = write(f, p, n); if (k <= 0) break; p += k, n -= size_t(k); } close(f); return n == 0; };
    std::string text = "L " + name + "\nP " + (where.empty() ? rt_class_path() : where + ":" + rt_class_path()) + "\n", files;
    // What the program has in itself for this: the library's classes and the compiler
    for (const RI* r = resource_table; r->name; ++r)
        if (strncmp(r->name, "META-INF/ftlc/path/", 19) == 0) { const std::string f = d + "/" + (r->name + 19); put(f, r->data, size_t(r->size)), text += "P " + f + "\n", files += f + "\n"; }
    text += rt_state();
    put(in, text.data(), text.size());
    std::string tool;
    if (const char* e = getenv("FTLC_JAVA_COMPILER")) tool = e;
    else if (const RI* r = rt_resource("META-INF/ftlc/compiler")) tool = d + "/ftlc", put(tool, r->data, size_t(r->size)), files += tool + "\n";
    else tool = "ftlc-plugins";
    writer(1).flush();
    const pid_t pid = fork();
    if (!pid) {
        const int f = open(log.c_str(), 01101, 0600);
        dup2(f, 1), dup2(f, 2);
        const char* level = getenv("FTLC_JAVA_LEVEL");
        char* argv[] = {(char*)tool.c_str(), (char*)(level ? level : "-O2"), (char*)"-w", (char*)"-shared", (char*)in.c_str(), (char*)"-o", (char*)so.c_str(), nullptr};
        execvp(argv[0], argv);
        dprintf(2, "%s cannot be started: FTLC_JAVA_COMPILER names ftlc with its java plugin\n", argv[0]);
        _exit(127);
    }
    int st = 0;
    leave();
    while (waitpid(pid, &st, 0) < 0 && errno == 4) {}
    enter_again();
    std::string said;
    if (const int f = open(log.c_str(), 0); f >= 0) { char b[4096]; for (ssize_t n; (n = read(f, b, sizeof b)) > 0;) said.append(b, size_t(n)); close(f); }
    void* lib = st == 0 ? dlopen(so.c_str(), 2) : nullptr;
    if (st == 0 && !lib) said = dlerror();
    void (*start)(void* (*)(const char*)) = lib ? (void (*)(void* (*)(const char*)))dlsym(lib, "ftlc_java_module") : nullptr;
    if (!getenv("FTLC_JAVA_KEEP")) {
        for (const std::string& f : {in, so, log}) unlink(f.c_str());
        for (size_t a = 0, e; (e = files.find('\n', a)) != std::string::npos; a = e + 1) unlink(files.substr(a, e - a).c_str());
        rmdir(dir);
    } else dprintf(2, "module for %s: %s\n", name.c_str(), dir);
    if (!start) {
        if (said.find("class " + name + " is not found") != std::string::npos) return 0;
        throw_new(ULE, (name + " could not be compiled: " + said.substr(0, 1500)).c_str());
    }
    start(rt_find);
    rt_check();
    return class_named(name);
}
static int32_t N_java_lang_Class_load0(O* n, O* path) { return rt_load(utf8(nn(n)), path ? utf8(path) : ""); }
#ELSE#
static int32_t N_java_lang_Class_load0(O* n, O*) {
#IF wasm#
#ELSE#
    rt_learn(utf8(nn(n)));
#END#
    return 0;
}
#END#
static void rt_end() { M_java_lang_System_flush(); writer(1).flush(); }
)RT";

inline const char* const runtime_headers = R"RT(
#include <csetjmp>
#include <cstdarg>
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
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>
)RT";

}
