// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
#pragma once

#include "arch/x64/x64_asm.h"
#include "ir/ir.h"

namespace Ftl::X64 {

// The x86-64 counterpart of src/arch/a64/host_adapter.h, to the System V convention: a struct of up to 16 bytes goes in
// a register for each 8-byte word, integer or floating-point by what the word holds, and a larger one is copied to the
// stack. A result comes back the same way, or through an address in the first argument, as ftlc's own do.
struct HostAdapter {
    Vec<u8> code;
    usize got_at = 0;  // the displacement of the call through the GOT
};

// For a variadic function that returns a small struct and takes none. Its arguments come as the convention has them, but
// for the address of the result before them: each integer moves up by one register, and the first on the stack into the
// last. How many are on the stack is not known here, so as many are copied as anybody passes; all are integers, as a call
// with more than 8 floating-point arguments is refused.
constexpr u32 most_stack_varargs = 32;
inline HostAdapter host_variadic_adapter(const IR::HostAbi& abi) {
    static constexpr Reg int_regs[] = {RDI, RSI, RDX, RCX, R8, R9};
    constexpr i32 ints_at = -8, result = -32, frame_size = 32 + 8 * i32(most_stack_varargs);
    constexpr bool small_result = true;
    Asm a;
    auto frame = [](i32 at) { return Mem{RBP, NoReg, 1, at}; };
    // Copies from [r10] to `to`, reading and writing no byte past the end.
    auto copy = [&](Mem to, u32 size) {
        for (i32 at = 0; size;) {
            const int n = size >= 8 ? 8 : size >= 4 ? 4 : size >= 2 ? 2 : 1;
            const Mem from{R10, NoReg, 1, at}, dst{to.base, NoReg, 1, to.disp + at};
            if (n >= 4) a.mov_rm(RAX, from, n == 8);
            else a.rm({0x0F, u8(n == 2 ? 0xB7 : 0xB6)}, RAX, from, false);
            a.mov_mr(dst, RAX, n);
            at += n, size -= u32(n);
        }
    };
    a.push(RBP);
    a.mov_rr(RBP, RSP, true);
    a.alu_ri(Alu::Sub, RSP, frame_size, true);
    a.mov_mr(frame(ints_at), RDI, 8);
    for (i32 k = 0; k < i32(most_stack_varargs); ++k) {
        a.mov_rm(R10, frame(16 + 8 * (k + 1)), true);
        a.mov_mr(Mem{RSP, NoReg, 1, 8 * k}, R10, 8);
    }
    for (u32 k = 0; k < 5; ++k) a.mov_rr(int_regs[k], int_regs[k + 1], true);
    a.mov_rm(R9, frame(16), true);
    a.byte(0xB8), a.u32le(8);  // mov eax, 8: the floating-point registers there may be something in
    a.byte(0xFF), a.byte(0x15);
    const usize got_at = a.pos();
    a.u32le(0);
    if (small_result) {
        for (u32 w = 0, ints = 0, floats = 0; w < 2; ++w) {
            if (!(abi.ret.used >> w & 1)) continue;
            const Mem to = frame(result + 8 * i32(w));
            if (abi.ret.ints >> w & 1) a.mov_mr(to, ints++ ? RDX : RAX, 8);
            else if (abi.ret.vector) a.movups_mr(to, XMM0);
            else a.movsd_mr(to, floats++ ? XMM1 : XMM0);
        }
        a.lea(R10, frame(result));
        a.mov_rm(RCX, frame(ints_at), true);
        copy(Mem{RCX, NoReg, 1, 0}, abi.ret.size);
    }
    a.byte(0xC9), a.byte(0xC3);
    HostAdapter made;
    made.got_at = got_at;
    made.code.assign(a.code.data(), a.code.data() + a.code.size());
    made.code.resize((made.code.size() + 15) & ~usize(15), 0xCC);
    return made;
}

inline HostAdapter host_adapter(const IR::HostAbi& abi, StringView name) {
    if (abi.variadic) return host_variadic_adapter(abi);
    using Param = IR::HostParam;
    static constexpr Reg int_regs[] = {RDI, RSI, RDX, RCX, R8, R9};
    constexpr u32 max_frame = 1u << 20;
    Asm a;
    auto up = [](u32 v, u32 al) { return (v + al - 1) & ~(al - 1); };
    auto frame = [](i32 at) { return Mem{RBP, NoReg, 1, at}; };
    auto is_struct = [](const Param& p) { return p.kind == Param::Struct; };

    // Below the frame pointer: the integer and the floating-point registers as they came, then copies of small structs.
    constexpr i32 ints_at = -48, floats_at = -176;
    i32 locals = floats_at;
    auto local = [&] { return locals -= 16; };

    struct Arg {
        const Param* p;
        i32 at;        // from the frame pointer
        i32 copy = 0;  // of a small struct
    };
    Vec<Arg> args;
    u32 in_int = is_struct(abi.ret), in_float = 0, in_stack = 0;
    for (const Param& p : abi.params) {
        const bool is_float = p.kind == Param::Float;
        u32& reg = is_float ? in_float : in_int;
        Arg one{&p, 0};
        if (reg < (is_float ? 8u : 6u)) one.at = is_float ? floats_at + 16 * i32(reg++) : ints_at + 8 * i32(reg++);
        else one.at = 16 + 8 * i32(in_stack++);
        if (is_struct(p) && !p.memory) one.copy = local();
        args.push_back(one);
    }
    const bool small_result = is_struct(abi.ret) && !abi.ret.memory;
    const i32 result = small_result ? local() : 0;

    struct Move {
        i32 from;  // from the frame pointer
        Reg reg;   // or none, for the stack
        u32 to;
        const Param* copy;  // a struct for the stack: `from` holds its address
        bool wide = false;  // 16 bytes
    };
    Vec<Move> moves;
    u32 gi = is_struct(abi.ret) && abi.ret.memory, fi = 0, out = 0;
    if (gi) moves.push_back({ints_at, RDI, 0, nullptr});
    auto next = [&](bool is_float) { return is_float ? static_cast<Reg>(XMM0 + fi++) : int_regs[gi++]; };
    for (const Arg& one : args) {
        const Param& p = *one.p;
        if (!is_struct(p)) {
            const bool is_float = p.kind == Param::Float;
            if (is_float ? fi < 8 : gi < 6) moves.push_back({one.at, next(is_float), 0, nullptr});
            else moves.push_back({one.at, NoReg, out, nullptr}), out += 8;
            continue;
        }
        u32 ints = 0, floats = 0;
        for (u32 w = 0; w < 2 && !p.memory; ++w)
            if (p.used >> w & 1) ++(p.ints >> w & 1 ? ints : floats);
        if (!p.memory && !ints && !floats) continue;  // only padding is not passed at all
        if (!p.memory && gi + ints <= 6 && fi + floats <= 8) {
            for (u32 w = 0; w < 2; ++w)
                if (p.used >> w & 1) moves.push_back({one.copy + 8 * i32(w), next(!(p.ints >> w & 1)), 0, nullptr, p.vector});
            continue;
        }
        if (p.align >= 16) out = up(out, 16);
        if (p.memory) moves.push_back({one.at, NoReg, out, &p});
        else
            for (u32 w = 0; w * 8 < p.size; ++w) moves.push_back({one.copy + 8 * i32(w), NoReg, out + 8 * w, nullptr});
        if (p.size > max_frame || (out += up(p.size, 8)) > max_frame)
            fatal("'{}' is imported from a shared library and takes structs too large to pass by value", name);
    }

    // Copies from [r10] to `to`, reading and writing no byte past the end.
    auto copy = [&](Mem to, u32 size) {
        for (i32 at = 0; size;) {
            const int n = size >= 8 ? 8 : size >= 4 ? 4 : size >= 2 ? 2 : 1;
            const Mem from{R10, NoReg, 1, at}, dst{to.base, NoReg, 1, to.disp + at};
            if (n >= 4) a.mov_rm(RAX, from, n == 8);
            else a.rm({0x0F, u8(n == 2 ? 0xB7 : 0xB6)}, RAX, from, false);
            a.mov_mr(dst, RAX, n);
            at += n, size -= u32(n);
        }
    };

    a.push(RBP);
    a.mov_rr(RBP, RSP, true);
    a.alu_ri(Alu::Sub, RSP, i32(up(u32(-locals) + out, 16)), true);
    for (i32 k = 0; k < 6; ++k) a.mov_mr(frame(ints_at + 8 * k), int_regs[k], 8);
    for (i32 k = 0; k < 8; ++k) a.movups_mr(frame(floats_at + 16 * k), static_cast<Reg>(XMM0 + k));
    for (const Arg& one : args)
        if (one.copy) {
            a.mov_rm(R10, frame(one.at), true);
            copy(frame(one.copy), one.p->size);
        }
    for (const Move& m : moves) {
        if (m.reg != NoReg) continue;
        if (m.copy && m.copy->size > 128) {
            a.mov_rm(RSI, frame(m.from), true);
            a.lea(RDI, Mem{RSP, NoReg, 1, i32(m.to)});
            a.byte(0xB9), a.u32le(m.copy->size);  // mov ecx, size; rep movsb
            a.byte(0xF3), a.byte(0xA4);
            continue;
        }
        a.mov_rm(m.copy ? R10 : RAX, frame(m.from), true);
        if (m.copy) copy(Mem{RSP, NoReg, 1, i32(m.to)}, m.copy->size);
        else a.mov_mr(Mem{RSP, NoReg, 1, i32(m.to)}, RAX, 8);
    }
    for (const Move& m : moves) {
        if (m.reg == NoReg) continue;
        if (m.wide) a.movups_rm(m.reg, frame(m.from));
        else if (is_xmm(m.reg)) a.movsd_rm(m.reg, frame(m.from));
        else a.mov_rm(m.reg, frame(m.from), true);
    }
    a.byte(0xFF), a.byte(0x15);
    const usize got_at = a.pos();
    a.u32le(0);
    if (small_result) {
        for (u32 w = 0, ints = 0, floats = 0; w < 2; ++w) {
            if (!(abi.ret.used >> w & 1)) continue;
            const Mem to = frame(result + 8 * i32(w));
            if (abi.ret.ints >> w & 1) a.mov_mr(to, ints++ ? RDX : RAX, 8);
            else if (abi.ret.vector) a.movups_mr(to, XMM0);
            else a.movsd_mr(to, floats++ ? XMM1 : XMM0);
        }
        a.lea(R10, frame(result));
        a.mov_rm(RCX, frame(ints_at), true);
        copy(Mem{RCX, NoReg, 1, 0}, abi.ret.size);
    }
    a.byte(0xC9), a.byte(0xC3);
    HostAdapter made;
    made.got_at = got_at;
    made.code.assign(a.code.data(), a.code.data() + a.code.size());
    made.code.resize((made.code.size() + 15) & ~usize(15), 0xCC);
    return made;
}

// The other way round, for a library's call to a function of ftlc's: `got_at` is the displacement of a call to patch.
inline HostAdapter host_entry_adapter(const IR::HostAbi& abi) {
    using Param = IR::HostParam;
    static constexpr Reg int_regs[] = {RDI, RSI, RDX, RCX, R8, R9};
    constexpr i32 ints_at = -176, floats_at = -128, result_at = -192;
    Asm a;
    auto up = [](u32 v, u32 al) { return (v + al - 1) & ~(al - 1); };
    auto frame = [](i32 at) { return Mem{RBP, NoReg, 1, at}; };
    auto is_struct = [](const Param& p) { return p.kind == Param::Struct; };
    const bool returns = is_struct(abi.ret), small_result = returns && !abi.ret.memory;
    i32 locals = result_at;
    struct Word {
        i32 from, to;
        bool wide;
    };
    Vec<Word> words;
    struct Arg {
        bool is_float, address;  // the value is there, or it is the address of there
        i32 at;
    };
    Vec<Arg> args;
    if (returns) args.push_back({false, small_result, small_result ? result_at : ints_at});
    u32 gi = returns && !small_result, fi = 0, in = 0;
    for (const Param& p : abi.params) {
        if (!is_struct(p)) {
            const bool is_float = p.kind == Param::Float;
            if (is_float ? fi < 8 : gi < 6)
                args.push_back({is_float, false, is_float ? floats_at + 16 * i32(fi++) : ints_at + 8 * i32(gi++)});
            else args.push_back({is_float, false, 16 + i32(in)}), in += 8;
            continue;
        }
        u32 ints = 0, floats = 0;
        for (u32 w = 0; w < 2 && !p.memory; ++w)
            if (p.used >> w & 1) ++(p.ints >> w & 1 ? ints : floats);
        if (!p.memory && gi + ints <= 6 && fi + floats <= 8) {
            locals -= 16;
            for (u32 w = 0; w < 2; ++w)
                if (p.used >> w & 1)
                    words.push_back({p.ints >> w & 1 ? ints_at + 8 * i32(gi++) : floats_at + 16 * i32(fi++), locals + 8 * i32(w), p.vector});
            args.push_back({false, true, locals});
            continue;
        }
        if (p.align >= 16) in = up(in, 16);
        args.push_back({false, true, 16 + i32(in)});
        in += up(p.size, 8);
    }
    if (abi.variadic) args.push_back({false, true, locals -= 32});  // a va_list for the rest: the registers saved are its save area
    const i32 list = locals;
    u32 int_args = 0, float_args = 0, stack = 0;
    for (const Arg& one : args)
        if (one.is_float ? float_args++ >= 8 : int_args++ >= 6) stack += 8;
    a.push(RBP);
    a.mov_rr(RBP, RSP, true);
    a.alu_ri(Alu::Sub, RSP, i32(up(u32(-locals) + stack, 16)), true);
    for (i32 k = 0; k < 6; ++k) a.mov_mr(frame(ints_at + 8 * k), int_regs[k], 8);
    for (i32 k = 0; k < 8; ++k) a.movups_mr(frame(floats_at + 16 * k), static_cast<Reg>(XMM0 + k));
    if (abi.variadic) {
        a.mov_ri(RAX, i64(48 + 16 * fi) << 32 | 8 * gi, true), a.mov_mr(frame(list), RAX, 8);
        a.lea(RAX, frame(16 + i32(in))), a.mov_mr(frame(list + 8), RAX, 8);
        a.lea(RAX, frame(ints_at)), a.mov_mr(frame(list + 16), RAX, 8);
    }
    for (const Word& w : words) {
        if (w.wide) a.movups_rm(XMM0, frame(w.from)), a.movups_mr(frame(w.to), XMM0);
        else a.mov_rm(RAX, frame(w.from), true), a.mov_mr(frame(w.to), RAX, 8);
    }
    for (bool regs : {false, true}) {
        u32 next[2] = {};
        i32 to = 0;
        for (const Arg& one : args) {
            const u32 k = next[one.is_float]++;
            if ((k < (one.is_float ? 8u : 6u)) != regs) continue;
            const Reg r = !regs ? RAX : one.is_float ? static_cast<Reg>(XMM0 + k) : int_regs[k];
            if (one.address) a.lea(r, frame(one.at));
            else if (is_xmm(r)) a.movsd_rm(r, frame(one.at));
            else a.mov_rm(r, frame(one.at), true);
            if (!regs) a.mov_mr(Mem{RSP, NoReg, 1, to}, RAX, 8), to += 8;
        }
    }
    a.byte(0xE8);
    const usize call_at = a.pos();
    a.u32le(0);
    if (returns && !small_result) a.mov_rm(RAX, frame(ints_at), true);
    for (u32 w = 0, ints = 0, floats = 0; w < 2 && small_result; ++w) {
        if (!(abi.ret.used >> w & 1)) continue;
        const Mem from = frame(result_at + 8 * i32(w));
        if (abi.ret.ints >> w & 1) a.mov_rm(ints++ ? RDX : RAX, from, true);
        else if (abi.ret.vector) a.movups_rm(XMM0, from);
        else a.movsd_rm(floats++ ? XMM1 : XMM0, from);
    }
    a.byte(0xC9), a.byte(0xC3);
    HostAdapter made;
    made.got_at = call_at;
    made.code.assign(a.code.data(), a.code.data() + a.code.size());
    made.code.resize((made.code.size() + 15) & ~usize(15), 0xCC);
    return made;
}

}
