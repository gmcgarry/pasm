/*-
 * Copyright (c) 2026 Gregory McGarry <g.mcgarry@ieee.org>
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OF THIS SOFTWARE.
 */

#include <stdint.h>
#include <string.h>

#include "as.h"
#include "error.h"
#include "obj.h"
#include "y.tab.h"

struct a64_mem cur_mem;

void
mflag(const char *flag)
{
	(void)flag;
}

void
machstart(int passno)
{
	(void)passno;
}

void
machfinish(int passno)
{
	(void)passno;
}

/* Support Apple/LLVM '//' line comments via MACH_LEX */
int
mach_lex(int c)
{
	if (c == '/') {
		int nc = nextchar();
		if (nc == '/') {
			do {
				c = nextchar();
			} while (c != '\n' && c != '\0');
			return c;
		}
		peekc = nc;
	}
	return 0;
}

#ifdef ELF
int
mach_elf_info(struct elf_target_info *info)
{
	info->elf_class = ELFCLASS64;
	info->elf_data = ELFDATA2LSB;
	info->e_machine = EM_AARCH64;
	info->e_flags = 0;
	info->use_rela = 1;
	return 1;
}

int
mach_elf_reloc(int reltype, int is_pcrel, int size, int64_t *addend)
{
	int tag = reltype & A64_RELO_MASK;

	(void)addend;
	switch (tag) {
	case A64_RELO_CALL26:   return R_AARCH64_CALL26;
	case A64_RELO_JUMP26:   return R_AARCH64_JUMP26;
	case A64_RELO_CONDBR19: return R_AARCH64_CONDBR19;
	case A64_RELO_TSTBR14:  return R_AARCH64_TSTBR14;
	case A64_RELO_ADR21:    return R_AARCH64_ADR_PREL_LO21;
	case A64_RELO_ADRP21:   return R_AARCH64_ADR_PREL_PG_HI21;
	case A64_RELO_ADD_LO12: return R_AARCH64_ADD_ABS_LO12_NC;
	case A64_RELO_LD_LIT19: return R_AARCH64_LD_PREL_LO19;
	case A64_RELO_LDST128:  return R_AARCH64_LDST128_ABS_LO12_NC;
	case A64_RELO_GOT_PAGE: return R_AARCH64_ADR_GOT_PAGE;
	case A64_RELO_GOT_LO12: return R_AARCH64_LD64_GOT_LO12_NC;
	case A64_RELO_LDST_LO12:
		if (size == 1) return R_AARCH64_LDST8_ABS_LO12_NC;
		if (size == 2) return R_AARCH64_LDST16_ABS_LO12_NC;
		if (size == 4) return R_AARCH64_LDST32_ABS_LO12_NC;
		if (size == 8) return R_AARCH64_LDST64_ABS_LO12_NC;
		return -1;
	default:
		break;
	}
	if (is_pcrel) {
		if (size == 8) return R_AARCH64_PREL64;
		if (size == 4) return R_AARCH64_PREL32;
		if (size == 2) return R_AARCH64_PREL16;
	} else {
		if (size == 8) return R_AARCH64_ABS64;
		if (size == 4) return R_AARCH64_ABS32;
		if (size == 2) return R_AARCH64_ABS16;
	}
	return -1;
}
#endif

static void
check_same_width(int r1, int r2)
{
	if (IS_64(r1) != IS_64(r2))
		serror("register width mismatch");
}

static int
encode_bitmask(int is64, uint64_t imm, uint32_t *out_n, uint32_t *out_immr, uint32_t *out_imms)
{
	unsigned size = is64 ? 64 : 32;
	uint64_t mask = is64 ? ~0ULL : 0xFFFFFFFFULL;
	unsigned esize;

	imm &= mask;
	if (imm == 0 || imm == mask)
		return 0;

	/* Find smallest repeating element size (2, 4, 8, 16, 32, 64) */
	for (esize = 2; esize <= size; esize <<= 1) {
		uint64_t emask = (esize == 64) ? ~0ULL : ((1ULL << esize) - 1ULL);
		uint64_t elem = imm & emask;
		uint64_t rep = elem;
		unsigned s;

		for (s = esize; s < size; s <<= 1)
			rep |= (rep << s);
		if ((rep & mask) == imm) {
			/* Check that elem is a single contiguous run of ones (possibly wrapped) */
			unsigned r, ones;
			uint64_t rot = elem;

			for (r = 0; r < esize; r++) {
				/* Rotate right by 1 within esize bits */
				uint64_t t = rot;
				if ((t & 1ULL) && !((t >> (esize - 1)) & 1ULL)) {
					/* Starts at bit 0, ends before esize-1 */
					break;
				}
				rot = (rot >> 1) | ((rot & 1ULL) << (esize - 1));
			}
			if (r == esize)
				return 0;
			/* Verify rot is (1 << ones) - 1 */
			if ((rot & (rot + 1ULL)) != 0)
				return 0;
			ones = 0;
			while ((rot >> ones) & 1ULL)
				ones++;
			*out_n = (esize == 64) ? 1U : 0U;
			*out_immr = (esize - r) % esize;
			*out_imms = ((~(esize * 2U - 1U)) & 0x3FU) | (ones - 1U);
			return 1;
		}
	}
	return 0;
}

