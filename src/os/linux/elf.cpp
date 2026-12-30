// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include "backend/backend.h"
#if defined(FTL_ARCH_A64)
#include "arch/a64/host_adapter.h"
#elif defined(FTL_OS_LINUX)
#include "arch/x64/host_adapter.h"
#endif

namespace Ftl::Backend {

using namespace IR;

namespace {

#if FTLC_CUDA
#if defined(FTL_OS_LINUX)
u64 fixed_image_base = 0x400000;
#else
constexpr u64 fixed_image_base = 0x400000;
#endif
#else
constexpr u64 fixed_image_base = 0x400000;
#endif
constexpr u64 page = os_info.max_page;

// A program that imports from a shared library has PT_PHDR, PT_INTERP, PT_DYNAMIC and PT_TLS on top of the
// three PT_LOAD and PT_GNU_STACK. A program with no imports keeps the layout it always had. The PT_TLS slot
// is left as a zeroed PT_NULL, which loaders ignore, when the program has no TLS.
constexpr u16 elf_phnum_imports = 8;

// A call to a function declared with import_module/import_name goes through a PLT entry, whose indirect
// jump reads an address the dynamic loader writes into .got.plt. DT_FLAGS asks for that to happen before
// the program runs, so the PLT needs no lazy-resolution stub and no PLT0.
constexpr StringView elf_interpreter =
    arch_info.arch == Arch::A64 ? "/lib/ld-linux-aarch64.so.1" : "/lib64/ld-linux-x86-64.so.2";
constexpr usize plt_entry_size = 16, got_entry_size = 8, dynsym_entry_size = 24;

// What __ftl_host_pthread holds, in its order: see src/rt/runtime/threads.c.
constexpr StringView host_pthread_names[] = {
    "pthread_create", "pthread_attr_init", "pthread_attr_setstacksize", "pthread_attr_setdetachstate",
    "pthread_attr_getstack", "pthread_attr_destroy", "pthread_getattr_np", "pthread_key_create", "pthread_setspecific",
    "malloc", "free", "realloc", "memalign", "exit", "getauxval", "__cxa_atexit",
    "setlocale", "nl_langinfo", "environ", "__errno_location",
    "dlopen", "dlsym", "dlclose", "dlerror", "dladdr", "dlinfo", "dlvsym", "dl_iterate_phdr", "pthread_self", "fork"};

struct Imports {
    struct One {
        StringView symbol;
        usize plt_at = 0;  // the entry or the adapter, from the start of the table
        Vec<u8> adapter;   // instead of an entry, for a function that takes or returns a struct
        usize got_at = 0;  // where the adapter loads the address
        bool variadic = false;
        bool maybe = false;  // of no library in particular, and null if there is none
    };
    // The functions called, each with a GOT slot, then those for the runtime's own table.
    Vec<StringView> libraries;
    Vec<One> list;
    UnorderedMap<const Function*, usize> index;
    // .interp, .hash, .dynsym, .dynstr and .rela.plt, laid out ahead of the text they describe.
    Vec<u8> meta;
    u64 hash_at = 0, dynsym_at = 0, dynstr_at = 0, rela_at = 0, dynstr_size = 0;
    Vec<u32> needed;  // .dynstr offsets of the DT_NEEDED sonames
    // Adapters for the library's calls to a function that takes or returns a struct, after the table's entries.
    struct Entry {
        const Function* to;
        usize at, call_at;
        Vec<u8> code;
    };
    Vec<Entry> entries;
    // What a shared library defines for others.
    struct Export {
        StringView name;
        const Function* f;
        i32 global = -1;  // or a variable
        u32 size = 0;
    };
    Vec<Export> exports;
    usize soname_at = 0, run_path_at = 0, sym_off = 0;
    usize called = 0, plt_size = 0, vars_from = 0;
    Vec<i32> var_slots;  // of the variables, which come last in the list
    i32 pthread_table = -1;
    bool dynamic = false;

