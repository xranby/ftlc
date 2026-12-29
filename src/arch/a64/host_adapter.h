// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
#pragma once

#include "arch/a64/a64_asm.h"
#include "ir/ir.h"

namespace Ftl::A64 {

// ftlc passes a struct by address and returns one through an address in the first argument. The arm64
// procedure call standard (AAPCS64) puts small ones in registers, returns large ones through x8, and gives
// the callee a copy of a large argument. A call to an import with structs goes through one of these, which
// takes the first and makes the second.
struct HostAdapter {
    Vec<u32> code;
    usize got_at = 0;  // the adrp of an adrp/ldr pair that loads the import's address
};

inline HostAdapter host_adapter(const IR::HostAbi& abi, StringView name) {
    using Param = IR::HostParam;
    constexpr u32 fp = 29, lr = 30, src = 9, dst = 10, word = 11, left = 12, target = 16;
    constexpr u32 ints_at = 16, floats_at = 80, copies_at = 144, max_frame = 32760;
    HostAdapter out;
    auto ins = [&](u32 w) { out.code.push_back(w); };
    auto up = [](u32 v, u32 al) { return (v + al - 1) & ~(al - 1); };
    auto in_memory = [](const Param& p) { return p.kind == Param::Struct && !p.floats && p.size > 16; };

    // Where each argument comes from: ftlc's own convention, one register or 8-byte stack slot each.
    struct Arg {
        const Param* p;
        bool on_stack;
        u32 at;        // in the caller's stack arguments, or from the frame pointer
        u32 copy = 0;  // a struct's copy, from the frame pointer
    };
    Vec<Arg> args;
    u32 in_int = abi.ret.kind == Param::Struct, in_float = 0, in_stack = 0, frame = copies_at;
    for (const Param& p : abi.params) {
        u32& reg = p.kind == Param::Float ? in_float : in_int;
        Arg a{&p, reg >= 8, 0};
        if (a.on_stack) a.at = in_stack, in_stack += 8;
        else a.at = (p.kind == Param::Float ? floats_at : ints_at) + 8 * reg++;
        if (p.kind == Param::Struct) {
            if (p.size > max_frame) frame = max_frame + 1;
            else if (frame <= max_frame) a.copy = frame, frame += up(p.size, 16);
        }
        args.push_back(a);
    }
    const u32 result = frame;
    if (abi.ret.kind == Param::Struct && !in_memory(abi.ret)) frame += 32;

    // Where each argument goes.
    struct Move {
        u32 from;  // from the frame pointer, or in the caller's stack arguments
        bool from_stack, address, is_float;
        u32 size;
        i32 reg;  // or -1 for the stack
        u32 to;
    };
    Vec<Move> moves;
    u32 ngrn = 0, nsrn = 0, nsaa = 0;
    for (const Arg& a : args) {
        const Param& p = *a.p;
        if (p.kind != Param::Struct || in_memory(p)) {
            const bool is_float = p.kind == Param::Float, copied = p.kind == Param::Struct;
            u32& reg = is_float ? nsrn : ngrn;
            Move m{copied ? a.copy : a.at, !copied && a.on_stack, copied, is_float, 8, -1, 0};
            if (reg < 8) m.reg = i32(reg++);
            else m.to = nsaa, nsaa += 8;
            moves.push_back(m);
            continue;
        }
        const u32 words = (p.size + 7) / 8;
        if (!p.floats && p.align >= 16) ngrn = up(ngrn, 2);
        u32& reg = p.floats ? nsrn : ngrn;
        const u32 pieces = p.floats ? p.floats : words, piece = p.floats ? p.size / p.floats : 8;
        if (reg + pieces <= 8) {
            for (u32 k = 0; k < pieces; ++k)
                moves.push_back({a.copy + k * piece, false, false, p.floats != 0, piece, i32(reg++), 0});
            continue;
        }
        // A struct is never split: once one does not fit, the rest of its register class is spent too.
        reg = 8;
        if (p.align >= 16) nsaa = up(nsaa, 16);
        for (u32 k = 0; k < words; ++k, nsaa += 8) moves.push_back({a.copy + k * 8, false, false, false, 8, -1, nsaa});
    }
    const u32 outgoing = up(nsaa, 16), total = outgoing + frame;
    if (frame > max_frame || total + in_stack > max_frame)
        fatal("'{}' is imported from a shared library and takes structs too large to pass by value", name);

    auto add = [&](u32 rd, u32 rn, u32 imm) {
        if (imm >> 12) ins(add_imm(1, rd, rn, imm >> 12, 1)), rn = rd;
        if ((imm & 0xfff) || !(imm >> 12)) ins(add_imm(1, rd, rn, imm & 0xfff));
    };
    // Copies [src] to [dst], reading and writing no byte past the end.
    auto copy = [&](u32 size) {
        u32 words = size / 8, at = 0;
        if (words > 8) {
            ins(movz(1, left, words));
            ins(ldst_post(3, 1, false, word, src, 8));
            ins(ldst_post(3, 0, false, word, dst, 8));
            ins(sub_imm(1, left, left, 1));
            ins(cbnz(1, left, -12));
        } else {
            for (; at < words * 8; at += 8) {
                ins(ldst_uimm(3, 1, false, word, src, at));
                ins(ldst_uimm(3, 0, false, word, dst, at));
            }
        }
        for (u32 log = 3; log-- > 0;)
            if (size >> log & 1) {
                ins(ldst_uimm(log, 1, false, word, src, at));
                ins(ldst_uimm(log, 0, false, word, dst, at));
                at += 1u << log;
            }
    };

    if (total >> 12) ins(sub_imm(1, SP, SP, total >> 12, 1));
    if (total & 0xfff) ins(sub_imm(1, SP, SP, total & 0xfff));
    add(src, SP, outgoing);
    ins(ldstp(false, false, 2, fp, lr, src, 0));
    ins(add_imm(1, fp, src, 0));
    for (u32 k = 0; k < 8; k += 2) ins(ldstp(false, false, 2, k, k + 1, fp, i32(ints_at + 8 * k)));
    for (u32 k = 0; k < 8; k += 2) ins(ldstp(false, true, 2, k, k + 1, fp, i32(floats_at + 8 * k)));
    for (const Arg& a : args) {
        if (a.p->kind != Param::Struct) continue;
        ins(ldst_uimm(3, 1, false, src, fp, a.on_stack ? frame + a.at : a.at));
        add(dst, fp, a.copy);
        copy(a.p->size);
    }
    for (bool regs : {false, true})
        for (const Move& m : moves) {
            if ((m.reg >= 0) != regs) continue;
            const u32 from = m.from_stack ? frame + m.from : m.from, rt = regs ? u32(m.reg) : word;
            const bool is_float = m.is_float && regs;
            if (m.address) add(rt, fp, from);
            else ins(ldst_uimm(m.size == 4 ? 2 : 3, 1, is_float, rt, fp, from));
            if (!regs) ins(ldst_uimm(3, 0, false, rt, SP, m.to));
        }
    if (in_memory(abi.ret)) ins(ldst_uimm(3, 1, false, 8, fp, ints_at));
    out.got_at = out.code.size();
    ins(0x90000000u | target);
    ins(ldst_uimm(3, 1, false, target, target, 0));
    ins(0xD63F0000u | target << 5);  // blr
    if (abi.ret.kind == Param::Struct && !in_memory(abi.ret)) {
        const u32 n = abi.ret.floats, piece = n ? abi.ret.size / n : 8;
        for (u32 k = 0; k < (n ? n : 2); ++k) ins(ldst_uimm(piece == 4 ? 2 : 3, 0, n != 0, k, fp, result + k * piece));
        add(src, fp, result);
        ins(ldst_uimm(3, 1, false, dst, fp, ints_at));
        copy(abi.ret.size);
    }
    add(src, fp, frame);
    ins(ldstp(true, false, 2, fp, lr, fp, 0));
    ins(add_imm(1, SP, src, 0));
    ins(ret());
    while (out.code.size() % 4) ins(nop());
    return out;
}

}
