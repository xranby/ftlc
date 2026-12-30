// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include "jit/jit.h"

#include "ir/builder.h"
#include "support/parallel.h"

static_assert(Ftl::target_is_x64 && Ftl::target_os_unix, "jit: for x86-64 Linux");

namespace Ftl {
namespace Backend {
FuncCodeCache* func_code_cache = nullptr;
}
namespace {

using namespace IR;

constexpr u64 modern_isa = Avx2 | Fma | Popcnt;
constexpr u32 most_functions = 4096, most_ids = 1u << 20;

// The arena has all there is of a compilation, but for what vectors keep on the heap.
struct JitArena {
    Arena own, *mine;
    BodyFreeLists lists;
    JitArena() : mine(&arena()) {
        thread_local struct Kept {
            void* chunk = nullptr;
            ~Kept() { if (chunk) release_arena_chunk(chunk, arena_chunk_size); }
        } kept;
        chunk = &kept.chunk;
        own.reuse(*chunk);
        std::swap(own, *mine), std::swap(lists, body_free_lists);
    }
    ~JitArena() {
        std::swap(own, *mine), std::swap(lists, body_free_lists);
        *chunk = own.give_up();
    }
    void** chunk;
};

struct Decoder {
    Module& m;
    const FtlcJitIns* const code;
    const long count;
    Function* root = nullptr;
    Vec<Function*> own;
    UnorderedMap<u64, Vec<Function*>> outside;  // by address, one for each way it is called
    UnorderedMap<const Function*, u64> address_of;

    // Of the function at hand
    Function* f = nullptr;
    Block* cur = nullptr;
    Vec<Inst*> values, vars, areas, args;
    Vec<Block*> labels;
    usize entry_at = 0;