void
emit_addsub_imm(int opc, int rd, int rn, expr_t imm, int shift, int mod)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;
	int64_t v = imm.val;

	check_same_width(rd, rn);
	if (IS_ZR(rd) && !(opc & 1))
		serror("xzr/wzr not valid as destination for add/sub immediate");
	if (IS_ZR(rn))
		serror("xzr/wzr not valid as source for add/sub immediate");
	if (IS_SP(rd) && (opc & 1))
		serror("sp/wsp not valid as destination for adds/subs immediate");

	if (mod == MOD_PAGEOFF || mod == MOD_GOTPAGEOFF) {
#ifdef OBJECT_FORMAT
		if (obj_is_active() && (imm.typ & S_SCTMASK) != S_ABS) {
			newrelo_addend(imm.typ, RELO4 | A64_RELO_ADD_LO12, (int64_t)imm.val);
			v = 0;
			shift = 0;
		} else
#endif
		{
			v = imm.val & 0xFFF;
			shift = 0;
		}
	} else if (v < 0 && v >= -4095 && shift == 0) {
		/* Convert add #-k -> sub #k and vice versa */
		opc ^= 2;
		v = -v;
	}
	if (v < 0 || v > 4095)
		serror("immediate out of range (0..4095)");

	emit4((sf << 31) | ((uint32_t)opc << 29) | (0x22U << 23) |
	      ((shift == 12 ? 1U : 0U) << 22) | (((uint32_t)v & 0xFFFU) << 10) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_addsub_reg(int opc, int rd, int rn, int rm, int sh_type, int sh_amt)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;

	check_same_width(rd, rn);
	check_same_width(rd, rm);
	if (IS_SP(rd) || IS_SP(rn) || IS_SP(rm)) {
		/* Extended register form when SP is involved: UXTX (3) for 64-bit, UXTW (2) for 32-bit */
		uint32_t opt = sf ? 3U : 2U;
		if (sh_type != SH_LSL || sh_amt < 0 || sh_amt > 4)
			serror("invalid shift for sp add/sub");
		emit4((sf << 31) | ((uint32_t)opc << 29) | (0x0BU << 24) | (1U << 21) |
		      ((uint32_t)REG_NUM(rm) << 16) | (opt << 13) | ((uint32_t)sh_amt << 10) |
		      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
		return;
	}
	if (sh_type == SH_ROR)
		serror("ror not valid for add/sub");
	if (sh_amt < 0 || sh_amt >= (sf ? 64 : 32))
		serror("shift amount out of range");

	emit4((sf << 31) | ((uint32_t)opc << 29) | (0x0BU << 24) |
	      ((uint32_t)sh_type << 22) | ((uint32_t)REG_NUM(rm) << 16) |
	      ((uint32_t)sh_amt << 10) | ((uint32_t)REG_NUM(rn) << 5) |
	      (uint32_t)REG_NUM(rd));
}

void
emit_cmp_imm(int is_cmn, int rn, expr_t imm, int shift)
{
	int zr = IS_64(rn) ? (31 | REG_64 | REG_ZR) : (31 | REG_ZR);
	emit_addsub_imm(is_cmn ? 1 : 3, zr, rn, imm, shift, MOD_NONE);
}

void
emit_cmp_reg(int is_cmn, int rn, int rm, int sh_type, int sh_amt)
{
	int zr = IS_64(rn) ? (31 | REG_64 | REG_ZR) : (31 | REG_ZR);
	emit_addsub_reg(is_cmn ? 1 : 3, zr, rn, rm, sh_type, sh_amt);
}

void
emit_logic_imm(int opc, int rd, int rn, uint64_t imm)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;
	uint32_t n, immr, imms;

	check_same_width(rd, rn);
	if ((opc & 1) != 0)
		serror("bic/orn/eon/bics do not support immediate operand");
	if (IS_SP(rd) && opc == 6)
		serror("sp not valid as destination for ands immediate");
	if (!encode_bitmask((int)sf, imm, &n, &immr, &imms)) {
		serror("invalid logical bitmask immediate");
		return;
	}
	emit4((sf << 31) | ((uint32_t)(opc >> 1) << 29) | (0x24U << 23) |
	      (n << 22) | (immr << 16) | (imms << 10) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_logic_reg(int opc, int rd, int rn, int rm, int sh_type, int sh_amt)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;

	check_same_width(rd, rn);
	check_same_width(rd, rm);
	if (IS_SP(rd))
		serror("sp/wsp not valid for logical register instruction");
	if (sh_amt < 0 || sh_amt >= (sf ? 64 : 32))
		serror("shift amount out of range");

	emit4((sf << 31) | ((uint32_t)(opc >> 1) << 29) | (0x0AU << 24) |
	      ((uint32_t)sh_type << 22) | ((uint32_t)(opc & 1) << 21) |
	      ((uint32_t)REG_NUM(rm) << 16) | ((uint32_t)sh_amt << 10) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_mov_reg(int rd, int rm)
{
	check_same_width(rd, rm);
	if (IS_SP(rd) || IS_SP(rm)) {
		/* MOV involving SP is encoded as ADD rd, rm, #0 */
		expr_t zero = { S_ABS, 0 };
		emit_addsub_imm(0, rd, rm, zero, 0, MOD_NONE);
		return;
	}
	/* MOV Xd, Xm is ORR Xd, XZR, Xm */
	emit_logic_reg(2, rd, IS_64(rd) ? (31 | REG_64 | REG_ZR) : (31 | REG_ZR), rm, SH_LSL, 0);
}

void
emit_movwide(int opc, int rd, int64_t imm16, int shift)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;

	if (imm16 < 0 || imm16 > 0xFFFF)
		serror("movz/movn/movk immediate out of range (0..65535)");
	if ((shift & 15) != 0 || shift < 0 || shift >= (sf ? 64 : 32))
		serror("invalid shift for movz/movn/movk");

	emit4((sf << 31) | ((uint32_t)opc << 29) | (0x25U << 23) |
	      ((uint32_t)(shift >> 4) << 21) | (((uint32_t)imm16 & 0xFFFFU) << 5) |
	      (uint32_t)REG_NUM(rd));
}

void
emit_mov_imm(int rd, int64_t val)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;
	uint64_t uval = sf ? (uint64_t)val : ((uint64_t)val & 0xFFFFFFFFULL);
	uint64_t inv = sf ? ~uval : ((~uval) & 0xFFFFFFFFULL);
	int hw;

	if (IS_SP(rd))
		serror("sp/wsp not valid for mov immediate");

	/* Try MOVZ with any 16-bit lane */
	for (hw = 0; hw < (sf ? 4 : 2); hw++) {
		if ((uval & ~(0xFFFFULL << (hw * 16))) == 0) {
			emit_movwide(2, rd, (int64_t)((uval >> (hw * 16)) & 0xFFFFULL), hw * 16);
			return;
		}
	}
	/* Try MOVN with any 16-bit lane */
	for (hw = 0; hw < (sf ? 4 : 2); hw++) {
		if ((inv & ~(0xFFFFULL << (hw * 16))) == 0) {
			emit_movwide(0, rd, (int64_t)((inv >> (hw * 16)) & 0xFFFFULL), hw * 16);
			return;
		}
	}
	/* Try ORR rd, zr, #bitmask */
	{
		uint32_t n, immr, imms;
		if (encode_bitmask((int)sf, uval, &n, &immr, &imms)) {
			emit4((sf << 31) | (1U << 29) | (0x24U << 23) |
			      (n << 22) | (immr << 16) | (imms << 10) |
			      (31U << 5) | (uint32_t)REG_NUM(rd));
			return;
		}
	}
	serror("immediate cannot be encoded in single mov instruction (use movz/movk)");
}

void
emit_shift_imm(int kind, int rd, int rn, int64_t amt)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;
	unsigned width = sf ? 64U : 32U;

	check_same_width(rd, rn);
	if (amt < 0 || (unsigned)amt >= width) {
		serror("shift amount out of range");
		return;
	}
	if (kind == SH_ROR) {
		/* ROR rd, rn, #amt -> EXTR rd, rn, rn, #amt */
		emit4((sf << 31) | (0x27U << 23) | (sf << 22) |
		      ((uint32_t)REG_NUM(rn) << 16) | ((uint32_t)amt << 10) |
		      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
		return;
	}
	if (kind == SH_LSL) {
		uint32_t immr = (width - (unsigned)amt) % width;
		uint32_t imms = width - 1U - (unsigned)amt;
		emit4((sf << 31) | (0x2U << 29) | (0x26U << 23) | (sf << 22) |
		      (immr << 16) | (imms << 10) |
		      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
	} else {
		/* LSR -> UBFM (opc=2), ASR -> SBFM (opc=0) */
		uint32_t opc = (kind == SH_ASR) ? 0U : 2U;
		uint32_t imms = width - 1U;
		emit4((sf << 31) | (opc << 29) | (0x26U << 23) | (sf << 22) |
		      ((uint32_t)amt << 16) | (imms << 10) |
		      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
	}
}

void
emit_shift_reg(int kind, int rd, int rn, int rm)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;

	check_same_width(rd, rn);
	check_same_width(rd, rm);
	if (IS_SP(rd))
		serror("sp/wsp not valid for logical register instruction");
	emit4((sf << 31) | (0x0D6U << 21) | ((uint32_t)REG_NUM(rm) << 16) |
	      ((8U + (uint32_t)kind) << 10) | ((uint32_t)REG_NUM(rn) << 5) |
	      (uint32_t)REG_NUM(rd));
}

void
emit_extend(int kind, int rd, int rn)
{
	/* kind: 0=sxtb, 1=sxth, 2=sxtw, 3=uxtb, 4=uxth */
	uint32_t sf = IS_64(rd) ? 1U : 0U;
	uint32_t opc = (kind < 3) ? 0U : 2U;	/* SBFM vs UBFM */
	uint32_t imms = (kind == 0 || kind == 3) ? 7U : ((kind == 1 || kind == 4) ? 15U : 31U);

	if (IS_64(rn))
		serror("source register for sxt*/uxt* must be 32-bit W register");
	if (kind == 2 && !sf)
		serror("sxtw requires 64-bit X destination register");
	if (kind >= 3 && sf) {
		/* uxtb/uxth always use 32-bit UBFM (zero-extends upper 32 bits automatically) */
		sf = 0;
	}
	emit4((sf << 31) | (opc << 29) | (0x26U << 23) | (sf << 22) |
	      (0U << 16) | (imms << 10) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_madd(int opc, int rd, int rn, int rm, int ra)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;

	check_same_width(rd, rn);
	check_same_width(rd, rm);
	if (IS_SP(rd))
		serror("sp/wsp not valid for logical register instruction");
	check_same_width(rd, ra);
	emit4((sf << 31) | (0x1BU << 24) | ((uint32_t)REG_NUM(rm) << 16) |
	      ((uint32_t)(opc & 1) << 15) | ((uint32_t)REG_NUM(ra) << 10) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_div(int is_signed, int rd, int rn, int rm)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;

	check_same_width(rd, rn);
	check_same_width(rd, rm);
	if (IS_SP(rd))
		serror("sp/wsp not valid for logical register instruction");
	emit4((sf << 31) | (0x0D6U << 21) | ((uint32_t)REG_NUM(rm) << 16) |
	      ((2U + (uint32_t)(is_signed ? 1 : 0)) << 10) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_csel(int opc, int rd, int rn, int rm, int cond)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;

	check_same_width(rd, rn);
	check_same_width(rd, rm);
	if (IS_SP(rd))
		serror("sp/wsp not valid for logical register instruction");
	emit4((sf << 31) | ((uint32_t)((opc >> 1) & 1) << 30) | (0x0D4U << 21) |
	      ((uint32_t)REG_NUM(rm) << 16) | ((uint32_t)(cond & 0xF) << 12) |
	      ((uint32_t)(opc & 1) << 10) | ((uint32_t)REG_NUM(rn) << 5) |
	      (uint32_t)REG_NUM(rd));
}

void
emit_cset(int is_mask, int rd, int cond)
{
	int zr = IS_64(rd) ? (31 | REG_64 | REG_ZR) : (31 | REG_ZR);
	/* cset -> csinc rd, zr, zr, invert(cond); csetm -> csinv rd, zr, zr, invert(cond) */
	emit_csel(is_mask ? 2 : 1, rd, zr, zr, cond ^ 1);
}

void
emit_unary(int opc, int rd, int rn)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;
	uint32_t op = (uint32_t)opc;

	check_same_width(rd, rn);
	if (opc == 3 && !sf)
		op = 2;		/* 32-bit rev uses opc=2 */
	if (opc == 2 && !sf)
		serror("rev32 requires 64-bit X registers");
	emit4((sf << 31) | 0x5AC00000U | (op << 10) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_branch26(int is_link, expr_t target)
{
	int rflags = RELO4 | RELPC | (is_link ? A64_RELO_CALL26 : A64_RELO_JUMP26);
	int64_t off = target.val - DOTVAL;

#ifdef OBJECT_FORMAT
	if (obj_is_active() && relo_needed(target.typ, rflags)) {
		newrelo_addend(target.typ, rflags, (int64_t)target.val);
		off = 0;
	} else
#endif
	if (pass != PASS_1) {
		if (off & 3)
			serror("misaligned branch target");
		if (off < -(1LL << 27) || off >= (1LL << 27))
			serror("branch target out of range");
	}
	emit4(((uint32_t)(is_link ? 1 : 0) << 31) | (0x05U << 26) |
	      ((uint32_t)(off >> 2) & 0x03FFFFFFU));
}

void
emit_bcond(int cond, expr_t target)
{
	int rflags = RELO4 | RELPC | A64_RELO_CONDBR19;
	int64_t off = target.val - DOTVAL;

#ifdef OBJECT_FORMAT
	if (obj_is_active() && relo_needed(target.typ, rflags)) {
		newrelo_addend(target.typ, rflags, (int64_t)target.val);
		off = 0;
	} else
#endif
	if (pass != PASS_1) {
		if (off & 3)
			serror("misaligned branch target");
		if (off < -(1LL << 20) || off >= (1LL << 20))
			serror("conditional branch target out of range");
	}
	emit4(0x54000000U | (((uint32_t)(off >> 2) & 0x7FFFFU) << 5) | ((uint32_t)cond & 0xFU));
}

void
emit_cbz(int is_nz, int rt, expr_t target)
{
	int rflags = RELO4 | RELPC | A64_RELO_CONDBR19;
	uint32_t sf = IS_64(rt) ? 1U : 0U;
	int64_t off = target.val - DOTVAL;

#ifdef OBJECT_FORMAT
	if (obj_is_active() && relo_needed(target.typ, rflags)) {
		newrelo_addend(target.typ, rflags, (int64_t)target.val);
		off = 0;
	} else
#endif
	if (pass != PASS_1) {
		if (off & 3)
			serror("misaligned branch target");
		if (off < -(1LL << 20) || off >= (1LL << 20))
			serror("cbz/cbnz target out of range");
	}
	emit4((sf << 31) | (0x34U << 24) | ((uint32_t)(is_nz ? 1 : 0) << 24) |
	      (((uint32_t)(off >> 2) & 0x7FFFFU) << 5) | (uint32_t)REG_NUM(rt));
}

void
emit_tbz(int is_nz, int rt, int bit, expr_t target)
{
	int rflags = RELO4 | RELPC | A64_RELO_TSTBR14;
	int64_t off = target.val - DOTVAL;

	if (bit < 0 || bit >= (IS_64(rt) ? 64 : 32))
		serror("tbz/tbnz bit number out of range");
#ifdef OBJECT_FORMAT
	if (obj_is_active() && relo_needed(target.typ, rflags)) {
		newrelo_addend(target.typ, rflags, (int64_t)target.val);
		off = 0;
	} else
#endif
	if (pass != PASS_1) {
		if (off & 3)
			serror("misaligned branch target");
		if (off < -(1LL << 15) || off >= (1LL << 15))
			serror("tbz/tbnz target out of range");
	}
	emit4(((uint32_t)((bit >> 5) & 1) << 31) | (0x36U << 24) |
	      ((uint32_t)(is_nz ? 1 : 0) << 24) | ((uint32_t)(bit & 0x1F) << 19) |
	      (((uint32_t)(off >> 2) & 0x3FFFU) << 5) | (uint32_t)REG_NUM(rt));
}

void
emit_br(int opc, int rn)
{
	emit4(0xD61F0000U | ((uint32_t)opc << 21) | ((uint32_t)REG_NUM(rn) << 5));
}

void
emit_adr(int is_page, int rd, expr_t target, int mod)
{
	int64_t imm;

	(void)mod;

#ifdef OBJECT_FORMAT
	if (obj_is_active()) {
		if (is_page && (target.typ & S_SCTMASK) != S_ABS) {
			int rtag = (mod == MOD_GOTPAGE) ? A64_RELO_GOT_PAGE : A64_RELO_ADRP21;
			newrelo_addend(target.typ, RELO4 | rtag, (int64_t)target.val);
			imm = 0;
			goto emit;
		}
		if (!is_page && relo_needed(target.typ, RELO4 | RELPC | A64_RELO_ADR21)) {
			newrelo_addend(target.typ, RELO4 | RELPC | A64_RELO_ADR21, (int64_t)target.val);
			imm = 0;
			goto emit;
		}
	}
#endif
	if (is_page) {
		int64_t tpage = target.val & ~0xFFFLL;
		int64_t ppage = DOTVAL & ~0xFFFLL;
		imm = (tpage - ppage) >> 12;
	} else {
		imm = target.val - DOTVAL;
	}
	if (pass != PASS_1 && (imm < -(1LL << 20) || imm >= (1LL << 20)))
		serror("adr/adrp target out of range");
emit:
	emit4(((uint32_t)(is_page ? 1 : 0) << 31) |
	      (((uint32_t)imm & 3U) << 29) | (0x10U << 24) |
	      ((((uint32_t)(imm >> 2)) & 0x7FFFFU) << 5) | (uint32_t)REG_NUM(rd));
}

static void
decode_ldst_size_opc(int flags, int rt, uint32_t *size_out, uint32_t *opc_out)
{
	int is_load = (flags & LDST_LOAD) != 0;
	int is_signed = (flags & LDST_SIGNED) != 0;
	int is_sw = (flags & LDST_SW) != 0;
	int bytes = flags & 0xF;
	int is64 = IS_64(rt);

	if (is_sw) {
		if (!is64) serror("ldrsw requires 64-bit X destination register");
		*size_out = 2;
		*opc_out = 2;
		return;
	}
	if (bytes == 1) {
		*size_out = 0;
		*opc_out = is_signed ? (is64 ? 2U : 3U) : (is_load ? 1U : 0U);
	} else if (bytes == 2) {
		*size_out = 1;
		*opc_out = is_signed ? (is64 ? 2U : 3U) : (is_load ? 1U : 0U);
	} else {
		*size_out = is64 ? 3U : 2U;
		*opc_out = is_load ? 1U : 0U;
	}
}

void
emit_ldst(int flags, int rt, const struct a64_mem *m)
{
	uint32_t size, opc;
	int64_t off = m->exp.val;

	decode_ldst_size_opc(flags, rt, &size, &opc);
	if (m->mode == AM_REG) {
		uint32_t sbit = 0;
		if (m->shift != 0) {
			if (m->shift != (int)size)
				serror("register-offset shift must be 0 or element size shift");
			sbit = 1;
		}
		emit4((size << 30) | (0x38U << 24) | (opc << 22) | (1U << 21) |
		      ((uint32_t)REG_NUM(m->index) << 16) | ((uint32_t)m->ext_opt << 13) | (sbit << 12) | (2U << 10) |
		      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(rt));
	} else if (m->mode == AM_UOFF) {
		int64_t scale = (int64_t)1 << size;
		if (m->mod == MOD_PAGEOFF || m->mod == MOD_GOTPAGEOFF) {
#ifdef OBJECT_FORMAT
			if (obj_is_active() && (m->exp.typ & S_SCTMASK) != S_ABS) {
				int rtag = (m->mod == MOD_GOTPAGEOFF) ? (RELO4 | A64_RELO_GOT_LO12) : ((int)scale | A64_RELO_LDST_LO12);
				newrelo_addend(m->exp.typ, rtag, (int64_t)m->exp.val);
				off = 0;
			} else
#endif
				off &= 0xFFF;
		}
		if (off < 0 || (off & (scale - 1)) != 0 || (off >> size) > 4095)
			serror("unsigned load/store offset out of range or misaligned");
		emit4((size << 30) | (0x39U << 24) | (opc << 22) |
		      (((uint32_t)(off >> size) & 0xFFFU) << 10) |
		      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(rt));
	} else {
		/* Pre-indexed (AM_PRE -> bits[11:10] = 3) or Post-indexed (AM_POST -> bits[11:10] = 1) */
		uint32_t idx = (m->mode == AM_PRE) ? 3U : 1U;
		if (off < -256 || off > 255)
			serror("pre/post-indexed offset out of range (-256..255)");
		emit4((size << 30) | (0x38U << 24) | (opc << 22) |
		      (((uint32_t)off & 0x1FFU) << 12) | (idx << 10) |
		      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(rt));
	}
}

void
emit_ldur(int flags, int rt, const struct a64_mem *m)
{
	uint32_t size, opc;
	int64_t off = m->exp.val;

	if (m->mode != AM_UOFF)
		serror("ldur/stur does not support pre/post-indexed addressing");
	decode_ldst_size_opc(flags, rt, &size, &opc);
	if (off < -256 || off > 255)
		serror("ldur/stur offset out of range (-256..255)");
	emit4((size << 30) | (0x38U << 24) | (opc << 22) |
	      (((uint32_t)off & 0x1FFU) << 12) |
	      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(rt));
}

void
emit_ldr_lit(int rt, expr_t target)
{
	int rflags = RELO4 | RELPC | A64_RELO_LD_LIT19;
	uint32_t opc = IS_64(rt) ? 1U : 0U;
	int64_t off = target.val - DOTVAL;

#ifdef OBJECT_FORMAT
	if (obj_is_active() && relo_needed(target.typ, rflags)) {
		newrelo_addend(target.typ, rflags, (int64_t)target.val);
		off = 0;
	} else
#endif
	if (pass != PASS_1) {
		if (off & 3)
			serror("misaligned literal offset");
		if (off < -(1LL << 20) || off >= (1LL << 20))
			serror("ldr literal target out of range");
	}
	emit4((opc << 30) | (0x18U << 24) |
	      (((uint32_t)(off >> 2) & 0x7FFFFU) << 5) | (uint32_t)REG_NUM(rt));
}

void
emit_ldpstp(int is_load, int rt1, int rt2, const struct a64_mem *m)
{
	uint32_t opc = IS_64(rt1) ? 2U : 0U;
	int shift = IS_64(rt1) ? 3 : 2;
	int64_t scale = (int64_t)1 << shift;
	int64_t off = m->exp.val;
	uint32_t mode_bits;

	check_same_width(rt1, rt2);
	if ((off & (scale - 1)) != 0 || (off >> shift) < -64 || (off >> shift) > 63)
		serror("ldp/stp offset out of range or misaligned");

	if (m->mode == AM_POST)
		mode_bits = 1U;		/* post-index: 0x288 / 0x28C */
	else if (m->mode == AM_PRE)
		mode_bits = 3U;		/* pre-index:  0x298 / 0x29C */
	else
		mode_bits = 2U;		/* signed off: 0x290 / 0x294 */

	emit4((opc << 30) | (5U << 27) | (mode_bits << 23) |
	      ((uint32_t)(is_load ? 1 : 0) << 22) |
	      (((uint32_t)(off >> shift) & 0x7FU) << 15) |
	      ((uint32_t)REG_NUM(rt2) << 10) |
	      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(rt1));
}

void
emit_ldst_fp(int flags, int ft, const struct a64_mem *m)
{
	uint32_t size = IS_128(ft) ? 0U : (IS_64(ft) ? 3U : 2U);
	int shift = IS_128(ft) ? 4 : (IS_64(ft) ? 3 : 2);
	uint32_t opc = (IS_128(ft) ? 2U : 0U) | ((flags & LDST_LOAD) ? 1U : 0U);
	int64_t off = m->exp.val;

	if ((flags & 0xF) != 0 || (flags & (LDST_SIGNED | LDST_SW)))
		serror("invalid load/store mnemonic for FP/SIMD register");
	if (m->mode == AM_REG) {
		uint32_t sbit = 0;
		if (m->shift != 0) {
			if (m->shift != shift)
				serror("register-offset shift must be 0 or element size shift");
			sbit = 1;
		}
		emit4((size << 30) | (0x3CU << 24) | (opc << 22) | (1U << 21) |
		      ((uint32_t)REG_NUM(m->index) << 16) | ((uint32_t)m->ext_opt << 13) | (sbit << 12) | (2U << 10) |
		      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(ft));
	} else if (m->mode == AM_UOFF) {
		int64_t scale = (int64_t)1 << shift;
		if (m->mod == MOD_PAGEOFF || m->mod == MOD_GOTPAGEOFF) {
#ifdef OBJECT_FORMAT
			if (obj_is_active() && (m->exp.typ & S_SCTMASK) != S_ABS) {
				int rtag = IS_128(ft) ? (RELO4 | A64_RELO_LDST128) : ((int)scale | A64_RELO_LDST_LO12);
				newrelo_addend(m->exp.typ, rtag, (int64_t)m->exp.val);
				off = 0;
			} else
#endif
				off &= 0xFFF;
		}
		if (off < 0 || (off & (scale - 1)) != 0 || (off >> shift) > 4095)
			serror("unsigned FP/SIMD load/store offset out of range or misaligned");
		emit4((size << 30) | (0x3DU << 24) | (opc << 22) |
		      (((uint32_t)(off >> shift) & 0xFFFU) << 10) |
		      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(ft));
	} else {
		uint32_t idx = (m->mode == AM_PRE) ? 3U : 1U;
		if (off < -256 || off > 255)
			serror("pre/post-indexed FP/SIMD offset out of range (-256..255)");
		emit4((size << 30) | (0x3CU << 24) | (opc << 22) |
		      (((uint32_t)off & 0x1FFU) << 12) | (idx << 10) |
		      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(ft));
	}
}

void
emit_ldpstp_fp(int is_load, int ft1, int ft2, const struct a64_mem *m)
{
	uint32_t opc = IS_128(ft1) ? 2U : (IS_64(ft1) ? 1U : 0U);
	int shift = IS_128(ft1) ? 4 : (IS_64(ft1) ? 3 : 2);
	int64_t scale = (int64_t)1 << shift;
	int64_t off = m->exp.val;
	uint32_t mode_bits;

	if ((IS_128(ft1) != IS_128(ft2)) || (IS_64(ft1) != IS_64(ft2)))
		serror("mismatched FP/SIMD register widths in ldp/stp");
	if ((off & (scale - 1)) != 0 || (off >> shift) < -64 || (off >> shift) > 63)
		serror("FP/SIMD ldp/stp offset out of range or misaligned");

	if (m->mode == AM_POST)
		mode_bits = 1U;
	else if (m->mode == AM_PRE)
		mode_bits = 3U;
	else
		mode_bits = 2U;

	emit4((opc << 30) | (0x0BU << 26) | (mode_bits << 23) |
	      ((uint32_t)(is_load ? 1 : 0) << 22) |
	      (((uint32_t)(off >> shift) & 0x7FU) << 15) |
	      ((uint32_t)REG_NUM(ft2) << 10) |
	      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(ft1));
}

void
emit_mull(int is_unsigned, int rd, int rn, int rm)
{
	emit4((is_unsigned ? 0x9BA07C00U : 0x9B207C00U) |
	      ((uint32_t)REG_NUM(rm) << 16) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_mrs_msr(int is_mrs, int rt, int sysreg)
{
	emit4((is_mrs ? 0xD5300000U : 0xD5100000U) |
	      (((uint32_t)sysreg & 0x7FFFU) << 5) | (uint32_t)REG_NUM(rt));
}

void
emit_fp_bin(int opc, int fd, int fn, int fm)
{
	uint32_t is64 = IS_64(fd) ? 1U : 0U;
	check_same_width(fd, fn);
	check_same_width(fd, fm);
	emit4(0x1E200800U | (is64 << 22) | ((uint32_t)REG_NUM(fm) << 16) |
	      ((uint32_t)opc << 12) | ((uint32_t)REG_NUM(fn) << 5) | (uint32_t)REG_NUM(fd));
}

void
emit_fp_un(int opc, int fd, int fn)
{
	uint32_t is64 = IS_64(fd) ? 1U : 0U;
	check_same_width(fd, fn);
	emit4(0x1E204000U | (is64 << 22) | ((uint32_t)opc << 15) |
	      ((uint32_t)REG_NUM(fn) << 5) | (uint32_t)REG_NUM(fd));
}

void
emit_fmov_fp(int fd, int fn)
{
	uint32_t is64 = IS_64(fd) ? 1U : 0U;
	check_same_width(fd, fn);
	emit4(0x1E204000U | (is64 << 22) | ((uint32_t)REG_NUM(fn) << 5) | (uint32_t)REG_NUM(fd));
}

void
emit_fmov_gpr_to_fp(int fd, int rn)
{
	uint32_t is64 = IS_64(fd) ? 1U : 0U;
	check_same_width(fd, rn);
	emit4(0x1E270000U | (is64 << 31) | (is64 << 22) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(fd));
}

void
emit_fmov_fp_to_gpr(int rd, int fn)
{
	uint32_t is64 = IS_64(rd) ? 1U : 0U;
	check_same_width(rd, fn);
	emit4(0x1E260000U | (is64 << 31) | (is64 << 22) |
	      ((uint32_t)REG_NUM(fn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_fcmp(int fn, int fm)
{
	uint32_t is64 = IS_64(fn) ? 1U : 0U;
	check_same_width(fn, fm);
	emit4(0x1E202000U | (is64 << 22) | ((uint32_t)REG_NUM(fm) << 16) |
	      ((uint32_t)REG_NUM(fn) << 5));
}

void
emit_fcvt(int fd, int fn)
{
	if (IS_64(fd) && !IS_64(fn))
		emit4(0x1E22C000U | ((uint32_t)REG_NUM(fn) << 5) | (uint32_t)REG_NUM(fd));
	else if (!IS_64(fd) && IS_64(fn))
		emit4(0x1E624000U | ((uint32_t)REG_NUM(fn) << 5) | (uint32_t)REG_NUM(fd));
	else
		serror("fcvt requires differing FP widths (s <-> d)");
}

void
emit_fp_int_cvt(int opc, int dst, int src)
{
	uint32_t sf, ftype, base;
	if (opc <= 1) {
		/* fcvtzs (0) / fcvtzu (1): gpr <- fpreg */
		sf = IS_64(dst) ? 1U : 0U;
		ftype = IS_64(src) ? 1U : 0U;
		base = (opc == 0) ? 0x1E380000U : 0x1E390000U;
	} else {
		/* scvtf (2) / ucvtf (3): fpreg <- gpr */
		sf = IS_64(src) ? 1U : 0U;
		ftype = IS_64(dst) ? 1U : 0U;
		base = (opc == 2) ? 0x1E220000U : 0x1E230000U;
	}
	emit4((sf << 31) | base | (ftype << 22) |
	      ((uint32_t)REG_NUM(src) << 5) | (uint32_t)REG_NUM(dst));
}

void
emit_fp_madd(int opc, int fd, int fn, int fm, int fa)
{
	uint32_t ftype = IS_64(fd) ? 1U : 0U;
	uint32_t o1 = (uint32_t)((opc >> 1) & 1);
	uint32_t o0 = (uint32_t)(opc & 1);
	check_same_width(fd, fn);
	check_same_width(fd, fm);
	check_same_width(fd, fa);
	emit4(0x1F000000U | (ftype << 22) | (o1 << 21) | ((uint32_t)REG_NUM(fm) << 16) |
	      (o0 << 15) | ((uint32_t)REG_NUM(fa) << 10) | ((uint32_t)REG_NUM(fn) << 5) |
	      (uint32_t)REG_NUM(fd));
}

void
emit_bitfield(int opc, int rd, int rn, int lsb, int width)
{
	uint32_t sf = IS_64(rd) ? 1U : 0U;
	int regbits = sf ? 64 : 32;
	uint32_t base, immr, imms;

	check_same_width(rd, rn);
	if (lsb < 0 || width < 1 || lsb + width > regbits) {
		serror("bitfield lsb/width out of range");
		return;
	}
	if (opc == 0) {		/* ubfx */
		base = 0x53000000U;
		immr = (uint32_t)lsb;
		imms = (uint32_t)(lsb + width - 1);
	} else if (opc == 1) {	/* sbfx */
		base = 0x13000000U;
		immr = (uint32_t)lsb;
		imms = (uint32_t)(lsb + width - 1);
	} else if (opc == 2) {	/* bfi */
		base = 0x33000000U;
		immr = (uint32_t)((-lsb) & (regbits - 1));
		imms = (uint32_t)(width - 1);
	} else {		/* bfxil */
		base = 0x33000000U;
		immr = (uint32_t)lsb;
		imms = (uint32_t)(lsb + width - 1);
	}
	emit4((sf << 31) | base | (sf << 22) | (immr << 16) | (imms << 10) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_ldxr_ar(int opc, int rt, int rn)
{
	uint32_t size = IS_64(rt) ? 3U : 2U;
	uint32_t base;
	switch (opc) {
	case 0: base = 0x085F7C00U; break;	/* ldxr */
	case 1: base = 0x085FFC00U; break;	/* ldaxr */
	case 2: base = 0x08DFFC00U; break;	/* ldar */
	default: base = 0x089FFC00U; break;	/* stlr */
	}
	emit4((size << 30) | base | ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rt));
}

void
emit_stxr(int is_rel, int rs, int rt, int rn)
{
	uint32_t size = IS_64(rt) ? 3U : 2U;
	uint32_t base = is_rel ? 0x0800FC00U : 0x08007C00U;
	emit4((size << 30) | base | ((uint32_t)REG_NUM(rs) << 16) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rt));
}

void
emit_ldpsw(int rt1, int rt2, const struct a64_mem *m)
{
	int64_t off = m->exp.val;
	uint32_t mode_bits;

	if ((off & 3) != 0 || (off >> 2) < -64 || (off >> 2) > 63)
		serror("ldpsw offset out of range or misaligned");
	if (m->mode == AM_POST)
		mode_bits = 1U;
	else if (m->mode == AM_PRE)
		mode_bits = 3U;
	else
		mode_bits = 2U;

	emit4((1U << 30) | (5U << 27) | (mode_bits << 23) | (1U << 22) |
	      (((uint32_t)(off >> 2) & 0x7FU) << 15) |
	      ((uint32_t)REG_NUM(rt2) << 10) |
	      ((uint32_t)REG_NUM(m->base) << 5) | (uint32_t)REG_NUM(rt1));
}

static void
check_same_vec(int v1, int v2)
{
	if (VEC_ARR(v1) != VEC_ARR(v2))
		serror("mismatched NEON vector register arrangements");
}

void
emit_vec_addsub(int opc, int vd, int vn, int vm)
{
	uint32_t q = VEC_IS_Q(vd) ? 1U : 0U;
	uint32_t sz = (uint32_t)VEC_SZ(vd);
	uint32_t u;

	check_same_vec(vd, vn);
	check_same_vec(vd, vm);
	if (opc == 0)
		u = 0U;
	else if (opc == 2)
		u = 1U;
	else {
		serror("adds/subs not valid for NEON vectors");
		return;
	}
	emit4((q << 30) | (u << 29) | 0x0E208400U | (sz << 22) |
	      ((uint32_t)REG_NUM(vm) << 16) | ((uint32_t)REG_NUM(vn) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_vec_mul(int opc, int vd, int vn, int vm)
{
	uint32_t q = VEC_IS_Q(vd) ? 1U : 0U;
	uint32_t sz = (uint32_t)VEC_SZ(vd);

	check_same_vec(vd, vn);
	check_same_vec(vd, vm);
	if (opc != 0)
		serror("mneg not valid for NEON vectors");
	if (sz == 3)
		serror("vector mul does not support .2d arrangement");
	emit4((q << 30) | 0x0E209C00U | (sz << 22) |
	      ((uint32_t)REG_NUM(vm) << 16) | ((uint32_t)REG_NUM(vn) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_vec_logic(int opc, int vd, int vn, int vm)
{
	uint32_t q = VEC_IS_Q(vd) ? 1U : 0U;
	uint32_t base;

	check_same_vec(vd, vn);
	check_same_vec(vd, vm);
	if (VEC_SZ(vd) != 0)
		serror("NEON bitwise/mov requires .8b or .16b arrangement");
	switch (opc) {
	case 0: base = 0x0E201C00U; break;	/* and */
	case 1: base = 0x0E601C00U; break;	/* bic */
	case 2: base = 0x0EA01C00U; break;	/* orr / mov */
	case 3: base = 0x0EE01C00U; break;	/* orn */
	case 4: base = 0x2E201C00U; break;	/* eor */
	default:
		serror("unsupported NEON bitwise operation");
		return;
	}
	emit4((q << 30) | base | ((uint32_t)REG_NUM(vm) << 16) |
	      ((uint32_t)REG_NUM(vn) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_vec_fp_bin(int opc, int vd, int vn, int vm)
{
	uint32_t q = VEC_IS_Q(vd) ? 1U : 0U;
	uint32_t vsz = (uint32_t)VEC_SZ(vd);
	uint32_t sz, base;

	check_same_vec(vd, vn);
	check_same_vec(vd, vm);
	if (vsz == 2)
		sz = 0U;	/* .2s / .4s */
	else if (vsz == 3)
		sz = 1U;	/* .2d */
	else {
		serror("NEON FP binary op requires .2s, .4s, or .2d arrangement");
		return;
	}
	switch (opc) {
	case 0: base = 0x2E20DC00U; break;	/* fmul */
	case 1: base = 0x2E20FC00U; break;	/* fdiv */
	case 2: base = 0x0E20D400U; break;	/* fadd */
	case 3: base = 0x0EA0D400U; break;	/* fsub */
	default:
		serror("unsupported NEON FP binary operation");
		return;
	}
	emit4((q << 30) | base | (sz << 22) | ((uint32_t)REG_NUM(vm) << 16) |
	      ((uint32_t)REG_NUM(vn) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_vec_fp_un(int opc, int vd, int vn)
{
	uint32_t q = VEC_IS_Q(vd) ? 1U : 0U;
	uint32_t vsz = (uint32_t)VEC_SZ(vd);
	uint32_t sz, base;

	check_same_vec(vd, vn);
	if (vsz == 2)
		sz = 0U;
	else if (vsz == 3)
		sz = 1U;
	else {
		serror("NEON FP unary op requires .2s, .4s, or .2d arrangement");
		return;
	}
	switch (opc) {
	case 1: base = 0x0EA0F800U; break;	/* fabs */
	case 2: base = 0x2EA0F800U; break;	/* fneg */
	case 3: base = 0x2EA1F800U; break;	/* fsqrt */
	default:
		serror("unsupported NEON FP unary operation");
		return;
	}
	emit4((q << 30) | base | (sz << 22) | ((uint32_t)REG_NUM(vn) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_vec_dup(int vd, int rn)
{
	uint32_t q = VEC_IS_Q(vd) ? 1U : 0U;
	uint32_t vsz = (uint32_t)VEC_SZ(vd);
	uint32_t imm5 = 1U << vsz;

	if (vsz == 3 && !IS_64(rn))
		serror("dup .2d requires 64-bit X register");
	if (vsz != 3 && IS_64(rn))
		serror("dup .8b/.16b/.4h/.8h/.2s/.4s requires 32-bit W register");
	emit4((q << 30) | 0x0E000C00U | (imm5 << 16) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_sys_imm(int opc, int64_t imm16)
{
	if (imm16 < 0 || imm16 > 0xFFFF)
		serror("system immediate out of range (0..65535)");
	emit4((uint32_t)opc | (((uint32_t)imm16 & 0xFFFFU) << 5));
}

void
emit_vec_ins_gpr(int vlane, int rn)
{
	uint32_t sz = (uint32_t)VEC_SZ(vlane);
	uint32_t idx = (uint32_t)VLANE_IDX(vlane);
	uint32_t imm5 = ((idx << 1) | 1U) << sz;

	if (sz == 3 && !IS_64(rn))
		serror("ins v.d[i] requires 64-bit X register");
	else if (sz < 3 && IS_64(rn))
		serror("ins v.b/h/s[i] requires 32-bit W register");
	emit4(0x4E001C00U | ((imm5 & 0x1FU) << 16) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(vlane));
}

void
emit_vec_ins_elem(int dst_lane, int src_lane)
{
	uint32_t sz = (uint32_t)VEC_SZ(dst_lane);
	uint32_t imm5, imm4;

	if (VEC_SZ(dst_lane) != VEC_SZ(src_lane)) {
		serror("ins element sizes must match");
		return;
	}
	imm5 = (((uint32_t)VLANE_IDX(dst_lane) << 1) | 1U) << sz;
	imm4 = (uint32_t)VLANE_IDX(src_lane) << sz;
	emit4(0x6E000400U | ((imm5 & 0x1FU) << 16) | ((imm4 & 0xFU) << 11) |
	      ((uint32_t)REG_NUM(src_lane) << 5) | (uint32_t)REG_NUM(dst_lane));
}

void
emit_vec_mov_to_gpr(int is_signed, int rd, int vlane)
{
	uint32_t sz = (uint32_t)VEC_SZ(vlane);
	uint32_t idx = (uint32_t)VLANE_IDX(vlane);
	uint32_t imm5 = ((idx << 1) | 1U) << sz;
	uint32_t q = IS_64(rd) ? 1U : 0U;
	uint32_t base = is_signed ? 0x0E002C00U : 0x0E003C00U;

	if (!is_signed && ((sz == 3) != (q == 1U)))
		serror("umov width mismatch");
	emit4((q << 30) | base | ((imm5 & 0x1FU) << 16) |
	      ((uint32_t)REG_NUM(vlane) << 5) | (uint32_t)REG_NUM(rd));
}

void
emit_vec_movi(int vd, int64_t imm)
{
	uint32_t q = VEC_IS_Q(vd) ? 1U : 0U;
	uint32_t sz = (uint32_t)VEC_SZ(vd);
	uint32_t op = 0U, cmode = 0U, imm8;

	if (imm < 0 || imm > 255) {
		serror("movi immediate out of range (0..255)");
		return;
	}
	imm8 = (uint32_t)imm;
	if (sz == 0) {
		cmode = 0xEU;
	} else if (sz == 1) {
		cmode = 0x8U;
	} else if (sz == 2) {
		cmode = 0x0U;
	} else {
		serror("movi .2d requires 64-bit byte-mask form");
		return;
	}
	emit4((q << 30) | (op << 29) | 0x0F000400U |
	      (((imm8 >> 5) & 7U) << 16) | (cmode << 12) |
	      ((imm8 & 0x1FU) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_vec_addv(int sd, int vn)
{
	uint32_t q = VEC_IS_Q(vn) ? 1U : 0U;
	uint32_t sz = (uint32_t)VEC_SZ(vn);

	if (sz != 2 || !q)
		serror("addv s-dest requires .4s vector");
	emit4((q << 30) | 0x0E31B800U | (sz << 22) |
	      ((uint32_t)REG_NUM(vn) << 5) | (uint32_t)REG_NUM(sd));
}

void
emit_vec_fmla(int is_sub, int vd, int vn, int vm)
{
	uint32_t q = VEC_IS_Q(vd) ? 1U : 0U;
	uint32_t sz = (uint32_t)VEC_SZ(vd);
	uint32_t fsz;

	check_same_vec(vd, vn);
	check_same_vec(vd, vm);
	if (sz == 2)
		fsz = 0U;
	else if (sz == 3 && q)
		fsz = 1U;
	else {
		serror("fmla/fmls requires .2s, .4s, or .2d vectors");
		return;
	}
	emit4((q << 30) | 0x0E20CC00U | ((uint32_t)(is_sub ? 1 : 0) << 23) | (fsz << 22) |
	      ((uint32_t)REG_NUM(vm) << 16) | ((uint32_t)REG_NUM(vn) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_vec_ldst1(int is_load, int vt, int rn)
{
	uint32_t q = VEC_IS_Q(vt) ? 1U : 0U;
	uint32_t sz = (uint32_t)VEC_SZ(vt);

	emit4((q << 30) | (is_load ? 0x0C407000U : 0x0C007000U) |
	      (sz << 10) | ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(vt));
}

void
emit_vec_widen(int opc, int vd, int vn, int vm)
{
	uint32_t sz = (uint32_t)VEC_SZ(vn);
	uint32_t u = (uint32_t)(opc & 1);
	uint32_t is_sub = (uint32_t)((opc >> 1) & 1);

	check_same_vec(vn, vm);
	if (VEC_IS_Q(vn) || !VEC_IS_Q(vd) || VEC_SZ(vd) != (int)(sz + 1) || sz > 2) {
		serror("widening NEON op requires 64-bit sources and 128-bit double-width dest");
		return;
	}
	emit4((u << 29) | 0x0E200000U | (sz << 22) | ((uint32_t)REG_NUM(vm) << 16) |
	      (is_sub << 13) | ((uint32_t)REG_NUM(vn) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_vec_xtn(int vd, int vn)
{
	uint32_t sz = (uint32_t)VEC_SZ(vd);

	if (VEC_IS_Q(vd) || !VEC_IS_Q(vn) || VEC_SZ(vn) != (int)(sz + 1) || sz > 2) {
		serror("xtn requires 128-bit source and 64-bit half-width dest");
		return;
	}
	emit4(0x0E212800U | (sz << 22) | ((uint32_t)REG_NUM(vn) << 5) | (uint32_t)REG_NUM(vd));
}

void
emit_cas(int opc, int rs, int rt, int rn)
{
	uint32_t size = IS_64(rs) ? 3U : 2U;
	uint32_t lbit = (uint32_t)(opc & 1);
	uint32_t o0 = (uint32_t)((opc >> 1) & 1);

	check_same_width(rs, rt);
	emit4((size << 30) | 0x08A07C00U | (lbit << 22) |
	      ((uint32_t)REG_NUM(rs) << 16) | (o0 << 15) |
	      ((uint32_t)REG_NUM(rn) << 5) | (uint32_t)REG_NUM(rt));
}
