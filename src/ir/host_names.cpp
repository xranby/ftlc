// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include "ir/builder.h"
#include "ir/lower.h"

namespace Ftl::IR {

static bool narrow_pointer(const Type* t) { return target_ptr_size == 4 && t->kind == TypeKind::Ptr; }

// What an entry called by a library needs of the program: `enter` is called first, for a thread ftlc may not know, and
// `uncaught` if the function leaves the exception flag set, since the library would not see it.
struct EntryNeeds {
    Function *enter = nullptr, *uncaught = nullptr;
    i64 flag = -1;
};

// An entry to f with the system's convention.
static Function* host_wrapper(Function* f, const Func* src, const EntryNeeds& needs = {}) {
    Function* w = arena().make<Function>();
    w->name = "__ftl_export." + f->name;
    w->params = f->params, w->ret_ty = f->ret_ty, w->ret_bool = f->ret_bool;
    IRBuilder b(*w, w->new_block());
    ThinVec<Inst*> args;
    for (usize k = 0; k < f->params.size(); ++k) {
        constexpr bool dirty = target_os_linux || target_os_windows;
        bool narrow = (arch_info.arch == Arch::A64 || dirty) && f->params[k] == Ty::I32;
        const bool pointer = k < src->ty->params.size() && narrow_pointer(src->ty->params[k]);
        Inst* arg = w->new_inst(Op::Arg, narrow ? w->params[k] = Ty::I64 : pointer ? w->params[k] = Ty::I32 : f->params[k]);
        arg->imm = i64(k);
        w->blocks[0]->insert_at(k, arg);
        if (narrow) arg = b.make(Op::Trunc, Ty::I32, {arg});
        else if (pointer) arg = b.make(Op::ZExt, Ty::I64, {arg});
        // Nor does the caller extend an argument narrower than that, except by the convention of macOS.
        const Type* t = k < src->ty->params.size() ? src->ty->params[k] : nullptr;
        // The system's va_list, or the address of one an entry made of a variadic function's arguments.
        if (target_os_linux && (t ? t->va_list : src->va != nullptr))
            arg = b.make(Op::Or, Ty::I64, {arg, b.constant(Ty::I64, INT64_MIN)});
        if (t && dirty && t->is_integer() && t->size < 4)
            arg = b.make(t->size == 1 ? (t->is_unsigned() ? Op::ZExt8 : Op::SExt8) : t->is_unsigned() ? Op::ZExt16 : Op::SExt16,
                         Ty::I32, {arg});
        args.push_back(arg);
    }
    if (needs.enter) b.make(Op::Call, Ty::None)->callee = needs.enter;
    Inst* call = b.make(Op::Call, f->ret_ty);
    call->callee = f;
    for (Inst* arg : args) call->ops.push_back(arg);
    Block* end = w->blocks[0];
    if (needs.uncaught && needs.flag >= 0 && src->may_throw) {
        Inst* flag = b.make(Op::GlobalAddr, Ty::I64);
        flag->imm = needs.flag;
        Inst* set = b.make(Op::Load, Ty::I32, {flag});
        set->mem = Ty::I32;
        Block *thrown = w->new_block(), *done = w->new_block();
        b.branch(b.cmp(Op::Ne, set, b.constant(Ty::I32, 0)), thrown, done);
        IRBuilder t(*w, thrown);
        t.make(Op::Call, needs.uncaught->ret_ty)->callee = needs.uncaught;
        t.make(Op::Unreachable, Ty::None);
        end = done;
    }
    IRBuilder last(*w, end);
    if (narrow_pointer(src->ty->base)) w->ret_ty = Ty::I32, call = last.make(Op::Trunc, Ty::I32, {call});
    if (f->ret_ty == Ty::None) last.make(Op::Ret, Ty::None);
    else last.make(Op::Ret, Ty::None, {call});
    return w;
}

#if defined(FTL_OS_LINUX)
namespace {
static StringView vector_lanes(const StructDef* sd);
}

// The size of a vector the system passes in one register, or 0 for what is no such vector.
static u32 vector_size(const Type* t) {
    return t->is_struct() && t->sd && !vector_lanes(t->sd).empty() && (t->size == 8 || t->size == 16) ? t->size : 0;
}

// How many floats, doubles or vectors of one size a type is made of: 0 when it holds anything else, or more than the four
// that arm64 passes in floating-point registers.
static u32 float_members(const Type* t, u32& of) {
    if (u32 v = vector_size(t); v || t->is_float()) {
        const u32 key = v ? 100 + v : t->size;
        if (of && of != key) return 0;
        of = key;
        return 1;
    }
    if (t->kind == TypeKind::Array) {
        u32 n = t->count > 0 && t->count <= 4 ? float_members(t->base, of) : 0;
        return n * u32(t->count) <= 4 ? n * u32(t->count) : 0;
    }
    if (!t->is_struct() || !t->sd) return 0;
    u32 n = 0;
    for (const BaseSpec& b : t->sd->bases) {
        if (b.ty->empty_class()) continue;
        u32 k = float_members(b.ty, of);
        if (!k) return 0;
        n += k;
    }
    for (const Field& f : t->sd->fields) {
        u32 k = f.bit_width ? 0 : float_members(f.ty, of);
        if (!k) return 0;
        n = t->sd->is_union ? max(n, k) : n + k;
    }
    return n <= 4 ? n : 0;
}

// Notes which 8-byte words of a type of up to 16 bytes hold integers and which hold anything, as the x86-64 convention
// passes each word in a register of its kind. False if a member is not aligned, which puts the whole in memory.
static bool word_classes(const Type* t, u32 at, HostParam& p) {
    if (t->kind == TypeKind::Array) {
        for (i64 k = 0; k < t->count; ++k)
            if (!word_classes(t->base, at + u32(k) * t->base->size, p)) return false;
        return true;
    }
    if (u32 v = vector_size(t)) {
        if (at % v) return false;
        p.used |= u8(1 << at / 8), p.vector |= v == 16;
        return true;
    }
    if (t->is_struct() && t->sd) {
        for (const BaseSpec& b : t->sd->bases)
            if (!word_classes(b.ty, at + b.offset, p)) return false;
        for (const Field& f : t->sd->fields) {
            if (!f.ty->size) continue;
            if (!f.bit_width) {
                if (!word_classes(f.ty, at + f.offset, p)) return false;
                continue;
            }
            u32 bit = (at + f.offset) * 8 + f.bit_offset;
            for (u32 w = bit / 64; w <= (bit + f.bit_width - 1) / 64; ++w) p.ints |= u8(1 << w), p.used |= u8(1 << w);
        }
        return true;
    }
    if (at % max<u32>(t->align, 1)) return false;
    const u8 word = u8(1 << at / 8);
    p.used |= word;
    if (!t->is_float()) p.ints |= word;
    return true;
}

// Whether the system lays a type out as ftlc does: not one of ftlc's own library, but for __int128 and small vectors, nor
// one with virtual functions or bases. `by_address` is set for a class with a copy constructor or destructor of its own,
// which C++ passes and returns by address.
static bool known_layout(const Type* t, bool& by_address) {
    t = t->elem();
    if (!t->is_struct()) return t->size <= 8 && t->kind != TypeKind::Ref;
    if (!t->sd || t->sd->polymorphic || !t->sd->vbases.empty()) return false;
    if (vector_size(t)) return true;
    StringView tag = interner().name(t->sd->name);
    if (tag == "__ftl_i128") return true;
    // The system's string and vector, see src/rt/prelude/host_layout.hpp.
    if (tag.starts_with("__ftl_hstr") || tag.starts_with("__ftl_hvec")) return by_address = true;
    if (tag == "__ftl_hsv") return true;
    if (tag.starts_with("__ftl_") || t->is_owning()) return false;
    if (!trivially_copyable(const_cast<Type*>(t)) || (t->sd->dtor && !t->sd->dtor->defaulted)) {
        if (!t->sd->user_class) return false;
        by_address = true;
    }
    return std::ranges::all_of(t->sd->bases, [&](const BaseSpec& b) { return known_layout(b.ty, by_address); })
        && std::ranges::all_of(t->sd->fields, [&](const Field& f) { return known_layout(f.ty, by_address); });
}

// How the system passes a type or returns it. False if ftlc cannot.
static bool host_param(const Type* t, bool result, HostParam& p) {
    if (t->is_float()) p.kind = HostParam::Float;
    if (!t->is_aggregate()) return t->size <= 8 || t->kind == TypeKind::Void;
    bool by_address = false;
    if (!t->is_struct() || !t->size || !known_layout(t, by_address)) return false;
    if (by_address && !result) return p.by_address = true;
    p.kind = HostParam::Struct, p.size = t->size;
    if (by_address) return p.memory = true;
    if (arch_info.arch == Arch::X64) {
        p.align = t->align;
        p.memory = t->size > 16 || !word_classes(t, 0, p);
        // A vector shares its register with nothing.
        return !(p.vector && !p.memory && p.ints) && !(p.memory && !result && p.align > 16);
    }
    p.align = vector_size(t) ? t->size : 1;
    for (const BaseSpec& b : t->sd->bases) p.align = max(p.align, b.ty->align);
    for (const Field& m : t->sd->fields) p.align = max(p.align, max(m.ty->align, m.align));
    if (interner().name(t->sd->name) == "__ftl_i128") p.align = 16;
    u32 of = 0, n = float_members(t, of);
    if (n && n * (of % 100) == t->size) p.floats = u8(n);
    p.memory = !p.floats && t->size > 16;
    return true;
}

// How the system would call f. Returns the type ftlc cannot pass, if there is one.
static const Type* host_abi(const Func* f, HostAbi& abi) {
    if (!host_param(f->ty->base, true, abi.ret)) return f->ty->base;
    abi.structs = abi.ret.kind == HostParam::Struct;
    for (usize k = f->hidden; k < f->ty->params.size(); ++k) {
        const Type* t = f->ty->params[k];
        if (t->kind == TypeKind::Ref && t->copy_in) t = t->base;
        if (!host_param(t, false, abi.params.emplace_back())) return t;
        abi.structs |= abi.params.back().kind == HostParam::Struct;
    }
    abi.variadic = f->ty->variadic;
    return nullptr;
}

// Records how an import passes structs, and rejects what a call to it could not pass right.
static void check_import(Module& mod, const Function* irf, const Func* f) {
    HostAbi abi;
    if (const Type* t = host_abi(f, abi))
        fatal(f->loc, "'{}' is in a shared library, and FTLC cannot {} '{}' by value there: call it through a C function "
              "of the library that takes a pointer", irf->name, t == f->ty->base ? "take a result of" : "pass", Types::display(t));
    const bool only_result = std::ranges::none_of(abi.params, [](const HostParam& p) { return p.kind == HostParam::Struct; });
    if (abi.structs && abi.variadic && !(arch_info.arch == Arch::X64 && only_result))
        fatal(f->loc, "'{}' is in a shared library, and FTLC cannot call a variadic function there that also passes "
              "a struct by value, or on arm64 returns one", irf->name);
    // The address of a large result goes first there too.
    if (abi.variadic && abi.ret.memory) abi.structs = false;
    if (abi.structs || abi.variadic) mod.host_abis[irf] = std::move(abi);
}

// The name a function has in a shared library.
static StringView host_symbol(const Program& prog, const Func* f) {
    auto it = prog.host_symbols.find(f);
    return it != prog.host_symbols.end() ? StringView(it->second) : interner().name(f->name);
}

// What a library calls for a function it is given: a bridge, if it lays out the parameters otherwise.
static const Func* host_target(const Program& prog, const Func* f) {
    while (f->link) f = f->link;
    auto it = prog.fn_bridges.find(f);
    return it != prog.fn_bridges.end() ? it->second : f;
}

static bool is_code_pointer(const Type* t) { return t->kind == TypeKind::Ptr && t->base->kind == TypeKind::Func; }

// Whether a library can call f, through an entry of its own, and how it would.
static bool host_callable(const Func* f, HostAbi* how = nullptr) {
    HostAbi abi;
    if (!f->body || (f->va != nullptr) != f->ty->variadic || f->hidden != f->ty->base->is_aggregate() || host_abi(f, abi)) return false;
    if (how) *how = std::move(abi);
    return true;
}
#endif

void lower_host_names(const Program& prog, Module& mod, Function* (*irf_of)(const Func*)) {
    Vec<Pair<Function*, const Func*>> named;
    for (const auto& [f, names] : prog.host_names)
        if (Function* irf = irf_of(f)) named.push_back({irf, f});
    sort(named, [](const auto& a, const auto& b) { return a.first->name < b.first->name; });
    auto text = [](u32 sym) { return String(interner().name(sym - 1)); };
    for (auto [irf, f] : named) {
        const Array<u32, 3>& names = prog.host_names.at(f);
        auto number = [](const Type* t) { return t->is_scalar() && t->size <= 8; };
        bool numbers =
            (f->ty->base->kind == TypeKind::Void || number(f->ty->base)) && std::ranges::all_of(f->ty->params, number);
#if defined(FTL_OS_LINUX)
        if (!f->va && !f->body) check_import(mod, irf, f), numbers = true;
#endif
        if (f->va || !numbers)
            fatal(f->loc, "'{}' is imported or exported: its parameters and result must be numbers or pointers",
                  irf->name);
        if constexpr (target_os_unix) {
            auto code = [](const Type* t) { return t->kind == TypeKind::Ptr && t->base->kind == TypeKind::Func; };
            if (!target_os_linux && any_of(f->ty->params, code))
                fatal(
                    f->loc,
                    "'{}' is named to the host: a function pointer of FTLC's is no address the host can call: "
                    "declare the parameter void* and pass the address the system finds for a function with "
                    "export_name ({})",
                    irf->name, arch_info.arch == Arch::A64 ? "dlsym" : "GetProcAddress");
            for (int left[2] = {8, 8}; const Type* t : f->ty->params)
                if (arch_info.arch == Arch::A64 && !target_os_linux && --left[t->is_float()] < 0 && t->size < 8)
                    fatal(
                        f->loc, "'{}' is named to the host: a parameter passed on the stack must have 8 bytes",
                        irf->name);
        }
        if (!f->body && (names[0] || names[1])) {
            mod.host_imports[irf] = {names[0] ? text(names[0]) : String("env"), names[1] ? text(names[1]) : irf->name};
            for (usize k = 0; k < f->ty->params.size(); ++k)
                if (narrow_pointer(f->ty->params[k])) irf->params[k] = Ty::I32;
            if (narrow_pointer(f->ty->base)) irf->ret_ty = Ty::I32;
        }
        if (f->body && names[2]) {
            Function* w = host_wrapper(irf, f);
            mod.funcs.push_back(w);
            mod.host_exports.push_back({w, text(names[2])});
        }
    }
}

}