    static Ty type(u8 t) {
        switch (t) {
            case ftlc_none: return Ty::None;
            case ftlc_i32: return Ty::I32;
            case ftlc_i64: return Ty::I64;
            case ftlc_f32: return Ty::F32;
            case ftlc_f64: return Ty::F64;
        }
        fatal("jit: no such type");
    }
    static Ty memory(u8 size, Ty t) {
        if (t == Ty::F32 || t == Ty::F64) return t;
        switch (size) {
            case 1: return Ty::I8;
            case 2: return Ty::I16;
            case 4: return Ty::I32;
            case 8: return Ty::I64;
        }
        fatal("jit: no such size");
    }
    Function* own_function(i32 k) {
        if (u32(k) >= most_functions) fatal("jit: a function's number");
        if (own.size() <= usize(k)) own.resize(usize(k) + 1);
        Function*& r = own[usize(k)];
        if (!r) {
            r = arena().make<Function>();
            r->name = "f" + std::to_string(k);
            r->attrs = FnAttr::Internal;
        }
        return r;
    }
    Inst* emit(Op op, Ty ty, InitList<Inst*> ops = {}) {
        Inst* i = f->new_inst(op, ty);
        i->ops.assign(ops.begin(), ops.end());
        cur->append(i);
        return i;
    }
    Inst* constant(Ty ty, i64 v) {
        Inst* i = emit(Op::Const, ty);
        i->imm = const_imm(ty, v);
        return i;
    }
    // In the first block, ahead of what the function does.
    Inst* early(Op op, Ty ty, i64 imm) {
        Inst* i = f->new_inst(op, ty);
        i->imm = imm;
        f->blocks[0]->insert_at(entry_at++, i);
        return i;
    }
    Inst* value(i32 k) {
        if (u32(k) >= values.size() || !values[usize(k)] || values[usize(k)]->ty == Ty::None) fatal("jit: no such value");
        return values[usize(k)];
    }
    Inst* variable(i32 k, Ty t) {
        if (u32(k) >= most_ids) fatal("jit: a variable's number");
        if (vars.size() <= usize(k)) vars.resize(usize(k) + 1);
        Inst*& v = vars[usize(k)];
        if (!v) {
            v = early(Op::Alloca, ptr_ty, i64(ty_size(t)));
            Inst* zero = is_float(t) ? early(Op::FConst, t, 0) : early(Op::Const, t, 0);
            Inst* s = f->new_inst(Op::Store, Ty::None);
            s->ops = {v, zero}, s->mem = t;
            f->blocks[0]->insert_at(entry_at++, s);
        }
        return v;
    }
    static bool is_float(Ty t) { return t == Ty::F32 || t == Ty::F64; }
    Block* label(i32 k) {
        if (u32(k) >= most_ids) fatal("jit: a label's number");
        if (labels.size() <= usize(k)) labels.resize(usize(k) + 1);
        Block*& b = labels[usize(k)];
        if (!b) b = f->new_block();
        return b;
    }
    void link(Block* to) { cur->succs.push_back(to), to->preds.push_back(cur); }
    void jump(Block* to) {
        emit(Op::Br, Ty::None);
        link(to);
        cur = nullptr;
    }
    Inst* address(const FtlcJitIns& i) {
        Inst* a = value(i.a);
        return i.imm ? emit(Op::Add, Ty::I64, {a, constant(Ty::I64, i.imm)}) : a;
    }
    Inst* call(Function* to, const FtlcJitIns& i) {
        if (i.b < 0 || usize(i.b) != args.size()) fatal("jit: a call's arguments");
        Inst* c = f->new_inst(Op::Call, to->ret_ty);
        for (Inst* a : args) c->ops.push_back(a);
        args.clear();
        c->callee = to;
        cur->append(c);
        return c;
    }
    Function* foreign(u64 at, Ty ret) {
        Vec<Function*>& ways = outside[at];
        for (Function* r : ways)
            if (r->ret_ty == ret && r->params.size() == args.size()
                && std::equal(args.begin(), args.end(), r->params.begin(), [](const Inst* a, Ty t) { return a->ty == t; }))
                return r;
        Function* r = arena().make<Function>();
        r->name = "at" + std::to_string(at) + "." + std::to_string(ways.size());
        r->undefined = true;
        r->ret_ty = ret;
        for (const Inst* a : args) r->params.push_back(a->ty);
        address_of[r] = at;
        ways.push_back(r);
        return r;
    }
    void begin(const FtlcJitIns& i) {
        f = own_function(i.a);
        if (!f->blocks.empty()) fatal("jit: a function twice");
        f->ret_ty = type(i.type);
        if (i.flag & 1) root = f, f->attrs = 0;
        m.funcs.push_back(f);
        values.clear(), vars.clear(), areas.clear(), args.clear(), labels.clear();
        entry_at = 0;
        cur = f->new_block();
    }
    // The first block has the variables, and the first label is another.
    void finish() {
        if (!f) return;
        if (cur) fatal("jit: a function without an end");
        for (const Block* b : f->blocks)
            if (b->insts.empty()) fatal("jit: a label that is nowhere");
    }
    static Op arithmetic(u8 op, bool fl) {
        switch (op) {
            case ftlc_add: return fl ? Op::FAdd : Op::Add;
            case ftlc_sub: return fl ? Op::FSub : Op::Sub;
            case ftlc_mul: return fl ? Op::FMul : Op::Mul;
            case ftlc_div: return fl ? Op::FDiv : Op::SDiv;
            case ftlc_eq: return fl ? Op::FEq : Op::Eq;
            case ftlc_ne: return fl ? Op::FNe : Op::Ne;
            case ftlc_lt: return fl ? Op::FLt : Op::Slt;
            case ftlc_le: return fl ? Op::FLe : Op::Sle;
            case ftlc_gt: return fl ? Op::FGt : Op::Sgt;
            case ftlc_ge: return fl ? Op::FGe : Op::Sge;
        }
        if (!fl) switch (op) {
            case ftlc_rem: return Op::SRem;
            case ftlc_and: return Op::And;
            case ftlc_or: return Op::Or;
            case ftlc_xor: return Op::Xor;
            case ftlc_ult: return Op::Ult;
            case ftlc_uge: return Op::Uge;
        }
        fatal("jit: an operation on floats");
    }
    Inst* one(const FtlcJitIns& i, long& at) {
        const Ty t = type(i.type);
        switch (i.op) {
            case ftlc_param: {
                if (i.imm < 0 || i.imm > 255) fatal("jit: a parameter's number");
                while (f->params.size() <= usize(i.imm)) f->params.push_back(Ty::I64);
                f->params[usize(i.imm)] = t;
                return early(Op::Arg, t, i.imm);
            }
            case ftlc_get: {
                Inst* l = emit(Op::Load, t, {variable(i.a, t)});
                l->mem = t, l->mem_signed = true;
                return l;
            }
            case ftlc_set: {
                Inst* v = value(i.b);
                emit(Op::Store, Ty::None, {variable(i.a, v->ty), v})->mem = v->ty;
                return nullptr;
            }
            case ftlc_area: {
                if (u32(i.a) >= most_ids || i.imm <= 0 || i.imm > 1 << 16) fatal("jit: an area");
                if (areas.size() <= usize(i.a)) areas.resize(usize(i.a) + 1);
                Inst*& a = areas[usize(i.a)];
                if (!a) a = early(Op::Alloca, ptr_ty, i.imm), a->set_align(8);
                return a;
            }
            case ftlc_const:
                if (is_float(t)) {
                    Inst* c = emit(Op::FConst, t);
                    if (t == Ty::F32) c->fimm = f64(std::bit_cast<f32>(u32(i.imm)));
                    else c->fimm = std::bit_cast<f64>(i.imm);
                    return c;
                }
                return constant(t, i.imm);
            case ftlc_load: {
                Inst* l = emit(Op::Load, t, {address(i)});
                l->mem = memory(i.size, t), l->mem_signed = i.flag & 1;
                return l;
            }
            case ftlc_load_volatile: {
                Inst* a = address(i);
                Inst* l = emit(Op::Syscall, Ty::I64, {constant(Ty::I64, 0), a});
                l->imm = asm_imm(AsmOp::AtomicLoad, 8);
                return l;
            }
            case ftlc_store: {
                Inst *a = address(i), *v = value(i.b);
                emit(Op::Store, Ty::None, {a, v})->mem = memory(i.size, v->ty);
                return nullptr;
            }
            case ftlc_shl: case ftlc_sar: case ftlc_shr: {
                Inst *a = value(i.a), *b = value(i.b);
                if (b->ty != a->ty) b = emit(a->ty == Ty::I64 ? Op::SExt : Op::Trunc, a->ty, {b});
                return emit(i.op == ftlc_shl ? Op::Shl : i.op == ftlc_sar ? Op::Sar : Op::Shr, a->ty, {a, b});
            }
            case ftlc_add: case ftlc_sub: case ftlc_mul: case ftlc_div: case ftlc_rem: case ftlc_and: case ftlc_or: case ftlc_xor:
            case ftlc_eq: case ftlc_ne: case ftlc_lt: case ftlc_le: case ftlc_gt: case ftlc_ge: case ftlc_ult: case ftlc_uge: {
                Inst *a = value(i.a), *b = value(i.b);
                if (a->ty != b->ty) fatal("jit: operands of two types");
                if (i.op == ftlc_div || i.op == ftlc_rem) f->may_div = true;
                return emit(arithmetic(i.op, is_float(a->ty)), i.op >= ftlc_eq && i.op <= ftlc_uge ? Ty::I32 : a->ty, {a, b});
            }
            case ftlc_neg: return emit(Op::FNeg, value(i.a)->ty, {value(i.a)});
            case ftlc_abs: return emit(Op::FAbs, value(i.a)->ty, {value(i.a)});
            case ftlc_sqrt: return emit(Op::FSqrt, value(i.a)->ty, {value(i.a)});
            case ftlc_sext: return emit(Op::SExt, Ty::I64, {value(i.a)});
            case ftlc_zext: return emit(Op::ZExt, Ty::I64, {value(i.a)});
            case ftlc_trunc: return emit(Op::Trunc, Ty::I32, {value(i.a)});
            case ftlc_sext8: return emit(Op::SExt8, Ty::I32, {value(i.a)});
            case ftlc_zext8: return emit(Op::ZExt8, Ty::I32, {value(i.a)});
            case ftlc_sext16: return emit(Op::SExt16, Ty::I32, {value(i.a)});
            case ftlc_zext16: return emit(Op::ZExt16, Ty::I32, {value(i.a)});
            case ftlc_itof: return emit(Op::SIToF, t, {value(i.a)});
            case ftlc_ftoi: return emit(Op::FToSI, t, {value(i.a)});
            case ftlc_ftof: return emit(value(i.a)->ty == Ty::F32 ? Op::FExt : Op::FTrunc, value(i.a)->ty == Ty::F32 ? Ty::F64 : Ty::F32, {value(i.a)});
            case ftlc_select: return emit(Op::Select, value(i.b)->ty, {value(i.a), value(i.b), value(i.c)});
            case ftlc_arg: args.push_back(value(i.a)); return nullptr;
            case ftlc_call: return call(foreign(u64(i.imm), t), i);
            case ftlc_call_own: {
                Function* to = own_function(i.a);
                to->ret_ty = t;
                return call(to, i);
            }
            case ftlc_jump: jump(label(i.a)); return nullptr;
            case ftlc_branch: {
                Block *yes = label(i.b), *no = f->new_block();
                emit(Op::CondBr, Ty::None, {value(i.a)});
                link(yes), link(no);
                cur = no;
                return nullptr;
            }
            case ftlc_switch: {
                Inst* s = emit(Op::Switch, Ty::None, {value(i.a)});
                s->imm = i64(f->switches.size());
                const u32 from = u32(f->switch_cases.size());
                link(label(i.b));
                while (at + 1 < count && code[at + 1].op == ftlc_case) {
                    const FtlcJitIns& c = code[++at];
                    values.push_back(nullptr);
                    Block* to = label(c.a);
                    usize k = 0;
                    while (k < cur->succs.size() && cur->succs[k] != to) ++k;
                    if (k == cur->succs.size()) link(to);
                    f->switch_cases.push_back({u32(c.imm), u32(c.imm), u32(k)});
                }
                std::sort(f->switch_cases.begin() + from, f->switch_cases.end(), [](const SwitchCase& x, const SwitchCase& y) { return x.lo < y.lo; });
                f->switches.push_back({from, u32(f->switch_cases.size()), false, ~0u});
                cur = nullptr;
                return nullptr;
            }
            case ftlc_ret:
                if (f->ret_ty == Ty::None) emit(Op::Ret, Ty::None);
                else emit(Op::Ret, Ty::None, {value(i.a)});
                cur = nullptr;
                return nullptr;
        }
        fatal("jit: no such instruction");
    }
    void run() {
        for (long at = 0; at < count; ++at) {
            const FtlcJitIns& i = code[at];
            if (i.op == ftlc_function) {
                finish();
                begin(i);
                values.push_back(nullptr);
                continue;
            }
            if (!f) fatal("jit: an instruction outside of functions");
            if (i.op == ftlc_label) {
                Block* b = label(i.a);
                if (!b->insts.empty()) fatal("jit: a label twice");
                if (cur) jump(b);
                b->hint_cold = i.flag & 1;
                cur = b;
                values.push_back(nullptr);
                continue;
            }
            const usize k = values.size();
            values.push_back(nullptr);
            if (cur) {
                Inst* v = one(i, at);
                values[k] = v;
            }
        }
        finish();
        if (!root) fatal("jit: no function for the caller");
        for (const Function* g : own)
            if (g && g->blocks.empty()) fatal("jit: a call to a function that is not there");
        m.main = nullptr;
    }
};

// Lays out what the code generator made, as the linker does for a file, but for code that runs anywhere.
void place(Module& m, Decoder& d, const Backend::CodegenOptions& co, FtlcJitCode* out) {
    using namespace Backend;
    Image img;
    img.mod = &m, img.optimize = co.optimize, img.link.pie = true;
    for (Function* g : m.funcs)
        if (g->code) img.append(g, *static_cast<FuncCode*>(g->code));
    Vec<u8> a(img.a.code.data(), img.a.code.data() + img.a.code.size());
    // A jump for each function of the caller's.
    UnorderedMap<const Function*, usize> jumps;
    for (const Reloc& r : img.link.relocs)
        if (r.func && d.address_of.contains(r.func) && !jumps.contains(r.func)) {
            while (a.size() % 16) a.push_back(0xCC);
            jumps[r.func] = a.size();
            for (u8 b : {0xFF, 0x25, 0x02, 0x00, 0x00, 0x00, 0xCC, 0xCC}) a.push_back(b);  // jmp *2(%rip)
            u64 to = d.address_of[r.func];
            for (int k = 0; k < 8; ++k) a.push_back(u8(to >> (8 * k)));
        }
    Vec<u8> needed(m.globals.size(), 0);
    Vec<i32> work;
    auto need = [&](i32 g) {
        if (g < 0 || usize(g) >= needed.size()) fatal("internal: jit: data that is not there");
        if (!needed[usize(g)]) needed[usize(g)] = 1, work.push_back(g);
    };
    for (const Reloc& r : img.link.relocs)
        if (!r.func) {
            if (r.is_string) fatal("internal: jit: a string");
            need(r.index);
        }
    Vec<usize> at(m.globals.size(), 0);
    Vec<unsigned> moves;
    Vec<Pair<usize, Pair<i32, i64>>> words;
    while (!work.empty()) {
        const i32 k = work.back();
        work.pop_back();
        const Global& g = m.globals[usize(k)];
        if (g.tls) fatal("internal: jit: a thread-local");
        while (a.size() % max<usize>(g.align, 8)) a.push_back(0);
        at[usize(k)] = a.size();
        a.insert(a.end(), g.data.begin(), g.data.end());
        a.resize(at[usize(k)] + g.size, 0);
        for (const auto& r : g.relocs) {
            if (r.string_index >= 0 && r.global_index < 0) fatal("internal: jit: a string");
            need(r.global_index);
            words.push_back({at[usize(k)] + r.offset, {r.global_index, r.addend}});
        }
    }
    for (const auto& [where, to] : words) {
        const u64 v = at[usize(to.first)] + u64(to.second);
        std::memcpy(a.data() + where, &v, 8);
        moves.push_back(unsigned(where));
    }
    auto position = [&](const Function* g) -> i64 {
        if (auto it = jumps.find(g); it != jumps.end()) return i64(it->second);
        if (g->text_pos < 0) fatal("internal: jit: a call to '{}', which has no code", g->name);
        return g->text_pos;
    };
    for (const Reloc& r : img.link.relocs) {
        i64 v;
        switch (r.kind) {
            case RelocKind::CallRel32: v = position(r.func) - i64(r.at) - 4; break;
            case RelocKind::CallRel32Off: v = position(r.func) + r.addend - i64(r.at) - 4; break;
            case RelocKind::Rel32: v = i64(at[usize(r.index)]) + r.addend - i64(r.at) - 4; break;
            default: fatal("internal: jit: a relocation of kind {}", int(r.kind));
        }
        const i32 w = i32(v);
        std::memcpy(a.data() + r.at, &w, 4);
    }
    out->size = a.size(), out->entry = usize(d.root->text_pos), out->move_count = moves.size();
    out->code = static_cast<unsigned char*>(std::malloc(a.size()));
    out->moves = static_cast<unsigned*>(std::malloc(moves.size() * sizeof(unsigned) + 1));
    if (!out->code || !out->moves) fatal("out of memory");
    std::memcpy(out->code, a.data(), a.size());
    if (!moves.empty()) std::memcpy(out->moves, moves.data(), moves.size() * sizeof(unsigned));
}

void compile(const FtlcJitIns* ins, long count, u64 isa, int level, FtlcJitCode* out) {
    Module m;
    Decoder d{m, ins, count};
    Backend::CodegenOptions co;
    // Whatever way it ends, but for a fatal error, which is a bug here or in the caller.
    struct Bodies {
        Module& m;
        Decoder& d;
        ~Bodies() {
            for (Function* f : m.funcs) {
                delete static_cast<Backend::FuncCode*>(f->code);
                release_body(*f);
            }
            for (Function* f : d.own)
                if (f) f->~Function();
            for (auto& [at, ways] : d.outside)
                for (Function* f : ways) f->~Function();
        }
    } bodies{m, d};
    d.run();
    m.avx2 = isa & Avx2, m.fma = isa & Fma, m.popcnt = isa & Popcnt, m.isa = isa;
    popcnt_insn = true;
    m.host_exports.push_back({d.root, String("java")});
    co.optimize = level > 0, co.isa = isa, co.cxx = false, co.pie = true;
    Backend::Executable exe(co);
    optimize(m, level, &exe);
    place(m, d, co, out);
}

}  // namespace
}  // namespace Ftl

