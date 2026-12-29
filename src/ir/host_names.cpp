// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include "ir/builder.h"
#include "ir/lower.h"

namespace Ftl::IR {

static Function* host_wrapper(Function* f, const Func* src) {
    Function* w = arena().make<Function>();
    w->name = "__ftl_export." + f->name;
    w->params = f->params, w->ret_ty = f->ret_ty, w->ret_bool = f->ret_bool;
    IRBuilder b(*w, w->new_block());
    ThinVec<Inst*> args;
    for (usize k = 0; k < f->params.size(); ++k) {
        bool narrow = (arch_info.arch == Arch::A64 || target_os_linux) && f->params[k] == Ty::I32;
        Inst* arg = w->new_inst(Op::Arg, narrow ? w->params[k] = Ty::I64 : f->params[k]);
        arg->imm = i64(k);
        w->blocks[0]->insert_at(k, arg);
        if (narrow) arg = b.make(Op::Trunc, Ty::I32, {arg});
        // Nor does the caller extend an argument narrower than that on Linux, or not by its convention.
        if (const Type* t = src->ty->params[k]; target_os_linux && t->is_integer() && t->size < 4)
            arg = b.make(t->size == 1 ? (t->is_unsigned() ? Op::ZExt8 : Op::SExt8) : t->is_unsigned() ? Op::ZExt16 : Op::SExt16,
                         Ty::I32, {arg});
        args.push_back(arg);
    }
    Inst* call = b.make(Op::Call, f->ret_ty);
    call->callee = f;
    for (Inst* arg : args) call->ops.push_back(arg);
    if (f->ret_ty == Ty::None) b.make(Op::Ret, Ty::None);
    else b.make(Op::Ret, Ty::None, {call});
    return w;
}

#if defined(FTL_OS_LINUX)
// How many floats, or how many doubles, a type is made of: 0 when it holds anything else, or more than the four
// that arm64 passes in floating-point registers.
static u32 float_members(const Type* t, TypeKind& of) {
    if (t->is_float()) {
        if (of != TypeKind::Void && of != t->kind) return 0;
        of = t->kind;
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

// A class with a destructor of its own is passed by reference whatever the destructor does.
static bool has_destructor(const Type* t) {
    t = t->elem();
    if (!t->is_struct() || !t->sd) return false;
    return (t->sd->dtor && !t->sd->dtor->defaulted)
        || any_of(t->sd->bases, [](const BaseSpec& b) { return has_destructor(b.ty); })
        || any_of(t->sd->fields, [](const Field& f) { return has_destructor(f.ty); });
}

// Records how an import passes structs, and rejects what a call to it could not pass right.
static void check_import(Module& mod, const Function* irf, const Func* f) {
    auto name = [&] { return StringView(irf->name); };
    auto param = [&](const Type* t, bool result) {
        HostParam p;
        if (t->is_float()) p.kind = HostParam::Float;
        if (!t->is_aggregate()) return p;
        const StringView tag = t->is_struct() && t->sd ? interner().name(t->sd->name) : StringView();
        const bool plain = t->is_struct() && t->sd && t->size && !tag.starts_with("__ftl_")
            && trivially_copyable(const_cast<Type*>(t)) && !has_destructor(t);
        // On x86-64 a large result is returned the way ftlc returns every struct, so that much works there.
        if (!plain || (arch_info.arch != Arch::A64 && !(result && t->size > 16)))
            fatal(f->loc, "'{}' is in a shared library, and FTLC cannot {} '{}' by value there: call it through a C function "
                  "of the library that takes a pointer", name(), result ? "take a result of" : "pass", Types::display(t));
        p.kind = HostParam::Struct, p.size = t->size, p.align = 1;
        for (const BaseSpec& b : t->sd->bases) p.align = max(p.align, b.ty->align);
        for (const Field& m : t->sd->fields) p.align = max(p.align, max(m.ty->align, m.align));
        TypeKind of = TypeKind::Void;
        u32 n = float_members(t, of);
        if (n && n * (of == TypeKind::Float ? 4 : 8) == t->size) p.floats = u8(n);
        return p;
    };
    HostAbi abi;
    abi.ret = param(f->ty->base, true);
    bool structs = abi.ret.kind == HostParam::Struct;
    for (usize k = f->hidden; k < f->ty->params.size(); ++k) {
        const Type* t = f->ty->params[k];
        abi.params.push_back(param(t->kind == TypeKind::Ref && t->copy_in ? t->base : t, false));
        structs |= abi.params.back().kind == HostParam::Struct;
    }
    if (structs && arch_info.arch == Arch::A64) mod.host_abis[irf] = std::move(abi);
}

// The number of the function an argument names, or 0. A function pointer of FTLC's is that number, which a library
// cannot call.
static i64 named_function(const Expr* a, const Inst* value) {
    auto code = [](const Type* t) { return t->kind == TypeKind::Ptr && t->base->kind == TypeKind::Func; };
    if (code(a->ty) && value->op == Op::Const) return value->imm;
    while (a->kind == ExprKind::Cast && !code(a->ty)) a = a->a;
    while (a->kind == ExprKind::Cast) a = a->a;
    return a->kind == ExprKind::Int && code(a->ty) ? a->ival : 0;
}

// Whether a library can call f: through an entry of its own, that takes numbers and pointers.
static bool host_callable(const Func* f) {
    auto number = [](const Type* t) { return t->kind == TypeKind::Ref ? !t->copy_in : t->is_scalar() && t->size <= 8; };
    return f->body && !f->hidden && !f->va && !f->ty->variadic
        && (f->ty->base->kind == TypeKind::Void || number(f->ty->base)) && std::ranges::all_of(f->ty->params, number);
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
        if (!f->body && (names[0] || names[1]))
            mod.host_imports[irf] = {names[0] ? text(names[0]) : String("env"), names[1] ? text(names[1]) : irf->name};
        if (f->body && names[2]) {
            Function* w = host_wrapper(irf, f);
            mod.funcs.push_back(w);
            mod.host_exports.push_back({w, text(names[2])});
        }
    }
}

}