    bool empty() const { return !dynamic; }
    usize got_size() const { return called * got_entry_size; }
};

// Collected before anything is laid out: whether a program imports at all decides its whole file shape.
Imports collect_imports(const LinkImage& img, const IR::Module& m) {
    Imports im;
    // The start code left the thread pointer to the loader if the program was to import anything, so it needs one
    // even when no call is left.
    if (!m.imports() && !shared_output) return im;
    im.dynamic = true;
    if (shared_output)
        for (const auto& [f, name] : m.host_exports)
            if (!name.empty() && f->text_pos >= 0) im.exports.push_back({name, f});
    for (const auto& [g, name] : m.data_exports) im.exports.push_back({name, nullptr, g, m.globals[usize(g)].size});
    auto import = [&](const Function* f) {
        auto it = m.host_imports.find(f);
        if (it == m.host_imports.end() || !im.index.try_emplace(f, im.list.size()).second) return;
        StringView library = it->second.first == "env" ? StringView("libc.so.6") : StringView(it->second.first);
        if (!library.empty() && find(im.libraries, library) == im.libraries.end()) im.libraries.push_back(library);
        Imports::One one{it->second.second, im.plt_size};
        one.maybe = library.empty();
        if (auto abi = m.host_abis.find(f); abi != m.host_abis.end()) {
            one.variadic = abi->second.variadic;
#if defined(FTL_ARCH_A64)
            if (abi->second.structs) {
                A64::HostAdapter a = A64::host_adapter(abi->second, one.symbol);
                one.adapter.resize(a.code.size() * 4), one.got_at = a.got_at * 4;
                std::memcpy(one.adapter.data(), a.code.data(), one.adapter.size());
            }
#elif defined(FTL_OS_LINUX)
            if (abi->second.structs) {
                X64::HostAdapter a = X64::host_adapter(abi->second, one.symbol);
                one.adapter = std::move(a.code), one.got_at = a.got_at;
            }
#endif
        }
        im.plt_size += one.adapter.empty() ? plt_entry_size : one.adapter.size();
        im.list.push_back(std::move(one));
    };
    for (const Reloc& r : img.relocs) {
        if (!r.func && !r.is_string && r.index >= 0 && usize(r.index) < m.globals.size() && im.pthread_table < 0
            && !shared_bare && m.globals[r.index].name == "__ftl_host_pthread")
            im.pthread_table = r.index;
        if (r.kind != RelocKind::CallRel32 && r.kind != RelocKind::A64Call26) continue;
        if (!r.func || r.func->text_pos >= 0 || !r.func->undefined) continue;
        import(r.func);
    }
    for (const auto& [f, slot] : m.host_callbacks)
        if (f->undefined) import(f);
    im.called = im.list.size();
#if defined(FTL_OS_LINUX)
    Vec<const Function*> called;
    for (const auto& [f, slot] : m.host_callbacks) called.push_back(f);
    for (const Imports::Export& e : im.exports)
        if (e.f) called.push_back(e.f);
    for (const Function* f : called) {
        auto abi = m.host_abis.find(f);
        if (abi == m.host_abis.end() || f->text_pos < 0) continue;
#if defined(FTL_ARCH_A64)
        A64::HostAdapter a = A64::host_entry_adapter(abi->second);
        const usize unit = 4;
#else
        X64::HostAdapter a = X64::host_entry_adapter(abi->second);
        const usize unit = 1;
#endif
        Imports::Entry e{f, im.plt_size, a.got_at * unit, Vec<u8>(a.code.size() * unit)};
        std::memcpy(e.code.data(), a.code.data(), e.code.size());
        im.plt_size += e.code.size();
        im.entries.push_back(std::move(e));
    }
#endif
    if (im.pthread_table >= 0)
        for (StringView n : host_pthread_names) im.list.push_back({n});
    im.vars_from = im.list.size();
    for (const auto& d : m.data_imports) {
        im.list.push_back({d.name}), im.var_slots.push_back(d.slot);
        if (find(im.libraries, StringView(d.library)) == im.libraries.end()) im.libraries.push_back(d.library);
    }
    if (StringView libc = "libc.so.6"; im.libraries.empty()
        || (im.pthread_table >= 0 && find(im.libraries, libc) == im.libraries.end()))
        im.libraries.push_back(libc);
    return im;
}

// Fills im.meta and the addresses within it. `at` is where the block will be mapped.
void build_import_meta(Imports& im, u64 at) {
    String dynstr(1, '\0');
    auto intern = [&](StringView s) {
        u32 off = u32(dynstr.size());
        dynstr.append(s);
        dynstr.push_back('\0');
        return off;
    };
    Vec<u32> name_off;
    name_off.reserve(im.list.size());
    for (const Imports::One& o : im.list) name_off.push_back(intern(o.symbol));
    for (const Imports::Export& e : im.exports) name_off.push_back(intern(e.name));
    for (StringView lib : im.libraries) im.needed.push_back(intern(lib));
    if (shared_output) im.soname_at = intern(shared_soname);
    if (!library_run_path.empty()) im.run_path_at = intern(library_run_path);

    u32 nsym = u32(name_off.size()) + 1, buckets = u32(im.exports.size()) / 2 + 1;  // index 0 is STN_UNDEF
    usize hash_size = 4 * (2 + buckets + nsym);
    usize sym_size = nsym * dynsym_entry_size;
    usize rela_size = im.list.size() * 24;

    usize interp_at = 0;
    usize cursor = elf_interpreter.size() + 1;
    cursor = (cursor + 7) & ~usize(7);
    usize hash_off = cursor;
    cursor = (cursor + hash_size + 7) & ~usize(7);
    usize sym_off = cursor;
    cursor += sym_size;
    usize str_off = cursor;
    cursor = (cursor + dynstr.size() + 7) & ~usize(7);
    usize rela_off = cursor;
    cursor += rela_size;

    im.meta.assign(cursor, 0);
    auto put = [&](usize off, auto... v) { ((std::memcpy(&im.meta[off], &v, sizeof v), off += sizeof v), ...); };
    std::memcpy(&im.meta[interp_at], elf_interpreter.data(), elf_interpreter.size());

    // An executable defines no dynamic symbol, so every lookup in it must miss: one bucket, and every chain empty.
    put(hash_off, buckets, nsym);
    for (usize k = im.list.size(); k < name_off.size(); ++k) {
        u32 h = 0;
        for (char c : im.exports[k - im.list.size()].name) {
            h = (h << 4) + u8(c);
            u32 high = h & 0xf0000000;
            h = (h ^ high >> 24) & ~high;
        }
        u32 first;
        const usize bucket = hash_off + 8 + 4 * (h % buckets), chain = hash_off + 8 + 4 * (buckets + k + 1);
        std::memcpy(&first, &im.meta[bucket], 4);
        put(chain, first);
        put(bucket, u32(k + 1));
        // A variable is protected: the library uses its own, so no program can have it in a copy.
        const Imports::Export& e = im.exports[k - im.list.size()];
        put(sym_off + (k + 1) * dynsym_entry_size, name_off[k], u8((1 << 4) | (e.f ? 2 : 1)), u8(e.f ? 0 : 3), u16{1}, u64{0}, u64{e.size});
    }
    im.sym_off = sym_off;

    for (usize k = 0; k < im.list.size(); ++k) {
        // st_name, st_info = GLOBAL|FUNC, st_other, st_shndx = SHN_UNDEF, st_value, st_size. The runtime's own are
        // WEAK: where a C library older than glibc 2.34 keeps them elsewhere, starting a thread fails, not the program.
        u8 bind = (k < im.called && !im.list[k].maybe) || k >= im.vars_from ? 1 : 2;
        put(sym_off + (k + 1) * dynsym_entry_size, name_off[k], u8((bind << 4) | (k >= im.vars_from ? 1 : 2)), u8{0}, u16{0}, u64{0}, u64{0});
    }
    std::memcpy(&im.meta[str_off], dynstr.data(), dynstr.size());

    im.hash_at = at + hash_off;
    im.dynsym_at = at + sym_off;
    im.dynstr_at = at + str_off;
    im.dynstr_size = dynstr.size();
    im.rela_at = at + rela_off;
}

// R_X86_64_JUMP_SLOT / R_AARCH64_JUMP_SLOT against the GOT and the runtime's table, once their addresses are known.
void build_import_relocs(Imports& im, u64 got_at, u64 table_at, u64 plt_at, u64 text_at, const Vec<u64>& glob_addr) {
    for (usize k = 0; k < im.exports.size(); ++k) {
        u64 at = im.exports[k].f ? text_at + u64(im.exports[k].f->text_pos) : glob_addr[usize(im.exports[k].global)];
        for (const Imports::Entry& e : im.entries)
            if (im.exports[k].f && e.to == im.exports[k].f) at = plt_at + e.at;
        std::memcpy(&im.meta[im.sym_off + (im.list.size() + k + 1) * dynsym_entry_size + 8], &at, 8);
    }
    constexpr u32 r_jump_slot = arch_info.arch == Arch::A64 ? 1026 : 7;
    usize rela_off = im.meta.size() - im.list.size() * 24;
    for (usize k = 0; k < im.list.size(); ++k) {
        u64 slot = k < im.called ? got_at + k * got_entry_size : k < im.vars_from ? table_at + (k - im.called) * 8
                                                               : glob_addr[usize(im.var_slots[k - im.vars_from])], info = (u64(k + 1) << 32) | r_jump_slot;
        usize at = rela_off + k * 24;
        std::memcpy(&im.meta[at], &slot, 8);
        std::memcpy(&im.meta[at + 8], &info, 8);
    }
}

// Each entry jumps through its own GOT slot, with no lazy-resolution stub to fall back on: the loader
// has filled the slot before the program runs.
Vec<u8> build_plt(const Imports& im, u64 plt_at, u64 got_at, u64 text_at) {
    Vec<u8> plt(im.plt_size, arch_info.arch == Arch::A64 ? 0 : 0x90);
    for (usize k = 0; k < im.called; ++k) {
        const Imports::One& one = im.list[k];
        usize at = one.plt_at + one.got_at;
        if (!one.adapter.empty()) std::memcpy(&plt[one.plt_at], one.adapter.data(), one.adapter.size());
        [[maybe_unused]] u64 entry = plt_at + at;
        u64 slot = got_at + k * got_entry_size;
        if constexpr (arch_info.arch == Arch::A64) {
            //   adrp x16, page(slot) ; ldr x17, [x16, lo12(slot)] ; br x17 ; nop
            i64 pages = i64(slot & ~u64{0xfff}) - i64(entry & ~u64{0xfff});
            if (pages >> 12 != i64(i32(pages >> 12)) || (pages >> 12) >> 20 != (pages >> 12) >> 31)
                fatal("the global offset table is too far from the procedure linkage table");
            u32 imm = u32(pages >> 12) & 0x1fffff;
            u32 ins[4] = {0x90000000u | ((imm & 3) << 29) | ((imm >> 2) << 5) | 16,
                          0xf9400000u | (u32((slot & 0xfff) / 8) << 10) | (16 << 5) | 17,
                          0xd61f0000u | (17 << 5),
                          0xd503201fu};
            if (one.adapter.empty()) {
                std::memcpy(&plt[at], ins, sizeof ins);
            } else {
                //   adrp x16, page(slot) ; ldr x16, [x16, lo12(slot)]
                ins[1] = (ins[1] & ~u32{31}) | 16;
                std::memcpy(&plt[at], ins, 8);
            }
        } else {
            //   jmp *disp(%rip), after mov $8, %eax for a variadic function, which that tells how many vector registers
            //   to expect arguments in, at most. An adapter has the call, all but its displacement.
            if (one.adapter.empty()) {
                if (one.variadic) plt[at] = 0xb8, plt[at + 1] = 8, plt[at + 2] = plt[at + 3] = plt[at + 4] = 0, at += 5;
                plt[at] = 0xff, plt[at + 1] = 0x25;
                at += 2;
            }
            i64 disp = i64(slot) - i64(plt_at + at + 4);
            if (disp != i32(disp)) fatal("the global offset table is too far from the procedure linkage table");
            u32 d = u32(i32(disp));
            std::memcpy(&plt[at], &d, 4);
        }
    }
    for (const Imports::Entry& e : im.entries) {
        std::memcpy(&plt[e.at], e.code.data(), e.code.size());
        const i64 off = i64(text_at + u64(e.to->text_pos)) - i64(plt_at + e.at + e.call_at);
        u32 w = arch_info.arch == Arch::A64 ? 0x94000000u | (u32(off >> 2) & 0x3FFFFFF) : u32(i32(off - 4));
        if (arch_info.arch == Arch::A64 && (off >= i64{1} << 27 || off < -(i64{1} << 27))) fatal("text too large for a64 branches");
        std::memcpy(&plt[e.at + e.call_at], &w, 4);
    }
    return plt;
}

// Of a shared library: where the loader finds its other relocations and what it calls.
struct SharedParts {
    u64 rela = 0, rela_size = 0, init = 0, fini = 0;
};
Vec<u8> build_dynamic(const Imports& im, u64 got_at, bool pie, const SharedParts& shared = {}) {
    enum : u64 {
        DtNull = 0, DtNeeded = 1, DtPltRelSz = 2, DtPltGot = 3, DtHash = 4, DtStrtab = 5, DtSymtab = 6,
        DtStrSz = 10, DtSymEnt = 11, DtRelaEnt = 9, DtPltRel = 20, DtJmpRel = 23, DtFlags = 30, DtRela = 7,
        DtDebug = 21, DtFlags1 = 0x6ffffffb, DfBindNow = 8, Df1Now = 1, Df1Pie = 0x08000000,
    };
    Vec<Pair<u64, u64>> d;
    for (u32 off : im.needed) d.push_back({DtNeeded, off});
    if (im.run_path_at) d.push_back({run_path_first ? 15u : 29u, im.run_path_at});  // DT_RPATH or DT_RUNPATH
    d.push_back({DtHash, im.hash_at});
    d.push_back({DtStrtab, im.dynstr_at});
    d.push_back({DtSymtab, im.dynsym_at});
    d.push_back({DtStrSz, im.dynstr_size});
    d.push_back({DtSymEnt, dynsym_entry_size});
    d.push_back({DtPltGot, got_at});
    d.push_back({DtRelaEnt, 24});
    d.push_back({DtPltRelSz, im.list.size() * 24});
    d.push_back({DtPltRel, DtRela});
    d.push_back({DtJmpRel, im.rela_at});
    // Resolve every PLT slot before main, so the PLT stays a plain indirect jump.
    if (shared_output) {
        enum : u64 { DtRelaSz = 8, DtInit = 12, DtFini = 13, DtSoname = 14, DfStaticTls = 16 };
        d.push_back({DtSoname, im.soname_at});
        d.push_back({DtRela, shared.rela});
        d.push_back({DtRelaSz, shared.rela_size});
        if (!shared_bare) d.push_back({DtInit, shared.init}), d.push_back({DtFini, shared.fini});
        pie = false;
        d.push_back({DtFlags, u64{DfBindNow} | u64{DfStaticTls}});
    } else d.push_back({DtFlags, DfBindNow});
    // A shared library stays once loaded: a thread may have its destructor of thread-locals yet to run.
    constexpr u64 no_delete = 8;
    d.push_back({DtFlags1, pie ? u64{Df1Now} | u64{Df1Pie} : shared_output ? u64{Df1Now} | no_delete : u64{Df1Now}});
    // The loader puts the address of its list of libraries here, for a debugger to find.
    d.push_back({DtDebug, 0});
    d.push_back({DtNull, 0});
    Vec<u8> out(d.size() * 16, 0);
    for (usize k = 0; k < d.size(); ++k) {
        std::memcpy(&out[k * 16], &d[k].first, 8);
        std::memcpy(&out[k * 16 + 8], &d[k].second, 8);
    }
    return out;
}

struct Relative {
    Vec<u64> relr, rela;
};
Relative encode_relative(Vec<u64> at) {
    Relative out;
    sort(at);
    auto odd = std::stable_partition(at.begin(), at.end(), [](u64 a) { return a % 8 == 0; });
    out.rela.assign(odd, at.end());
    at.erase(odd, at.end());
    for (usize i = 0; i < at.size();) {
        out.relr.push_back(at[i]);
        for (u64 next = at[i++] + 8;; next += 63 * 8) {
            u64 bits = 0;
            for (; i < at.size() && at[i] - next < 63 * 8; ++i) bits |= u64{2} << (at[i] - next) / 8;
            if (!bits) break;
            out.relr.push_back(bits | 1);
        }
    }
    return out;
}

struct SymbolData {
    u64 image_base;
    usize text_off, data_off, data_size, bss_end;
    u64 data_addr;
    usize ro_off, ro_size;
    u64 ro_addr;
    usize relro_off, relro_size;
    u64 relro_addr;
    usize dynamic_size;
    const Vec<u64>* glob_addr;
    const Vec<u8>* glob_live;
#if FTLC_CUDA
    u64 last_addr;
    usize last_size;
    u64 last_align;
#endif
};
#if FTLC_CUDA
#include "cuda/os/last_object.h"
#endif
[[maybe_unused]] void append_symbols(
#if FTLC_CUDA
    Vec<u8>& head, Vec<u8>& tail, usize base, LinkImage& img, const IR::Module& m, const SymbolData& sd, bool named
#else
    Vec<u8>& head, Vec<u8>& tail, usize base, LinkImage& img, const IR::Module& m, const SymbolData& sd
#endif
) {
    auto pad = [&](usize a) {
        while ((base + tail.size()) % a) tail.push_back(0);
    };
    auto put = [&](const void* v, usize n) {
        tail.insert(tail.end(), static_cast<const u8*>(v), static_cast<const u8*>(v) + n);
    };
    auto put_v = [&](auto... v) { (put(&v, sizeof v), ...); };
    usize text_off = sd.text_off;
    u64 image_base = sd.image_base;
    Vec<Pair<usize, Function*>> fs;
    for (Function* f : m.funcs)
#if FTLC_CUDA
        if (named && f->text_pos >= 0) fs.push_back({usize(f->text_pos), f});
#else
        if (f->text_pos >= 0) fs.push_back({usize(f->text_pos), f});
#endif
    stable_sort(fs, [](auto& a, auto& b) { return a.first < b.first; });
    enum : u16 { ShText = 1, ShData = 2, ShBss = 3, ShSymtab = 4, ShStrtab = 5, ShRodata = 6, ShRelro = 7 };
    String strtab(1, '\0');
    pad(8);
    usize sym_off = base + tail.size();
    u8 zero[24] = {};
    put(zero, 24);
    struct Sym {
        StringView name;
        u8 type;
        u16 shndx;
        u64 addr, size;
    };
    Vec<Sym> syms;
    for (usize k = 0; k < fs.size(); ++k) {
        u64 addr = image_base + text_off + fs[k].first;
        u64 size = (k + 1 < fs.size() ? fs[k + 1].first : img.code_size) - fs[k].first;
        syms.push_back({fs[k].second->name, 2, ShText, addr, size});
    }
    if (img.debug || img.symbols)
        for (usize i = 0; i < m.globals.size(); ++i) {
            const Global& g = m.globals[i];
            if (!(*sd.glob_live)[i] || g.tls || g.name.empty() || g.name[0] == '.') continue;
            u64 addr = (*sd.glob_addr)[i];
            u16 sec = addr - sd.ro_addr < sd.ro_size ? ShRodata : addr - sd.relro_addr < sd.relro_size ? ShRelro : g.zero ? ShBss : ShData;
#if FTLC_CUDA
            if (g.last) sec = u16(ShRelro + (sd.relro_size != 0) + 2 * (sd.dynamic_size != 0));
            syms.push_back({g.name, 1, sec, addr, g.last ? 0 : g.size});
#else
            syms.push_back({g.name, 1, sec, addr, g.size});
#endif
        }
    UnorderedMap<StringView, u32> uses;
    for (const Sym& s : syms) ++uses[s.name];
    auto local = [&](const Sym& s) {
        StringView n = s.name;
        usize dot = n.rfind('.');
        bool numbered = dot != StringView::npos && dot + 1 < n.size()
            && std::all_of(n.begin() + dot + 1, n.end(), [](char c) { return c >= '0' && c <= '9'; });
        return uses[n] > 1 || numbered || n.find("(anonymous") != StringView::npos;
    };
    u32 n_local = 1;
    for (int pass = 0; pass < 2; ++pass)
        for (const Sym& s : syms) {
            if (local(s) != (pass == 0)) continue;
            n_local += pass == 0;
            u32 at = u32(strtab.size());
            append_shown_name(strtab, s.name);
            strtab += '\0';
            put_v(at, u8((pass == 0 ? 0x00 : 0x10) | s.type), u8{0}, s.shndx, s.addr, s.size);
        }
    usize sym_size = base + tail.size() - sym_off;
    usize str_off = base + tail.size();
    put(strtab.data(), strtab.size());
    Vec<Pair<const char*, String>> dwarf;
    if (img.debug) dwarf = dwarf_sections(img, image_base + text_off, m, *sd.glob_addr);
    Vec<usize> dwarf_off;
    for (auto& [name, bytes] : dwarf) {
        dwarf_off.push_back(base + tail.size());
        put(bytes.data(), bytes.size());
    }
    String shstr(1, '\0');
    auto shname = [&](const char* n) {
        u32 at = u32(shstr.size());
        shstr += n;
        shstr += '\0';
        return at;
    };
    usize shstr_off = base + tail.size();
    u32 n_text = shname(".text"), n_data = shname(".data"), n_bss = shname(".bss"), n_sym = shname(".symtab"),
        n_str = shname(".strtab"), n_ro = shname(".rodata");
    u32 n_relro = sd.relro_size ? shname(".data.rel.ro") : 0, n_dynamic = sd.dynamic_size ? shname(".dynamic") : 0;
    u32 n_dynstr = sd.dynamic_size ? shname(".dynstr") : 0;
    Vec<u32> n_dwarf;
    for (auto& d : dwarf) n_dwarf.push_back(shname(d.first));
#if FTLC_CUDA
    u32 n_last = sd.last_size ? shname(".nv_ptx") : 0, n_shstr = shname(".shstrtab");
#else
    u32 n_shstr = shname(".shstrtab");
#endif
    put(shstr.data(), shstr.size());
    pad(8);
    usize sh_off = base + tail.size();
    auto sh = [&](u32 name, u32 type, u64 flags, u64 addr, u64 off, u64 size, u32 link, u32 info, u64 align,
                  u64 entsize) {
        put_v(name, type, flags, addr, off, size, link, info, align, entsize);
    };
    sh(0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    sh(n_text, 1, 6, image_base + text_off, text_off, img.code_size, 0, 0, img.code_align, 0);
    usize data_size = sd.data_size - sd.dynamic_size;
    sh(n_data, 1, 3, sd.data_addr, sd.data_off, data_size - (sd.dynamic_size ? 8 : 0), 0, 0, 8, 0);
    sh(n_bss, 8, 3, sd.data_addr + sd.data_size, sd.data_off + sd.data_size, sd.bss_end - sd.data_size, 0, 0, 8,
       0);
    sh(n_sym, 2, 0, 0, sym_off, sym_size, ShStrtab, n_local, 8, 24);
    sh(n_str, 3, 0, 0, str_off, strtab.size(), 0, 0, 1, 0);
    sh(n_ro, 1, 2, sd.ro_addr, sd.ro_off, sd.ro_size, 0, 0, 8, 0);
    if (sd.relro_size) sh(n_relro, 1, 3, sd.relro_addr, sd.relro_off, sd.relro_size, 0, 0, 8, 0);
    if (sd.dynamic_size) {
        u32 dynstr = ShRelro + (sd.relro_size != 0);
        sh(n_dynstr, 3, 2, sd.data_addr + data_size - 8, sd.data_off + data_size - 8, 1, 0, 0, 1, 0);
        sh(n_dynamic, 6, 3, sd.data_addr + data_size, sd.data_off + data_size, sd.dynamic_size, dynstr, 0, 8, 16);
    }
#if FTLC_CUDA
    const u16 shnum = u16(8 + (sd.relro_size != 0) + 2 * (sd.dynamic_size != 0) + (sd.last_size != 0) + dwarf.size());
    if (sd.last_size) sh(n_last, 1, 2, sd.last_addr, last_offset(sh_off + 64 * shnum, sd.last_align), sd.last_size, 0, 0, 16, 0);
#endif
    for (usize k = 0; k < dwarf.size(); ++k) sh(n_dwarf[k], 1, 0, 0, dwarf_off[k], dwarf[k].second.size(), 0, 0, 1, 0);
    sh(n_shstr, 3, 0, 0, shstr_off, shstr.size(), 0, 0, 1, 0);
#if !FTLC_CUDA
    u16 shnum = u16(8 + (sd.relro_size != 0) + 2 * (sd.dynamic_size != 0) + dwarf.size());
#endif
    auto patch = [&](usize at, auto v) { std::memcpy(&head[at], &v, sizeof v); };
    patch(40, u64{sh_off}), patch(58, u16{64});
    patch(60, shnum), patch(62, u16(shnum - 1));
}

}

#if defined(FTL_OS_WINDOWS)
#include "os/windows/pe.h"
#endif

#include "os/linux/glibc_bridge.h"

[[gnu::always_inline]] static inline void mark_live(const LinkImage& img, const IR::Module& m, Vec<u8>& glob_live,
                                                   Vec<u8>& str_live) {
    Vec<i32> work;
    for (const auto& d : m.data_imports) glob_live[usize(d.slot)] = 1;
    for (const auto& [g, name] : m.data_exports) glob_live[usize(g)] = 1, work.push_back(g);
    for (auto& r : img.relocs) {
        if (r.kind != RelocKind::Abs32 && r.kind != RelocKind::Rel32 && r.kind != RelocKind::TpOff32
            && r.kind != RelocKind::A64MovAbs32 && r.kind != RelocKind::ImageOff32
            && r.kind != RelocKind::A64Adr21 && r.kind != RelocKind::A64Literal19
            && r.kind != RelocKind::A64MovTpOff32 && r.kind != RelocKind::A64AdrPage21
            && r.kind != RelocKind::A64TpSub12)
            continue;
        if (img.pie && r.kind == RelocKind::Abs32)
            fatal("an asm block uses the absolute address of '{}', which -pie does not allow: make it rip-relative or "
                  "link with -no-pie", r.is_string ? StringView("a string") : StringView(m.globals[r.index].name));
        if (r.is_string) str_live[r.index] = 1;
        else if (!glob_live[r.index]) {
            glob_live[r.index] = 1;
            work.push_back(r.index);
        }
    }
    while (!work.empty()) {
        i32 g = take_back(work);
        for (auto& r : m.globals[g].relocs) {
            if (r.global_index >= 0) {
                if (!glob_live[r.global_index]) {
                    glob_live[r.global_index] = 1;
                    work.push_back(r.global_index);
                }
            } else if (r.string_index >= 0) {
                str_live[r.string_index] = 1;
            }
        }
    }
}

static bool tls_info(const Global& g) { return g.size == 40 && g.name == "__ftl_tls_info"; }

static bool callback_table(const IR::Module& m, const Global& g) {
    return !m.host_callbacks.empty() && g.name == "__ftl_host_callbacks";
}

StartFixups start_fixups(const LinkImage& img, const IR::Module& m) {
    StartFixups need;
    if (!img.pie) return need;
    need.words = shared_output;
    Vec<u8> glob_live(m.globals.size(), 0), str_live(m.strings.size(), 0);
    mark_live(img, m, glob_live, str_live);
    for (usize i = 0; i < m.globals.size(); ++i) {
        const Global& g = m.globals[i];
        if (!glob_live[i]) continue;
        need.align = max(need.align, g.align);
        if (g.zero) continue;
        need.words |= tls_info(g) || callback_table(m, g);
        if (g.relocs.empty()) continue;
        need.relro |= g.readonly && !g.tls;
        bool aligned = g.align >= 8 && std::ranges::all_of(g.relocs, [](const auto& r) { return r.offset % 8 == 0; });
        need.words = true, need.odd |= !aligned || g.tls;
    }
    // The loader has applied all there are in a shared library, the odd ones too: once more would add its base twice.
    if (shared_output) need.odd = false;
    return need;
}

#if !FTLC_CUDA
usize text_start(const LinkImage& img) {
#endif
#if FTLC_CUDA
static usize most_headers(const LinkImage& img) { return (img.pie ? 8 : 4) + 3 * glibc_bridge; }
static usize text_behind(const LinkImage& img, usize headers) {
    usize align = max<usize>(img.code_align, 16);
#else
    usize align = max<usize>(img.code_align, 16), headers = (img.pie ? 8 : 4) + 3 * glibc_bridge;
#endif
    return target_os_windows ? page : (64 + headers * 56 + align - 1) & ~(align - 1);
}
#if FTLC_CUDA
usize text_start(const LinkImage& img) { return text_behind(img, most_headers(img)); }
#endif

void write_executable(const char* path, LinkImage& img, IR::Module& m) {
    const u64 image_base = img.pie ? 0 : fixed_image_base;
    const StartFixups need = start_fixups(img, m);
#if FTLC_CUDA
    const Global* last = nullptr;
    for (const Global& g : m.globals)
        if (g.last) last = &g;
    const u16 plain_headers = u16(4 + 3 * glibc_bridge + img.pie + need.relocates() + 2 * need.relro + (last != nullptr));
    const usize plain_text = last ? text_behind(img, most_headers(img) + 1) : text_start(img);
#else
    const u16 plain_headers = u16(4 + 3 * glibc_bridge + img.pie + need.relocates() + 2 * need.relro);
    const usize plain_text = text_start(img);
#endif
    Imports im;
    if (!target_os_windows) im = collect_imports(img, m);
    if (im.pthread_table >= 0) {
        Global& table = m.globals[im.pthread_table];
        table.zero = false;
        table.data.assign(table.size, 0);
        table.data[std::size(host_pthread_names) * 8] = 1;
    }
    const u16 headers = im.empty() ? plain_headers : u16(elf_phnum_imports + need.relro);
    const usize meta_off = 64 + headers * 56;
    if (!im.empty()) build_import_meta(im, image_base + meta_off);
    const usize text_align = max<usize>(img.code_align, 16);
    const usize text_off = im.empty() ? plain_text : (meta_off + im.meta.size() + text_align - 1) & ~(text_align - 1);
    usize text_end = text_off + img.code_size;
    // The PLT shares the executable segment, so a call to an import stays an ordinary text-relative call.
    usize plt_off = 0;
    u64 plt_addr = 0;
    if (!im.empty()) {
        plt_off = (text_end + 15) & ~usize(15);
        plt_addr = image_base + plt_off;
        text_end = plt_off + im.plt_size;
    }
    const u64 segment_align = img.pie ? need.image_align() : page;
    auto next_segment = [&](u64 prev_end, usize off) {
        return ((prev_end + segment_align - 1) & ~(segment_align - 1)) + (target_os_windows ? 0 : off & (segment_align - 1));
    };
    usize ro_off = (text_end + 15) & ~usize(15);
    u64 ro_addr = next_segment(image_base + text_end, ro_off);
    usize relro_off = 0, data_off = 0;
    u64 relro_addr = 0, data_addr = 0;
    Vec<u8> glob_live(m.globals.size(), 0), str_live(m.strings.size(), 0);
    mark_live(img, m, glob_live, str_live);
    enum : u8 { Data, Ro, Relro };
    Vec<u8> ro_glob(m.globals.size(), 0);
    for (usize i = 0; i < m.globals.size(); ++i)
        if (m.globals[i].readonly && !m.globals[i].zero && !m.globals[i].tls)
            ro_glob[i] = img.pie && !m.globals[i].relocs.empty() ? Relro : Ro;
    for (i32 g : m.const_pool) ro_glob[g] = Ro;
    Vec<u8> ro, relro, data;
    {
        usize ro_bytes = 0, bytes = 64 + 64 + 64;
        for (usize i = 0; i < m.strings.size(); ++i)
            if (str_live[i]) ro_bytes += m.strings[i].size() + 1;
        for (usize i = 0; i < m.globals.size(); ++i)
            if (glob_live[i] && !(m.globals[i].zero && !m.globals[i].tls))
                (ro_glob[i] ? ro_bytes : bytes) +=
                    (m.globals[i].tls ? 2 * usize{m.globals[i].size} : m.globals[i].data.size()) + m.globals[i].align;
        ro.reserve(ro_bytes);
        data.reserve(bytes);
        prefault(data.data(), bytes);
    }
    Vec<u64> str_addr(m.strings.size(), 0), glob_addr(m.globals.size(), 0);
#if FTLC_CUDA
    StringView lent;
#endif
    UnorderedMap<StringView, u64> pooled;
    for (usize i = 0; i < m.strings.size(); ++i) {
        if (!str_live[i]) continue;
        auto [it, fresh] = pooled.emplace(StringView(m.strings[i]), ro_addr + ro.size());
        str_addr[i] = it->second;
        if (!fresh) continue;
        ro.insert(ro.end(), m.strings[i].begin(), m.strings[i].end());
        ro.push_back(0);
    }
    // .got.plt and .dynamic have to be writable, so they head the data segment. Their contents need
    // data_addr, which is only settled inside the loop below, so reserve the room and fill it after.
    const usize import_dynamic_size = im.empty() ? 0 : (im.needed.size() + 14 + (shared_bare ? 3 : 5) * shared_output + (im.run_path_at != 0)) * 16;
    if (!im.empty()) data.assign(im.got_size() + import_dynamic_size, 0);
    for (u8 part : {Ro, Relro, Data}) {
        if (part == Relro) {
#if FTLC_CUDA
            relro_off = (ro_off + ro.size() + lent.size() + 15) & ~usize(15);
            relro_addr = next_segment(ro_addr + ro.size() + lent.size(), relro_off);
#else
            relro_off = (ro_off + ro.size() + 15) & ~usize(15);
            relro_addr = next_segment(ro_addr + ro.size(), relro_off);
#endif
            if (!img.pie) continue;
        } else if (part == Data) {
            data_off = (relro_off + relro.size() + 15) & ~usize(15);
            data_addr = relro.empty() ? relro_addr : next_segment(relro_addr + relro.size(), data_off);
        }
        Vec<u8>& buf = part == Ro ? ro : part == Relro ? relro : data;
        u64 base = part == Ro ? ro_addr : part == Relro ? relro_addr : data_addr;
        for (usize i = 0; i < m.globals.size(); ++i) {
            auto& g = m.globals[i];
#if FTLC_CUDA
            if (g.zero || g.tls || !glob_live[i] || i32(i) == img.tcb || ro_glob[i] != part || !g.lent.empty() || g.last) continue;
#else
            if (g.zero || g.tls || !glob_live[i] || i32(i) == img.tcb || ro_glob[i] != part) continue;
#endif
            while ((base + buf.size()) % g.align) buf.push_back(0);
            glob_addr[i] = base + buf.size();
            buf.insert(buf.end(), g.data.begin(), g.data.end());
        }
#if FTLC_CUDA
        for (usize i = 0; part == Ro && i < m.globals.size(); ++i) {
            const auto& g = m.globals[i];
            if (g.lent.empty() || !glob_live[i] || g.last) continue;
            if (!lent.empty()) fatal("internal: two lent objects");
            while ((base + ro.size()) % g.align) ro.push_back(0);
            glob_addr[i] = base + ro.size(), lent = g.lent;
        }
#endif
    }
    auto align_data = [&](u32 al) {
        while ((data_addr + data.size()) % al) data.push_back(0);
    };
    auto image_at = [&](u64 addr) {
        return addr >= data_addr ? data.data() + (addr - data_addr)
             : addr >= relro_addr ? relro.data() + (addr - relro_addr) : ro.data() + (addr - ro_addr);
    };
    [[maybe_unused]] u64 got_addr = data_addr, import_dynamic_addr = data_addr + im.got_size();
    Vec<u8> plt;
    if (!im.empty()) {
        Vec<u8> dynamic = build_dynamic(im, got_addr, img.pie);
        if (dynamic.size() != import_dynamic_size) fatal("internal: the dynamic section was sized wrong");
        std::memcpy(data.data() + im.got_size(), dynamic.data(), dynamic.size());
        plt = build_plt(im, plt_addr, got_addr, image_base + text_off);
    }
    u32 tls_align = 64;
    for (usize i = 0; i < m.globals.size(); ++i)
        if (m.globals[i].tls && glob_live[i]) {
            if (m.globals[i].align > 4096)
                fatal("thread-local '%s' is aligned to %u bytes: ftlc supports at most 4096", m.globals[i].name.c_str(),
                      m.globals[i].align);
            tls_align = max(tls_align, m.globals[i].align);
        }
    align_data(tls_align);
    u64 tls_start = data_addr + data.size(), tls_init_start = 0;
    for (bool zero : {true, false})
        for (usize i = 0; i < m.globals.size(); ++i) {
            auto& g = m.globals[i];
            if (!g.tls || !glob_live[i] || g.zero != zero) continue;
            align_data(g.align);
            glob_addr[i] = data_addr + data.size();
            if (!zero && !tls_init_start) tls_init_start = glob_addr[i];
            if (g.zero) data.resize(data.size() + g.size, 0);
            else data.insert(data.end(), g.data.begin(), g.data.end());
        }
    align_data(tls_align);
    u64 tcb_addr = data_addr + data.size(), tls_size = tcb_addr - tls_start;
    u64 tls_init = tls_init_start ? tcb_addr - tls_init_start : 0;
    glob_addr[img.tcb] = tcb_addr;
    data.resize(data.size() + 64, 0);
    std::memcpy(data.data() + (tcb_addr - data_addr), &tcb_addr, 8);
    u64 tls_image = data_addr + data.size() - (tls_size - tls_init);
    data.resize(data.size() + tls_init, 0);
    GlibcBridge bridge;
    if (glibc_bridge) bridge.reserve(data, data_addr);
#if FTLC_CUDA
#else
    const bool syms = img.debug || img.symbols || debug_env().syms != nullptr;
#endif
    Relative relative;
    u64 relr_addr = 0, rela_addr = 0, dynamic_addr = 0;
    usize dynamic_size = 0;
    if (need.relocates()) {
        Vec<u64> at;
        for (usize i = 0; i < m.globals.size(); ++i) {
            const auto& g = m.globals[i];
            if (g.zero || !glob_live[i]) continue;
            for (auto& r : g.relocs) {
                at.push_back(glob_addr[i] + r.offset);
                if (g.tls) at.push_back(at.back() + tls_init + 64);
            }
            if (tls_info(g)) at.push_back(glob_addr[i]), at.push_back(glob_addr[i] + 16);
            if (callback_table(m, g))
                for (const auto& [f, slot] : m.host_callbacks) at.push_back(glob_addr[i] + slot * 8);
        }
        if (shared_output) {
            // The loader applies these, plainly written for the older ones, and one more to the slot for thread-locals.
            sort(at);
            relative.rela = std::move(at);
            if (!shared_bare) relative.rela.push_back(glob_addr[tls_slot]);
            else if (glob_live[usize(tls_slot)]) fatal("with -nostartfiles nothing makes a thread its thread-locals: the code cannot use errno, malloc and the like");
        } else relative = encode_relative(std::move(at));
        align_data(8);
        relr_addr = data_addr + data.size(), rela_addr = relr_addr + 8 * relative.relr.size();
#if FTLC_CUDA
        dynamic_addr = rela_addr + 24 * relative.rela.size() + 48;
#else
        dynamic_addr = rela_addr + 24 * relative.rela.size() + (syms ? 48 : 40);
#endif
        dynamic_size = 16 * (relative.rela.empty() ? 11 : 14);
        data.resize(data.size() + (dynamic_addr + dynamic_size - relr_addr), 0);
    }
    usize bss = data.size();
    for (int big = 0; big < 2; ++big)
        for (usize i = 0; i < m.globals.size(); ++i) {
            auto& g = m.globals[i];
            if (!g.zero || g.tls || !glob_live[i] || (g.size >= (1u << 20)) != (big == 1)) continue;
            bss = (data_addr + bss + g.align - 1) / g.align * g.align - data_addr;
            glob_addr[i] = data_addr + bss;
            bss += g.size;
        }
#if FTLC_CUDA
    const u64 last_addr = (data_addr + max<usize>(bss, 1) + segment_align - 1) & ~(segment_align - 1);
    if (last) glob_addr[static_cast<usize>(last - m.globals.data())] = last_addr;
#endif
    for (usize i = 0; i < m.globals.size(); ++i) {
        const auto& g = m.globals[i];
        if (g.zero || !glob_live[i]) continue;
        for (auto& r : g.relocs) {
            u64 v = (r.global_index >= 0 ? glob_addr[r.global_index] : str_addr[r.string_index])
                + u64(r.addend);
            std::memcpy(image_at(glob_addr[i]) + r.offset, &v, 8);
        }
    }
    if (shared_output) {
        const Function* fini = nullptr;
        for (const Function* f : m.funcs)
            if (f->is_runtime && f->name == "__ftl_shared_fini") fini = f;
        if (!shared_bare && (!fini || fini->text_pos < 0)) fatal("internal: a shared library without its end");
        Vec<u8> dynamic = build_dynamic(im, got_addr, true, {rela_addr, 24 * relative.rela.size(), image_base + text_off + img.entry,
                                                              shared_bare ? 0 : image_base + text_off + u64(fini->text_pos)});
        std::memcpy(image_at(import_dynamic_addr), dynamic.data(), dynamic.size());
    }
    if (!im.empty()) build_import_relocs(im, got_addr, im.pthread_table < 0 ? 0 : glob_addr[im.pthread_table], plt_addr, image_base + text_off, glob_addr);
    if (!m.host_callbacks.empty())
        for (usize i = 0; i < m.globals.size(); ++i)
            if (glob_live[i] && callback_table(m, m.globals[i]))
                for (const auto& [f, slot] : m.host_callbacks) {
                    u64 entry = image_base + text_off + u64(f->text_pos);
                    if (f->undefined) {
                        auto it = im.index.find(f);
                        entry = it == im.index.end() ? 0 : plt_addr + im.list[it->second].plt_at;
                    }
                    for (const Imports::Entry& e : im.entries)
                        if (e.to == f) entry = plt_addr + e.at;
                    std::memcpy(image_at(glob_addr[i]) + slot * 8, &entry, 8);
                }
    if (tls_init)
        std::memcpy(data.data() + (tcb_addr + 64 - data_addr), data.data() + (tcb_addr - tls_init - data_addr), tls_init);
    for (usize i = 0; i < m.globals.size(); ++i)
        if (glob_live[i] && !m.globals[i].zero && tls_info(m.globals[i])) {
            u64 info[5] = {tls_image, tls_size, tcb_addr, tls_align, tls_init};
            std::memcpy(image_at(glob_addr[i]), info, 40);
            break;
        }
    if (glibc_bridge) bridge.fill(data, data_addr, m, glob_addr, glob_live);
    if (need.relocates()) {
        auto put = [&, to = image_at(relr_addr)](auto... v) mutable { ((std::memcpy(to, &v, 8), to += 8), ...); };
        for (u64 v : relative.relr) put(v);
        for (u64 at : relative.rela) {
            u64 v;
            std::memcpy(&v, image_at(at), 8);
            if (shared_output && !shared_bare && at == glob_addr[tls_slot]) put(at, u64{arch_info.arch == Arch::A64 ? 1030u : 18u}, u64{0});
            else put(at, u64{arch_info.arch == Arch::A64 ? 1027u : 8u}, v);
        }
        u64 no_symbols = rela_addr + 24 * relative.rela.size();
        put(u64{1} << 32 | 1, u64{0}, u64{0}, u64{0}, u64{0});
#if FTLC_CUDA
        put(u64{0});
#else
        if (syms) put(u64{0});
#endif
        constexpr u64 dt_hash = 4, dt_strtab = 5, dt_symtab = 6, dt_strsz = 10, dt_syment = 11;
#if FTLC_CUDA
        put(dt_hash, no_symbols, dt_symtab, no_symbols + 16, dt_syment, u64{24}, dt_strtab, dynamic_addr - 8, dt_strsz, u64{1});
#else
        put(dt_hash, no_symbols, dt_symtab, no_symbols + 16, dt_syment, u64{24}, dt_strtab, syms ? dynamic_addr - 8 : no_symbols + 16, dt_strsz, u64{1});
#endif
        constexpr u64 dt_rela = 7, dt_flags = 30, dt_relrsz = 35, dt_relr = 36, dt_relrent = 37, dt_flags_1 = 0x6ffffffb;
        put(dt_relr, relr_addr, dt_relrsz, u64{8 * relative.relr.size()}, dt_relrent, u64{8});
        if (!relative.rela.empty()) put(dt_rela, rela_addr, dt_rela + 1, u64{24 * relative.rela.size()}, dt_rela + 2, u64{24});
        put(dt_flags, u64{8}, dt_flags_1, u64{0x08000001}, u64{0}, u64{0});
    }
    static_assert(std::endian::native == std::endian::little, "patch32 stores the word's host bytes");
    auto patch32 = [&](u32 at, u32 v) { std::memcpy(img.code + at, &v, 4); };
    auto patch_or = [&](u32 at, u32 bits) {
        u32 w;
        std::memcpy(&w, img.code + at, 4);
        w |= bits;
        std::memcpy(img.code + at, &w, 4);
    };
    auto patch_i32 = [&](u32 at, i64 v, const char* what) {
        if (v != i32(v)) fatal("{} too large for 32-bit addressing", what);
        patch32(at, u32(v));
    };
    const u64 tp = glibc_bridge || (!im.empty() && !shared_output) ? GlibcBridge::thread_pointer(tls_start, tls_align, tcb_addr) : tcb_addr;
    for (const Reloc& r : img.relocs) {
        switch (r.kind) {
            case RelocKind::A64Call26: {
                if (auto it = im.index.find(r.func); it != im.index.end()) {
                    i64 off = i64(plt_off - text_off + im.list[it->second].plt_at) - i64(r.at);
                    if (off >= (i64{1} << 27) || off < -(i64{1} << 27)) fatal("text too large for a64 branches");
                    patch_or(r.at, u32(off >> 2) & 0x3FFFFFF);
                    break;
                }
                if (r.func->text_pos < 0 && r.func->undefined) break;
                if (r.func->text_pos < 0) fatal("internal: call to unemitted function '{}'", r.func->name);
                i64 off = r.func->text_pos - i64(r.at);
                if (off >= (i64{1} << 27) || off < -(i64{1} << 27)) fatal("text too large for a64 branches");
                patch_or(r.at, u32(off >> 2) & 0x3FFFFFF);
                break;
            }
            case RelocKind::A64MovAbs32:
            case RelocKind::A64MovTpOff32: {
                u64 addr = (r.is_string ? str_addr[r.index] : glob_addr[r.index]) + u64(r.addend);
                if (r.kind == RelocKind::A64MovTpOff32 && i64(addr - tp) != i32(addr - tp))
                    fatal("thread-local data too large for 32-bit addressing");
                u32 v = r.kind == RelocKind::A64MovTpOff32 ? u32(addr - tp) : u32(addr);
                if (r.kind == RelocKind::A64MovAbs32 && addr > 0xffffffff) fatal("data segment too large for absolute addressing");
                patch_or(r.at, (v & 0xFFFF) << 5);
                patch_or(r.at + 4, (v >> 16) << 5);
                break;
            }
            case RelocKind::A64Adr21:
            case RelocKind::A64Literal19: {
                i64 off = i64((r.is_string ? str_addr[r.index] : glob_addr[r.index]) + u64(r.addend)) - i64(image_base + text_off + r.at);
                if (off >= (i64{1} << 20) || off < -(i64{1} << 20)) fatal("internal: data too far for adr");
                if (r.kind == RelocKind::A64Literal19 && (off & 3)) fatal("internal: a misaligned literal");
                patch_or(r.at, u32(off & 3) << 29 | (u32(off >> 2) & 0x7FFFF) << 5);
                break;
            }
            case RelocKind::A64TpSub12: {
                // The code subtracts from the thread pointer, which is right for the layout ftlc sets up itself. The
                // loader's block is above, as for A64MovTpOff32, so an importing program's code adds instead.
                constexpr u32 sub_to_add = 0x40000000;
                u64 below = im.empty() || shared_output ? tp - glob_addr[r.index] : glob_addr[r.index] - tp;
                u32 w, before;
                std::memcpy(&w, img.code + r.at, 4);
                std::memcpy(&before, img.code + r.at - 4, 4);
                bool high = w >> 22 & 1;
                if (!im.empty() && !shared_output) before |= sub_to_add, w ^= sub_to_add, std::memcpy(img.code + r.at, &w, 4);
                if (below >> (high || before >> 22 == 0xD1400000u >> 22 ? 24 : 12)) fatal("internal: thread-local data out of range");
                if (u32 nop = 0xD503201Fu; high && below < 4096) std::memcpy(img.code + r.at, &nop, 4);
                else patch_or(r.at, u32(high ? below >> 12 : below & 0xFFF) << 10);
                break;
            }
            case RelocKind::A64AdrPage21:
            case RelocKind::A64Lo12: {
                if constexpr (arch_info.arch != Arch::A64) break;
                u64 addr = (r.is_string ? str_addr[r.index] : glob_addr[r.index]) + u64(r.addend);
                if (r.kind == RelocKind::A64AdrPage21) {
                    i64 pages = i64(addr >> 12) - i64((image_base + text_off + r.at) >> 12);
                    if (pages >= i64{1} << 20 || pages < -(i64{1} << 20)) fatal("data segment too far for adrp");
                    patch_or(r.at, u32(pages & 3) << 29 | (u32(pages >> 2) & 0x7FFFF) << 5);
                    break;
                }
                u32 w;
                std::memcpy(&w, img.code + r.at, 4);
                u32 scale = a64_lo12_scale(w);
                if (addr & ((1u << scale) - 1)) fatal("internal: a misaligned low-12 relocation");
                patch_or(r.at, u32((addr & 0xFFF) >> scale) << 10);
                break;
            }
            case RelocKind::CallRel32: {
                if (auto it = im.index.find(r.func); it != im.index.end()) {
                    i64 entry = i64(plt_off - text_off + im.list[it->second].plt_at);
                    patch_i32(r.at, entry - i64(r.at + 4), "text");
                    break;
                }
                if (r.func->text_pos < 0 && r.func->undefined) break;
                if (r.func->text_pos < 0) fatal("internal: call to unemitted function '{}'", r.func->name);
                patch_i32(r.at, r.func->text_pos - i64(r.at + 4), "text");
                break;
            }
            case RelocKind::CallRel32Off:
                patch_i32(r.at, r.func->text_pos + r.addend - i64(r.at + 4), "text");
                break;
            case RelocKind::ImageOff32:
                patch_i32(r.at, i64((r.is_string ? str_addr[r.index] : glob_addr[r.index]) + u64(r.addend) - image_base),
                          "static data");
                break;
            case RelocKind::FuncTable64: {
                if (r.func->text_pos < 0) fatal("internal: table entry of unemitted function '{}'", r.func->name);
                i64 v = r.func->text_pos - r.addend;
                std::memcpy(img.code + r.at, &v, 8);
                break;
            }
            case RelocKind::TableRel32:
                patch_i32(r.at, r.func->table_pos - i64(r.at + 4), "text");
                break;
            case RelocKind::ImageMark: {
                u64 rela_end = rela_addr + 24 * relative.rela.size();
                u64 relro_start = arch_info.arch == Arch::A64 ? relro_addr : relro_addr & ~(page - 1);
                u64 to[] = {0, relr_addr, rela_addr, rela_addr, rela_end, relro_start, relro_addr + relro.size()};
                if constexpr (arch_info.arch == Arch::A64) {
                    i64 pages = i64(to[r.index] >> 12) - i64((text_off + r.at) >> 12);
                    patch_or(r.at, u32(pages & 3) << 29 | (u32(pages >> 2) & 0x7FFFF) << 5);
                    patch_or(r.at + 4, u32(to[r.index] & 0xFFF) << 10);
                } else {
                    patch_i32(r.at, i64(to[r.index]) - i64(text_off + r.at + 4), "image");
                }
                break;
            }
            case RelocKind::FuncAbs32:
            case RelocKind::TableAbs32: {
                i64 pos = r.kind == RelocKind::FuncAbs32 ? r.func->text_pos : r.func->table_pos;
                if (pos < 0) fatal("internal: table entry of unemitted function '{}'", r.func->name);
                patch_i32(r.at, i64(image_base + text_off + u64(pos)), "text");
                break;
            }
            case RelocKind::Abs32Code:
                if (img.pie)
                    fatal("an asm block uses the absolute address of a label, which -pie does not allow: make it rip-relative or "
                          "link with -no-pie");
                patch_i32(r.at, i64(image_base + text_off + u64(r.addend)), "text");
                break;
            case RelocKind::TpOff32:
            case RelocKind::Rel32:
            case RelocKind::Abs32: {
                u64 addr = (r.is_string ? str_addr[r.index] : glob_addr[r.index]) + u64(r.addend);
                if (r.kind == RelocKind::Rel32) {
                    i64 rel = i64(addr - (image_base + text_off + r.at + 4));
                    if (rel != i32(rel))
                        fatal("static data too large: an object lies more than 2 GiB from the code (rip-relative "
                              "addressing of the small code model)");
                    patch32(r.at, u32(rel));
                    break;
                }
                if (r.kind == RelocKind::TpOff32) {
                    patch_i32(r.at, i64(addr - tcb_addr), "thread-local data");
                    break;
                }
                if (addr > 0x7fffffff) fatal("data segment too large for absolute addressing");
                patch32(r.at, u32(addr));
                break;
            }
        }
    }
#if defined(FTL_OS_WINDOWS)
    Vec<Pair<const char*, String>> debug;
    if (img.debug) debug = dwarf_sections(img, image_base + text_off, m, glob_addr);
    auto view = [](const void* p, usize n) { return StringView(static_cast<const char*>(p), n); };
    write_pe(path, img, m, image_base,
                    {{".text", image_base + text_off, view(img.code, img.code_size), img.code_size, 0x60000020},
                     {".rdata", ro_addr, view(ro.data(), ro.size()), ro.size(), 0x40000040},
                     {".data", data_addr, view(data.data(), data.size()), max<usize>(bss, 1), 0xC0000040}},
                    glob_addr, debug);
#else
#if FTLC_CUDA
    const usize ro_size = ro.size() + lent.size();
#endif
    Vec<u8> out(text_off, 0), tail;
    auto put = [&](usize at, auto... v) { ((std::memcpy(&out[at], &v, sizeof v), at += sizeof v), ...); };
    const u8 ident[16] = {0x7f, 'E', 'L', 'F', 2, 1, 1, 0};
    std::memcpy(out.data(), ident, 16);
    put(16, u16(img.pie ? 3 : 2), u16{arch_info.elf_machine}, u32{1}, u64{shared_output ? 0 : image_base + text_off + img.entry}, u64{64});
    put(52, u16{64}, u16{56}, headers);
    constexpr u32 pt_load = 1, pt_dynamic = 2, pt_interp = 3, pt_phdr = 6, pt_tls = 7, pt_gnu_stack = 0x6474e551,
                  pt_gnu_relro = 0x6474e552, pf_x = 1, pf_w = 2, pf_r = 4;
    usize ph = 64;
    auto segment = [&](u32 type, u32 flags, u64 off, u64 addr, u64 file_size, u64 mem_size, u64 align) {
        put(ph, type, flags, off, addr, addr, file_size, mem_size, align);
        ph += 56;
    };
    if (glibc_bridge) bridge.segments(segment, data_off - data_addr, tls_start, tls_size, tls_align);
    if (img.pie || !im.empty()) segment(pt_phdr, pf_r, 64, image_base + 64, headers * 56, headers * 56, 8);
    if (!im.empty() && !shared_output)
        segment(pt_interp, pf_r, meta_off, image_base + meta_off, elf_interpreter.size() + 1,
                elf_interpreter.size() + 1, 1);
    segment(pt_load, pf_r | pf_x, 0, image_base, text_end, text_end, segment_align);
#if FTLC_CUDA
    segment(pt_load, pf_r, ro_off, ro_addr, ro_size, ro_size, segment_align);
#else
    segment(pt_load, pf_r, ro_off, ro_addr, ro.size(), ro.size(), segment_align);
#endif
    if (!relro.empty()) segment(pt_load, pf_r | pf_w, relro_off, relro_addr, relro.size(), relro.size(), segment_align);
    segment(pt_load, pf_r | pf_w, data_off, data_addr, data.size(), max<usize>(bss, 1), segment_align);
    // An importing program has the loader's dynamic section, which leaves out these relocations and the read-only part:
    // the start code sees to both, as it does with no loader, and only after the loader would have.
    if (dynamic_size && im.empty())
        segment(pt_dynamic, pf_r | pf_w, data_off + (dynamic_addr - data_addr), dynamic_addr, dynamic_size, dynamic_size, 8);
    if (!im.empty())
        segment(pt_dynamic, pf_r | pf_w, data_off + im.got_size(), import_dynamic_addr, import_dynamic_size,
                import_dynamic_size, 8);
    // The loader reserves and initialises this block below the thread pointer it hands us. ftlc's own
    // offsets count down from the end of the block, which is where the thread pointer lands, so they are
    // already the local-exec offsets glibc computes -- provided the block keeps its alignment padding.
    // Giving p_filesz == p_memsz spares us ELF's rule that the initialised part must come first.
    if (shared_output) segment(pt_tls, pf_r, 0, 0, 0, 8, 8);
    else if (!im.empty() && tls_size)
        segment(pt_tls, pf_r, data_off + (tls_start - data_addr), tls_start, tls_size, tls_size, tls_align);
    if (!relro.empty() && im.empty()) segment(pt_gnu_relro, pf_r, relro_off, relro_addr, relro.size(), relro.size(), 1);
#if FTLC_CUDA
    const usize last_header = ph;
    if (last) ph += 56;
#endif
    segment(pt_gnu_stack, pf_r | pf_w, 0, 0, 0, 0, 16);
#if FTLC_CUDA
    append_symbols(out, tail, data_off + data.size(), img, m,
                   {image_base, text_off, data_off, data.size(), max<usize>(bss, data.size()), data_addr, ro_off,
                    ro_size, ro_addr, relro_off, relro.size(), relro_addr, dynamic_size, &glob_addr, &glob_live, last_addr, last ? last->lent.size() : 0, segment_align},
                   img.debug || img.symbols || debug_env().syms != nullptr);
#else
    if (syms && !shared_output)
        append_symbols(out, tail, data_off + data.size(), img, m,
                       {image_base, text_off, data_off, data.size(), max<usize>(bss, data.size()), data_addr, ro_off,
                        ro.size(), ro_addr, relro_off, relro.size(), relro_addr, dynamic_size, &glob_addr, &glob_live});
#endif
    if (shared_output) {
        // Loading takes none of this, but linking with the library does: the sections of its symbols.
        while ((data_off + data.size() + tail.size()) % 8) tail.push_back(0);
        const usize names_at = data_off + data.size() + tail.size();
        static constexpr char names[] = "\0.text\0.dynsym\0.dynstr\0.hash\0.dynamic\0.shstrtab";
        tail.insert(tail.end(), names, names + sizeof names);
        while ((data_off + data.size() + tail.size()) % 8) tail.push_back(0);
        const u64 at = data_off + data.size() + tail.size();
        auto put_v = [&](auto... v) { (tail.insert(tail.end(), reinterpret_cast<const u8*>(&v), reinterpret_cast<const u8*>(&v) + sizeof v), ...); };
        auto section = [&](StringView name, u32 type, u64 flags, u64 addr, u64 off, u64 size, u32 link, u32 info, u64 align, u64 entry) {
            u32 n = name.empty() ? 0 : u32(StringView(names, sizeof names).find(name));
            put_v(n, type, flags, addr, off, size, link, info, align, entry);
        };
        const u64 nsym = im.list.size() + im.exports.size() + 1, hash = im.hash_at, syms_at = im.dynsym_at;
        section("", 0, 0, 0, 0, 0, 0, 0, 0, 0);
        section(".text", 1, 6, image_base + text_off, text_off, text_end - text_off, 0, 0, 16, 0);
        section(".dynsym", 11, 2, syms_at, syms_at, nsym * 24, 3, 1, 8, 24);
        section(".dynstr", 3, 2, im.dynstr_at, im.dynstr_at, im.dynstr_size, 0, 0, 1, 0);
        section(".hash", 5, 2, hash, hash, syms_at - hash, 2, 0, 8, 4);
        section(".dynamic", 6, 3, import_dynamic_addr, data_off + im.got_size(), import_dynamic_size, 3, 0, 8, 16);
        section(".shstrtab", 3, 0, 0, names_at, sizeof names, 0, 0, 1, 0);
        std::memcpy(out.data() + 40, &at, 8);
        const u16 shape[3] = {64, 7, 6};
        std::memcpy(out.data() + 58, shape, 6);
    }
    const u8 pad[16] = {};
    auto bytes = [](const void* p, usize n) { return StringView(static_cast<const char*>(p), n); };
    // `out` is sized to text_off and already holds the headers; the import metadata sits between them.
    if (!im.empty()) std::memcpy(out.data() + meta_off, im.meta.data(), im.meta.size());
#if FTLC_CUDA
    const usize cpu_end = data_off + data.size() + tail.size(), last_off = last ? last_offset(cpu_end, segment_align) : cpu_end;
    if (last) ph = last_header, segment(pt_load, pf_r, last_off, last_addr, last->lent.size(), last->lent.size(), segment_align);
    tail.resize(tail.size() + last_off - cpu_end, 0);
    const StringView cpu[] = {bytes(out.data(), out.size()), bytes(img.code, img.code_size),
                              bytes(pad, plt_off ? plt_off - (text_off + img.code_size) : 0), bytes(plt.data(), plt.size()), bytes(pad, ro_off - text_end), bytes(ro.data(), ro.size()), lent,
                              bytes(pad, relro_off - ro_off - ro_size), bytes(relro.data(), relro.size()), bytes(pad, data_off - relro_off - relro.size()),
                              bytes(data.data(), data.size()), bytes(tail.data(), tail.size())};
    const bool exchangeable = last && m.key != Hash128{};
    const Trailer trailer = exchangeable ? make_trailer(m.key, cpu, last_off) : Trailer{};
    write_output_file(path, {cpu[0], cpu[1], cpu[2], cpu[3], cpu[4], cpu[5], cpu[6], cpu[7], cpu[8], cpu[9], cpu[10], cpu[11], last ? last->lent : StringView(),
                             exchangeable ? bytes(&trailer, sizeof trailer) : StringView()}, true);
#else
    write_output_file(path,
                      {bytes(out.data(), out.size()), bytes(img.code, img.code_size),
                       bytes(pad, plt_off ? plt_off - (text_off + img.code_size) : 0),
                       bytes(plt.data(), plt.size()), bytes(pad, ro_off - text_end),
                       bytes(ro.data(), ro.size()), bytes(pad, relro_off - ro_off - ro.size()),
                       bytes(relro.data(), relro.size()), bytes(pad, data_off - relro_off - relro.size()),
                       bytes(data.data(), data.size()), bytes(tail.data(), tail.size())},
                      true);
#endif
#endif
}

String object_file(const String& payload) {
    const char shstr[] = "\0.ftlc.tu\0.shstrtab";
    u64 data = 64, strtab = data + payload.size(), shoff = (strtab + sizeof shstr + 7) & ~u64{7};
    String out;
    out.reserve(shoff + 3 * 64);
    auto put = [&](auto... v) { (put_le(out, v), ...); };
    out +=
        "\x7f"
        "ELF";
    out += '\x02', out += '\x01', out += '\x01', out += '\0';
    out.append(8, '\0');
    put(u16{1}, u16{arch_info.elf_machine}, u32{1}, u64{0}, u64{0}, shoff, u32{0});
    put(u16{64}, u16{0}, u16{0}, u16{64}, u16{3}, u16{2});
    out += payload;
    out.append(shstr, sizeof shstr);
    out.append(shoff - out.size(), '\0');
    auto section = [&](u32 name, u32 type, u64 off, u64 size) {
        put(name, type, u64{0}, u64{0}, off, size, u32{0}, u32{0}, u64{1}, u64{0});
    };
    out.append(64, '\0');
    section(1, 1, data, payload.size());
    section(10, 3, strtab, sizeof shstr);
    return out;
}

StringView object_unit_section(StringView o) {
    if (o.size() < 64
        || !o.starts_with("\x7f"
                          "ELF")
        || get_le<u16>(o, 16) != 1)
        return {};
    u64 shoff = get_le<u64>(o, 40);
    u16 shnum = get_le<u16>(o, 60), shstrndx = get_le<u16>(o, 62);
    if (shoff > o.size() || u64{shnum} * 64 > o.size() - shoff || shstrndx >= shnum) return {};
    auto sh = [&](u32 k, u32 field) { return shoff + u64{k} * 64 + field; };
    u64 str_off = get_le<u64>(o, sh(shstrndx, 24));
    for (u32 k = 1; k < shnum; ++k) {
        u64 name = str_off + get_le<u32>(o, sh(k, 0)), off = get_le<u64>(o, sh(k, 24)),
            size = get_le<u64>(o, sh(k, 32));
        if (name < o.size() && o.substr(name).starts_with(StringView(".ftlc.tu\0", 9)) && off <= o.size()
            && size <= o.size() - off)
            return o.substr(off, size);
    }
    return {};
}

}