extern "C" __attribute__((visibility("default"))) int ftlc_jit_compile(const FtlcJitIns* ins, long count, int avx2, int level, FtlcJitCode* out) {
    using namespace Ftl;
    *out = {};
    JitArena memory;
    jmp_buf failed;
    jmp_buf* const outer = worker_fatal_jmp;
    // Everything on this thread, however large it is.
    const bool job = in_job;
    in_job = true;
    if (!setjmp(failed)) {
        worker_fatal_jmp = &failed;
        compile(ins, count, avx2 ? modern_isa : u64(Popcnt), level <= 0 ? 0 : level < 3 ? 1 : 3, out);
    } else {
        std::free(out->code), std::free(out->moves);
        *out = {};
        const String why = take_worker_fatal();
        out->error = static_cast<char*>(std::malloc(why.size() + 1));
        if (out->error) std::memcpy(out->error, why.c_str(), why.size() + 1);
    }
    worker_fatal_jmp = outer;
    in_job = job;
    return out->code != nullptr;
}

extern "C" __attribute__((visibility("default"))) int ftlc_jit_interface(void) { return ftlc_jit_version; }

extern "C" __attribute__((visibility("default"))) void ftlc_jit_free(FtlcJitCode* out) {
    std::free(out->code), std::free(out->moves), std::free(out->error);
    *out = {};
}
