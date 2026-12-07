#ifndef FARHOOK_RELOCATE_H
#define FARHOOK_RELOCATE_H

#include "./utils.h"
#include <string.h>

#if defined(__ARMEB__)
    #error farhook ARM/Thumb detours require little-endian code
#endif

/* ARMv7, little endian. Fixed-size slots make branches into stolen code
 * resolvable before emitting it. Unknown PC-sensitive forms fail closed. */
#define FH_SLOT_SIZE 32u
#define FH_MAX_STOLEN 6u
#define FH_TRAMP_SIZE ((FH_MAX_STOLEN + 1u) * FH_SLOT_SIZE)

static uint16_t fh_read16(const void* p) {
    uint16_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

static uint32_t fh_read32(const void* p) {
    uint32_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

static void fh_write16(void* p, uint16_t v) { memcpy(p, &v, sizeof(v)); }
static void fh_write32(void* p, uint32_t v) { memcpy(p, &v, sizeof(v)); }

static int32_t fh_sign_extend(uint32_t value, unsigned bits) {
    uint32_t sign = 1u << (bits - 1);
    return (int32_t)((value ^ sign) - sign);
}

static unsigned fh_thumb_width(uint16_t inst) {
    return (inst & 0xf800u) >= 0xe800u ? 4u : 2u;
}

/* Both instruction address and inline literal must be word aligned.
 * The destination's bit zero selects ARM/Thumb without clobbering registers. */
static void fh_jump(uint8_t* out, uintptr_t target, int thumb) {
    if (thumb) {
        fh_write16(out, 0xf8dfu);
        fh_write16(out + 2, 0xf000u); /* LDR.W PC, [PC, #0] */
    } else {
        fh_write32(out, 0xe51ff004u);
    }
    fh_write32(out + 4, (uint32_t)target);
}

typedef struct fh_instruction {
    uintptr_t address;
    unsigned size;
} fh_instruction;

static int fh_branch_target(uintptr_t* target, const fh_instruction* inst,
                            unsigned count, uintptr_t end, uint8_t* out,
                            int thumb) {
    uintptr_t address = *target & ~(uintptr_t)1;
    unsigned i;
    if (address < inst[0].address || address >= end) return 0;
    if ((*target & 1u) != (unsigned)thumb) return -1;
    for (i = 0; i < count; ++i) {
        if (address == inst[i].address) {
            *target = (uintptr_t)(out + i * FH_SLOT_SIZE) | (unsigned)thumb;
            return 0;
        }
    }
    return -1; /* Branch into the second half of a Thumb-2 instruction. */
}

static int fh_literal_outside(uintptr_t address, uintptr_t start, uintptr_t end) {
    return address + 4 >= address && (address + 4 <= start || address >= end);
}

static int fh_relocate_arm(uint8_t* out, uint32_t op, uintptr_t pc,
                           const fh_instruction* inst, unsigned count,
                           uintptr_t end, uint8_t* base) {
    uint32_t cond = op & 0xf0000000u;
    unsigned rd = (op >> 12) & 15u;
    uintptr_t target;
    /* B, BL and BLX immediate. */
    if ((op & 0x0e000000u) == 0x0a000000u) {
        int exchange = cond == 0xf0000000u;
        int link = exchange || (op & 0x01000000u);
        target = pc + 8 + fh_sign_extend((op & 0xffffffu) << 2, 26);
        if (exchange) {
            target = (target + ((op >> 23) & 2u)) | 1u;
            cond = 0xe0000000u;
        }
        if (fh_branch_target(&target, inst, count, end, base, 0)) return -1;
        if (link) {
            fh_write32(out, cond | 0x059fe004u); /* LDR LR, [PC, #4] */
            fh_write32(out + 4, cond | 0x059ff004u);
            fh_write32(out + 8, 0xea000004u); /* B next slot */
            fh_write32(out + 12, (uint32_t)(uintptr_t)(out + FH_SLOT_SIZE));
            fh_write32(out + 16, (uint32_t)target);
        } else {
            fh_write32(out, cond | 0x059ff000u);
            fh_write32(out + 4, 0xea000005u);
            fh_write32(out + 8, (uint32_t)target);
        }
        return 0;
    }
    if (cond == 0xf0000000u) return -1;
    /* Word LDR literal, no writeback. Keep loads live rather than snapshot
     * mutable memory. A literal inside the patch would be overwritten. */
    if ((op & 0x0f7f0000u) == 0x051f0000u) {
        if (rd == 15) return -1;
        target = (op & 0x00800000u) ? pc + 8 + (op & 0xfffu)
                                          : pc + 8 - (op & 0xfffu);
        if (!fh_literal_outside(target, inst[0].address, end)) return -1;
        fh_write32(out, cond | 0x059f0004u | (rd << 12));
        fh_write32(out + 4, cond | 0x05900000u | (rd << 16) | (rd << 12));
        fh_write32(out + 8, 0xea000004u);
        fh_write32(out + 12, (uint32_t)target);
        return 0;
    }
    /* ADR (ADD/SUB immediate, Rn=PC, S=0). */
    if ((op & 0x0fff0000u) == 0x028f0000u ||
        (op & 0x0fff0000u) == 0x024f0000u) {
        unsigned rotate = ((op >> 8) & 15u) * 2;
        uint32_t imm = op & 255u;
        if (rd == 15) return -1;
        if (rotate) imm = (imm >> rotate) | (imm << (32 - rotate));
        target = (op & 0x00800000u) ? pc + 8 + imm : pc + 8 - imm;
        fh_write32(out, cond | 0x059f0000u | (rd << 12));
        fh_write32(out + 4, 0xea000005u);
        fh_write32(out + 8, (uint32_t)target);
        return 0;
    }
    /* BX/BLX register (PC as operand is position dependent). */
    if ((op & 0x0ffffff0u) == 0x012fff10u ||
        (op & 0x0ffffff0u) == 0x012fff30u) {
        if ((op & 15u) == 15u) return -1;
    } else if ((op & 0x0e000000u) == 0x08000000u) {
        if (((op >> 16) & 15u) == 15u ||
            (!(op & 0x00100000u) && (op & 0x8000u))) return -1;
    } else if ((op & 0x0c000000u) == 0x04000000u) {
        if (((op >> 16) & 15u) == 15u || rd == 15u ||
            ((op & 0x02000000u) && (op & 15u) == 15u)) return -1;
    } else if ((op & 0x0c000000u) == 0) {
        /* MOVW/MOVT fields contain immediates, not register operands. */
        if ((op & 0x0fb00000u) == 0x03000000u) {
            if (rd == 15u) return -1;
        } else {
            unsigned opcode = (op >> 21) & 15u;
            if (rd == 15u ||
                ((opcode != 13u && opcode != 15u) && ((op >> 16) & 15u) == 15u) ||
                (!(op & 0x02000000u) && ((op & 15u) == 15u ||
                  ((op & 0x10u) && ((op >> 8) & 15u) == 15u)))) return -1;
        }
    } else if ((op & 0x0e000000u) == 0x0c000000u) {
        if (((op >> 16) & 15u) == 15u) return -1; /* e.g. VLDR literal */
    } else return -1;
    fh_write32(out, op);
    return 0;
}

static int fh_relocate_thumb(uint8_t* out, uint16_t a, uint16_t b,
                             unsigned size, uintptr_t pc,
                             const fh_instruction* inst, unsigned count,
                             uintptr_t end, uint8_t* base) {
    uintptr_t target = 0;
    unsigned rd = 0, condition = 14;
    int branch = 0, link = 0, literal = 0;
    if (size == 2) {
        if ((a & 0xf800u) == 0x4800u) {
            literal = 1; rd = (a >> 8) & 7u;
            target = ((pc + 4) & ~(uintptr_t)3) + (a & 255u) * 4;
        } else if ((a & 0xf800u) == 0xa000u) {
            rd = (a >> 8) & 7u;
            target = ((pc + 4) & ~(uintptr_t)3) + (a & 255u) * 4;
        } else if ((a & 0xf800u) == 0xe000u) {
            branch = 1; target = (pc + 4 + fh_sign_extend((a & 0x7ffu) << 1, 12)) | 1u;
        } else if ((a & 0xf000u) == 0xd000u) {
            condition = (a >> 8) & 15u;
            if (condition >= 14) return -1;
            branch = 1; target = (pc + 4 + fh_sign_extend((a & 255u) << 1, 9)) | 1u;
        } else {
            /* IT and CBZ/CBNZ need additional control-flow handling. */
            if (((a & 0xff00u) == 0xbf00u && (a & 15u)) ||
                (a & 0xf500u) == 0xb100u) return -1;
            if ((a & 0xfc00u) == 0x4400u &&
                (((a >> 3) & 15u) == 15u ||
                 ((a & 7u) | ((a >> 4) & 8u)) == 15u)) return -1;
            fh_write16(out, a);
            return 0;
        }
    } else if ((a & 0xff7fu) == 0xf85fu) {
        literal = 1; rd = b >> 12;
        target = (pc + 4) & ~(uintptr_t)3;
        target = (a & 0x80u) ? target + (b & 0xfffu) : target - (b & 0xfffu);
    } else if ((a & 0xfbffu) == 0xf20fu || (a & 0xfbffu) == 0xf2afu) {
        unsigned imm = ((a & 0x400u) << 1) | ((b & 0x7000u) >> 4) | (b & 255u);
        if (b & 0x8000u) return -1;
        rd = (b >> 8) & 15u;
        target = (pc + 4) & ~(uintptr_t)3;
        target = (a & 0x80u) ? target - imm : target + imm;
    } else if ((a & 0xf800u) == 0xf000u && (b & 0x8000u)) {
        unsigned s = (a >> 10) & 1u, j1 = (b >> 13) & 1u, j2 = (b >> 11) & 1u;
        uint32_t offset;
        branch = 1;
        if ((b & 0xd000u) == 0x8000u) { /* B<c>.W */
            condition = (a >> 6) & 15u;
            if (condition >= 14) return -1;
            offset = (s << 20) | (j2 << 19) | (j1 << 18) |
                     ((a & 63u) << 12) | ((b & 0x7ffu) << 1);
            target = (pc + 4 + fh_sign_extend(offset, 21)) | 1u;
        } else {
            offset = (s << 24) | ((!(j1 ^ s)) << 23) | ((!(j2 ^ s)) << 22) |
                     ((a & 0x3ffu) << 12) | ((b & 0x7ffu) << 1);
            link = (b & 0x4000u) != 0;
            if (link && !(b & 0x1000u)) { /* BLX immediate */
                if (b & 1u) return -1;
                target = ((pc + 4) & ~(uintptr_t)3) + fh_sign_extend(offset, 25);
            } else target = (pc + 4 + fh_sign_extend(offset, 25)) | 1u;
        }
    } else {
        /* Whitelist common position-independent Thumb-2 prologues. */
        int safe = 0;
        if (a == 0xe92du || a == 0xe8bdu) safe = !(b & 0x8000u);
        else if ((a & 0xffbfu) == 0xed2du || (a & 0xffbfu) == 0xecbdu) safe = 1;
        else if ((a & 0xfbf0u) == 0xf240u || (a & 0xfbf0u) == 0xf2c0u)
            safe = ((b >> 8) & 15u) != 15u && !(b & 0x8000u);
        else if ((a & 0xfe00u) == 0xf800u)
            safe = (a & 15u) != 15u && (b >> 12) != 15u &&
                   ((a & 0x80u) || (b & 0x800u) || (b & 15u) != 15u);
        else if ((a & 0xfe00u) == 0xf000u && !(b & 0x8000u)) {
            unsigned opcode = (a >> 5) & 15u;
            safe = ((b >> 8) & 15u) != 15u &&
                   ((a & 15u) != 15u || opcode == 2u || opcode == 3u);
        } else if ((a & 0xffe0u) == 0xeb00u || (a & 0xffe0u) == 0xeba0u ||
                   (a & 0xffe0u) == 0xea40u) {
            safe = ((b >> 8) & 15u) != 15u && (b & 15u) != 15u &&
                   ((a & 15u) != 15u || (a & 0xffefu) == 0xea4fu);
        } else if ((a & 0xfb70u) == 0xf200u)
            safe = (a & 15u) != 15u && ((b >> 8) & 15u) != 15u && !(b & 0x8000u);
        if (!safe) return -1;
        fh_write16(out, a); fh_write16(out + 2, b);
        return 0;
    }
    if (branch) {
        if (fh_branch_target(&target, inst, count, end, base, 1)) return -1;
        if (link) {
            fh_write16(out, 0xf8dfu); fh_write16(out + 2, 0xe004u);
            fh_write16(out + 4, 0xf8dfu); fh_write16(out + 6, 0xf004u);
            fh_write32(out + 8, (uint32_t)(uintptr_t)(out + FH_SLOT_SIZE) | 1u);
            fh_write32(out + 12, (uint32_t)target);
        } else if (condition < 14) {
            fh_write16(out, (uint16_t)(0xd000u | ((condition ^ 1u) << 8) | 14u));
            fh_jump(out + 4, target, 1);
        } else fh_jump(out, target, 1);
    } else {
        if (rd >= 13u) return -1;
        if (literal && !fh_literal_outside(target, inst[0].address, end)) return -1;
        fh_write16(out, 0xf8dfu);
        fh_write16(out + 2, (uint16_t)((rd << 12) | (literal ? 8u : 4u)));
        if (literal) {
            fh_write16(out + 4, (uint16_t)(0xf8d0u | rd));
            fh_write16(out + 6, (uint16_t)(rd << 12));
        }
        fh_write16(out + (literal ? 8 : 4), (uint16_t)(literal ? 0xe00au : 0xe00cu));
        fh_write32(out + (literal ? 12 : 8), (uint32_t)target);
    }
    return 0;
}

static void* farhook_install32(void* faddr, void* hfunc) {
    uintptr_t entry = (uintptr_t)faddr;
    uintptr_t start = entry & ~(uintptr_t)1;
    int thumb = (int)(entry & 1u);
    unsigned patch_size = thumb && (start & 2u) ? 10u : 8u;
    unsigned stolen = 0, count = 0, i;
    fh_instruction inst[FH_MAX_STOLEN];
    uint8_t patch[12];
    uint8_t* trampoline;
    if (!start || !hfunc || (!thumb && (start & 3u)) ||
        (!((uintptr_t)hfunc & 1u) && ((uintptr_t)hfunc & 3u))) return NULL;
    while (stolen < patch_size) {
        unsigned size = thumb ? fh_thumb_width(fh_read16((void*)(start + stolen))) : 4u;
        if (count == FH_MAX_STOLEN) return NULL;
        inst[count].address = start + stolen;
        inst[count++].size = size;
        stolen += size;
    }
    trampoline = (uint8_t*)mmap(NULL, FH_TRAMP_SIZE, PROT_READ | PROT_WRITE,
                               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (trampoline == MAP_FAILED) return NULL;
    for (i = 0; i < FH_TRAMP_SIZE; i += thumb ? 2u : 4u) {
        if (thumb) fh_write16(trampoline + i, 0xbf00u);
        else fh_write32(trampoline + i, 0xe1a00000u);
    }
    for (i = 0; i < count; ++i) {
        uint8_t* out = trampoline + i * FH_SLOT_SIZE;
        uintptr_t pc = inst[i].address;
        int result = thumb
            ? fh_relocate_thumb(out, fh_read16((void*)pc),
                inst[i].size == 4 ? fh_read16((void*)(pc + 2)) : 0,
                inst[i].size, pc, inst, count, start + stolen, trampoline)
            : fh_relocate_arm(out, fh_read32((void*)pc), pc, inst,
                              count, start + stolen, trampoline);
        if (result) {
            FH_LOG("Unsupported instruction in detour prologue\n");
            munmap(trampoline, FH_TRAMP_SIZE);
            return NULL;
        }
    }
    fh_jump(trampoline + count * FH_SLOT_SIZE, (start + stolen) | (unsigned)thumb, thumb);
    __builtin___clear_cache((char*)trampoline, (char*)trampoline + FH_TRAMP_SIZE);
    if (mprotect(trampoline, FH_TRAMP_SIZE, PROT_READ | PROT_EXEC) == -1 ||
        farhook_make_rwx((void*)start, stolen) == -1) {
        munmap(trampoline, FH_TRAMP_SIZE);
        return NULL;
    }
    /* Construct the complete patch before touching executable code. */
    if (thumb) {
        for (i = 0; i < stolen; i += 2) fh_write16(patch + i, 0xbf00u);
        fh_jump(patch + ((start & 2u) ? 2 : 0), (uintptr_t)hfunc, 1);
    } else fh_jump(patch, (uintptr_t)hfunc, 0);
    memcpy((void*)start, patch, stolen);
    __builtin___clear_cache((char*)start, (char*)start + stolen);
    return (void*)((uintptr_t)trampoline | (unsigned)thumb);
}

#endif // FARHOOK_RELOCATE_H
