// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include "driver/shared_lib.h"

#include <cstdio>
#include <cstring>

namespace Ftl {

namespace {

template <class T> bool take(StringView s, usize at, T& out) {
    if (at + sizeof(T) > s.size()) return false;
    std::memcpy(&out, s.data() + at, sizeof(T));
    return true;
}

StringView cstr_at(StringView s, usize at) {
    if (at >= s.size()) return {};
    usize end = s.find('\0', at);
    return s.substr(at, (end == StringView::npos ? s.size() : end) - at);
}

}  // namespace

// Reads what the linker needs from an ELF shared object: the name to record as DT_NEEDED, and the
// symbols it defines, so a call that nothing on the command line defines can be bound to one of them.
bool read_shared_library(const char* path, StringView image, SharedLib& out) {
    if (image.size() < 64 || image.substr(0, 4) != StringView("\x7f" "ELF", 4)) return false;
    u16 type = 0, machine = 0, shentsize = 0, shnum = 0, shstrndx = 0;
    u64 shoff = 0;
    if (!take(image, 16, type) || !take(image, 18, machine) || !take(image, 40, shoff)
        || !take(image, 58, shentsize) || !take(image, 60, shnum) || !take(image, 62, shstrndx))
        return false;
    constexpr u16 et_dyn = 3;
    // A library for another architecture is not this program's: cross-compiling finds plenty of those.
    if (type != et_dyn || machine != arch_info.elf_machine) return false;
    if (!shoff || !shnum || shentsize < 64) return false;

    // Section headers: find .dynsym (and its string table through sh_link) and .dynamic.
    auto section = [&](u16 k, u32& sh_type, u32& sh_link, u64& sh_offset, u64& sh_size, u64& sh_entsize) {
        usize at = usize(shoff) + usize(k) * shentsize;
        return take(image, at + 4, sh_type) && take(image, at + 24, sh_offset) && take(image, at + 32, sh_size)
            && take(image, at + 40, sh_link) && take(image, at + 56, sh_entsize);
    };
    constexpr u32 sht_dynsym = 11, sht_dynamic = 6, sht_strtab = 3;
    u64 sym_off = 0, sym_size = 0, sym_entsize = 0, str_off = 0, str_size = 0, dyn_off = 0, dyn_size = 0;
    for (u16 k = 0; k < shnum; ++k) {
        u32 sh_type = 0, sh_link = 0;
        u64 sh_offset = 0, sh_size = 0, sh_entsize = 0;
        if (!section(k, sh_type, sh_link, sh_offset, sh_size, sh_entsize)) return false;
        if (sh_type == sht_dynsym) {
            sym_off = sh_offset, sym_size = sh_size, sym_entsize = sh_entsize ? sh_entsize : 24;
            u32 t = 0, l = 0;
            u64 o = 0, z = 0, e = 0;
            if (sh_link < shnum && section(u16(sh_link), t, l, o, z, e) && t == sht_strtab) str_off = o, str_size = z;
        } else if (sh_type == sht_dynamic) {
            dyn_off = sh_offset, dyn_size = sh_size;
        }
    }
    if (!sym_off || !str_off) return false;

    // DT_SONAME names the library at run time; a path on the command line must not end up in DT_NEEDED.
    StringView strings = image.substr(usize(str_off), usize(str_size));
    for (usize at = usize(dyn_off); dyn_size && at + 16 <= usize(dyn_off + dyn_size); at += 16) {
        u64 tag = 0, val = 0;
        if (!take(image, at, tag) || !take(image, at + 8, val)) break;
        if (!tag) break;
        constexpr u64 dt_soname = 14;
        if (tag == dt_soname && val < strings.size()) out.soname = String(cstr_at(strings, usize(val)));
    }
    if (out.soname.empty()) {
        StringView base(path);
        out.soname = String(base.substr(base.rfind('/') + 1));
    }

    for (usize at = usize(sym_off); at + usize(sym_entsize) <= usize(sym_off + sym_size); at += usize(sym_entsize)) {
        u32 st_name = 0;
        u8 st_info = 0;
        u16 st_shndx = 0;
        if (!take(image, at, st_name) || !take(image, at + 4, st_info) || !take(image, at + 6, st_shndx)) break;
        if (!st_name || !st_shndx) continue;  // unnamed, or undefined in this library too
        u8 bind = st_info >> 4, kind = st_info & 0xf;
        constexpr u8 stb_local = 0, stt_func = 2, stt_object = 1, stt_notype = 0, stt_gnu_ifunc = 10;
        if (bind == stb_local) continue;
        if (kind != stt_func && kind != stt_object && kind != stt_notype && kind != stt_gnu_ifunc) continue;
        StringView name = cstr_at(strings, st_name);
        // Versioned names are spelled "sym@VERSION" or "sym@@VERSION" in .dynsym; the plain name binds
        // to whichever version the library marks default.
        if (usize at_sign = name.find('@'); at_sign != StringView::npos) name = name.substr(0, at_sign);
        if (!name.empty()) out.symbols.insert(String(name));
    }
    return !out.symbols.empty();
}

const SharedLib* shared_lib_defining(StringView name) {
    for (const SharedLib& l : linked_shared_libs)
        if (l.symbols.contains(String(name))) return &l;
    return nullptr;
}

}  // namespace Ftl
