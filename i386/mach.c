/*
 * Copyright (c) 1987, 1990, 1993, 2005 Vrije Universiteit, Amsterdam, The Netherlands.
 * All rights reserved.
 * 
 * Redistribution and use of the Amsterdam Compiler Kit in source and
 * binary forms, with or without modification, are permitted provided
 * that the following conditions are met:
 * 
 *    * Redistributions of source code must retain the above copyright
 *      notice, this list of conditions and the following disclaimer.
 * 
 *    * Redistributions in binary form must reproduce the above
 *      copyright notice, this list of conditions and the following
 *      disclaimer in the documentation and/or other materials provided
 *      with the distribution.
 * 
 *    * Neither the name of Vrije Universiteit nor the names of the
 *      software authors or contributors may be used to endorse or
 *      promote products derived from this software without specific
 *      prior written permission.
 * 
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS, AUTHORS, AND
 * CONTRIBUTORS ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL VRIJE UNIVERSITEIT OR ANY AUTHORS OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <assert.h>
#include <string.h>
#include <strings.h> /* strcasecmp() */

#include "as.h"
#include "error.h"
#include "obj.h"

#include "y.tab.h"


struct operand op_1, op_2;
int rel_1, rel_2;
int use32 = 1;
int address_long = 1;
int operand_long = 1;

char regindex_ind[8][8] = {
	{ 000,  010,    020,    030,    -1,     050,    060,    070 },
	{ 001,  011,    021,    031,    -1,     051,    061,    071 },
	{ 002,  012,    022,    032,    -1,     052,    062,    072 },
	{ 003,  013,    023,    033,    -1,     053,    063,    073 },
	{ 004,  014,    024,    034,    -1,     054,    064,    074 },
	{ 005,  015,    025,    035,    -1,     055,    065,    075 },
	{ 006,  016,    026,    036,    -1,     056,    066,    076 },
	{ 007,  017,    027,    037,    -1,     057,    067,    077 },
};

/* For 16-bit addressing: copied from i86 assembler */
char sr_m[8] = {
	-1,     -1,     -1,     7,      -1,     6,      4,      5
};

char dr_m[8][8] = {
	{ -1,     -1,     -1,     -1,     -1,     -1,     -1,     -1 },
	{ -1,     -1,     -1,     -1,     -1,     -1,     -1,     -1 },
	{ -1,     -1,     -1,     -1,     -1,     -1,     -1,     -1 },
	{ -1,     -1,     -1,     -1,     -1,     -1,     0,      1 },
	{ -1,     -1,     -1,     -1,     -1,     -1,     -1,     -1 },
	{ -1,     -1,     -1,     -1,     -1,     -1,     2,      3 },
	{ -1,     -1,     -1,     -1,     -1,     -1,     -1,     -1 },
	{ -1,     -1,     -1,     -1,     -1,     -1,     -1,     -1 }
};

void
mflag(const char* str)
{
	if (strcasecmp(str, "16") == 0) {
		use32 = address_long = operand_long = 0;
	} else if (strcasecmp(str, "32") == 0) {
		use32 = address_long = operand_long = 1;
	} else if (strcasecmp(str, "64") == 0) {
		use32 = address_long = operand_long = 2;
	}
}

int
mach_skip_keyword(const item_t *ip)
{
	extern const char *output_format;
	const char *n = ip->i_name;

	/*
	 * ACK-style segment override prefix keywords (eseg/cseg/sseg/dseg/
	 * fseg/gseg) do not exist in GAS/ELF and collide with C symbols.
	 */
#ifdef OBJECT_FORMAT
	if (use32 == 2 || obj_format_exists(output_format)) {
#else
	if (use32 == 2) {
#endif
		if (strlen(n) == 4 && strcmp(n + 1, "seg") == 0 &&
		    (n[0] == 'e' || n[0] == 'c' || n[0] == 's' ||
		     n[0] == 'd' || n[0] == 'f' || n[0] == 'g'))
			return 1;
	}
	return 0;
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

void
emit_prefixes(int op_flags, int reg_field, const struct operand *rm_op, int default_64)
{
	int is_16 = (op_flags & OP_W) != 0;
	int is_64 = (op_flags & OP_Q) != 0;
	int is_32 = 0;

	if (reg_field >= 0 && is_reg(reg_field)) {
		if (is_reg64(reg_field))
			is_64 = 1;
		else if (is_reg16(reg_field))
			is_16 = 1;
		else if ((reg_field & (IS_R32 | IS_R8)) == IS_R32)
			is_32 = 1;
	} else if (rm_op != NULL && is_reg(rm_op->reg)) {
		if (is_reg64(rm_op->reg))
			is_64 = 1;
		else if (is_reg16(rm_op->reg))
			is_16 = 1;
		else if ((rm_op->reg & (IS_R32 | IS_R8)) == IS_R32)
			is_32 = 1;
	}

	if (is_16 && !is_64)
		operand_long = 0;
	else if (use32 == 0 && is_32)
		operand_long = 1;

	/* Operand-size override prefix (0x66) */
	if ((!use32 && operand_long) || (use32 && !operand_long))
		emit1(0x66);

	/* Address-size override prefix (0x67) */
	if (address_long != use32)
		emit1(0x67);

	/* REX prefix (64-bit mode only) */
	if (use32 == 2) {
		int rex = 0;

		if (is_64 && !default_64)
			rex |= 0x40 | REXW;
		if (reg_field >= 0 && is_reg(reg_field)) {
			if (reg_field & 8)
				rex |= 0x40 | REXR;
			if (reg_field & IS_REX8)
				rex |= 0x40;
		}
		if (rm_op != NULL) {
			if (is_reg(rm_op->reg)) {
				if (rm_op->reg & 8)
					rex |= 0x40 | REXB;
				if (rm_op->reg & IS_REX8)
					rex |= 0x40;
			} else if (!is_expr(rm_op->reg)) {
				if (rm_op->base_hi)
					rex |= 0x40 | REXB;
				if (rm_op->index_hi)
					rex |= 0x40 | REXX;
			}
		}
		if (rex)
			emit1(rex);
	}
}

void
ea_1_16(int param)
{
	reg_1 &= 0xFF;
	if ((reg_1 & 070) || (param & ~070)) {
		serror("bad operand");
	}
	emit1(reg_1 | param);
	switch (reg_1 >> 6) {
	case 0:
		if (reg_1 == 6 || (reg_1 & 040)) {
			RELOMOVE(relonami, rel_1);
			newrelo(exp_1.typ, RELO2);
			emit2((int)exp_1.val);
		}
		break;
	case 1:
		emit1((int)exp_1.val);
		break;
	case 2:
		RELOMOVE(relonami, rel_1);
		newrelo(exp_1.typ, RELO2);
		emit2((int)exp_1.val);
		break;
	}
}

#ifdef ELF
int
mach_elf_info(struct elf_target_info *info)
{
	info->elf_data = ELFDATA2LSB;
	info->e_flags = 0;
	if (use32 == 2) {
		info->elf_class = ELFCLASS64;
		info->e_machine = EM_X86_64;
		info->use_rela = 1;
	} else {
		info->elf_class = ELFCLASS32;
		info->e_machine = EM_386;
		info->use_rela = 0;
	}
	return 1;
}

int
mach_elf_reloc(int reltype, int is_pcrel, int size, int64_t *addend)
{
	(void)addend;
	if (use32 == 2) {
		if (is_pcrel) {
			if (size == 4) {
				if (reltype & RELGOT)
					return R_X86_64_GOTPCREL;
				return (reltype & RELPLT) ? R_X86_64_PLT32 : R_X86_64_PC32;
			}
			if (size == 8)
				return R_X86_64_PC64;
			if (size == 2)
				return R_X86_64_PC16;
			if (size == 1)
				return R_X86_64_PC8;
		} else {
			if (size == 8)
				return R_X86_64_64;
			if (size == 4)
				return R_X86_64_32S;
			if (size == 2)
				return R_X86_64_16;
			if (size == 1)
				return R_X86_64_8;
		}
	} else {
		if (is_pcrel) {
			if (size == 4)
				return R_386_PC32;
			if (size == 2)
				return R_386_PC16;
			if (size == 1)
				return R_386_PC8;
		} else {
			if (size == 4)
				return R_386_32;
			if (size == 2)
				return R_386_16;
			if (size == 1)
				return R_386_8;
		}
	}
	return -1;
}
#endif

void
ea_1_imm(int param, int imm_bytes)
{
	DPRINTF(("ea_1: param=%o (reg/opcode), reg_1=0x%x, rm_1=0x%x, mod_1=0x%x, sib_1=0x%x, exp_1.val=0x%llx\n",
		param, reg_1, rm_1, mod_1, sib_1, exp_1.val));

	if (!address_long) {
		ea_1_16(param);
		return;
	}

	if (is_expr(reg_1)) {
		serror("bad operand");
		return;
	}

	/* register addressing first */
	if (is_reg(reg_1)) {
		emit1(0300 | param | (reg_1 & 07));
		return;
	}

	/* sib or not */
	if (rm_1 == 04) {
		emit1((mod_1 << 6) | param | 04);
		emit1(sib_1 | (reg_1 & 07));
	} else {
		emit1((mod_1 << 6) | param | (reg_1 & 07));
	}

	/* displacement */
	if ((mod_1 == 0 && (reg_1 & 07) == 5) || mod_1 == 2) {
		RELOMOVE(relonami, rel_1);
		if (rip_rel_1)
			emit_reloc_val(exp_1, RELO4 | RELPC | (op_1.got_rel ? RELGOT : 0), 4, imm_bytes);
		else
			emit_reloc_val(exp_1, RELO4, 4, 0);
	} else if (mod_1 == 1) {
		emit1((int)(exp_1.val));
	}
}

void
ea_1(int param)
{
	ea_1_imm(param, 0);
}

void
ea_2(int param)
{
	op_1 = op_2;
	RELOMOVE(rel_1, rel_2);
	ea_1_imm(param, 0);
}

int
checkscale(ADDR_T val)
{
	int v = (int)val;

	if (!address_long) {
		serror("scaling not allowed in 16-bit mode");
		return 0;
	}
	if (v != val) v = 0;
	switch (v) {
	case 1:
		return 0;
	case 2:
		return 1 << 6;
	case 4:
		return 2 << 6;
	case 8:
		return 3 << 6;
	default:
		serror("bad scale");
		return 0;
	}
	/*NOTREACHED*/
}

void
reverse(void)
{
	struct operand op;
	int r = rel_1;

	rel_1 = rel_2;
	rel_2 = r;
	op = op_1;
	op_1 = op_2;
	op_2 = op;
}

void
badsyntax(void)
{
	serror("bad operands");
}

void
regsize(int sz)
{
	int bit;

	bit = (sz & 1) ? 0 : IS_R8;
	if ((is_reg(reg_1) && (reg_1 & IS_R8) != bit) || (is_reg(reg_2) && (reg_2 & IS_R8) != bit))
		serror("register error");
	if (!address_long) {
		reg_1 &= ~010;
		reg_2 &= ~010;
	}
}

void
indexed(void)
{
	if (address_long) {
		mod_2 = 0;
		if (sib_2 == -1)
			serror("register error");
		if (rm_2 == 0 && reg_2 == 4) {
			/* base register sp/r12, no index register; use SIB without index */
			rm_2 = 04;
			sib_2 = 044;
		}
		if (reg_2 == 015) {
			reg_2 = 05;
			return;
		}
		if (small(exp_2.typ == S_ABS && fitb(exp_2.val), 3)) {
			if (small(exp_2.val == 0 && reg_2 != 5, 1)) {
			} else {
				mod_2 = 01;
			}
		} else if (small(0, 1)) {
		} else {
			mod_2 = 02;
		}
	} else {
		if (reg_2 & ~7)
			serror("register error");
		if (small(exp_2.typ == S_ABS && fitb(exp_2.val), 1)) {
			if (small(exp_2.val == 0 && reg_2 != 6, 1)) {
			} else {
				reg_2 |= 0100;
			}
		} else if (small(0, 1)) {
		} else {
			reg_2 |= 0200;
		}
	}
}

void
ebranch(int opc, expr_t exp)
{
	/*
	 * Conditional branching and near relative jumps.
	 * In 32-bit and 64-bit modes, near branch displacements are 32-bit (saving = 4, or 3 for jmp).
	 * In 16-bit mode, near branch displacements are 16-bit (saving = 2, or 1 for jmp).
	 */
	int sm;
	long dist;
	int saving = address_long ? 4 : 2;

	if (opc == 0xeb) /* jmp */
		saving--;
	dist = exp.val - (DOTVAL + 2);
	if (pass == PASS_2 && dist > 0 && !(exp.typ & S_DOT))
		dist -= sect[DOTSCT].s_gain;
	sm = dist > 0 ? fitb(dist - saving) : fitb(dist);
	if ((exp.typ & S_SCTMASK) != DOTSCT)
		sm = 0;
	if ((sm = small(sm, saving)) == 0) {
		if (opc == 0xeb) {
			emit1(0xe9);
		} else {
			emit1(0x0F);
			emit1(opc | 0x80);
		}
		emit_reloc_val(exp, (address_long ? RELO4 : RELO2) | RELPC | RELPLT, address_long ? 4 : 2, 0);
	} else {
		if (opc == 0xeb)
			emit1(opc);
		else
			emit1(opc | 0x70);
		emit1((int)dist);
	}
}

void
branch(int opc, expr_t exp)
{
	/*
	 * LOOP, JCXZ, etc. branch instructions.
	 * Offset must fit in a signed byte.
	 */
	long dist;

	dist = exp.val - (DOTVAL + 2);
	if (pass == PASS_2 && dist > 0 && !(exp.typ & S_DOT))
		dist -= sect[DOTSCT].s_gain;
	fit((exp.typ & ~S_DOT) == DOTSCT && fitb(dist));
	emit1(opc);
	emit1((int)dist);
}

void
pushop(int opc)
{
	int base = opc & OP_MASK;

	regsize(1);
	if (is_segreg(reg_1)) {
		/* segment register */
		if ((reg_1 & 07) <= 3)
			emit1(6 | base | ((reg_1 & 7) << 3));
		else {
			emit1(0x0F);
			emit1(0200 | base | ((reg_1 & 7) << 3));
		}
	} else if (is_reg(reg_1)) {
		/* normal register (default 64-bit in 64-bit mode, no REX.W needed) */
		emit_prefixes(opc, -1, &op_1, 1);
		emit1(0120 | (base << 3) | (reg_1 & 7));
	} else if (base == 0) {
		if (is_expr(reg_1)) {
			emit_prefixes(opc, -1, NULL, 1);
			if (small(exp_1.typ == S_ABS && fitb(exp_1.val), operand_long ? 3 : 1)) {
				emit1(0152);
				emit1((int)(exp_1.val));
			} else {
				emit1(0150);
				RELOMOVE(relonami, rel_1);
				opsize_exp(exp_1, 1);
			}
		} else {
			emit_prefixes(opc, -1, &op_1, 1);
			emit1(0xFF);
			ea_1(6 << 3);
		}
	} else {
		emit_prefixes(opc, -1, &op_1, 1);
		emit1(0217);
		ea_1(0 << 3);
	}
}

void
opsize_exp(expr_t exp, int nobyte)
{
	if (!nobyte) {
		emit_reloc_val(exp, RELO1, 1, 0);
	} else if (operand_long) {
		emit_reloc_val(exp, RELO4, 4, 0);
	} else {
		emit_reloc_val(exp, RELO2, 2, 0);
	}
}

void
adsize_exp(expr_t exp, int relpc)
{
	if (address_long) {
		emit_reloc_val(exp, RELO4 | relpc, 4, 0);
	} else {
		emit_reloc_val(exp, RELO2 | relpc, 2, 0);
	}
}

static int
resolve_size1(int opc)
{
	int base = opc & OP_MASK;

	if ((opc & OP_AUTO) && (base & 1) && is_reg(reg_1) && (reg_1 & IS_R8))
		base &= ~1;
	reg_2 = 0;
	regsize(base);
	return base;
}

static int
resolve_size2(int opc)
{
	int base = opc & OP_MASK;

	if ((opc & OP_AUTO) && (base & 1)) {
		if ((is_reg(reg_1) && (reg_1 & IS_R8)) || (is_reg(reg_2) && (reg_2 & IS_R8)))
			base &= ~1;
	}
	regsize(base);
	return base;
}

void
addop(int opc)
{
	int base = resolve_size2(opc);

	DPRINTF(("addop: reg_1=0x%x, reg_2=0x%x\n", reg_1, reg_2));
	if (is_reg(reg_2)) {
		/* Add register to register or memory */
		emit_prefixes(opc, reg_2, &op_1, 0);
		emit1(base);
		ea_1((reg_2 & 7) << 3);
	} else if (is_acc(reg_1) && is_expr(reg_2) &&
		   !((base & 1) && exp_2.typ == S_ABS && fitb(exp_2.val))) {
		/* Add immediate to accumulator (skip when imm8 encoding 0x83 is shorter) */
		emit_prefixes(opc, -1, &op_1, 0);
		emit1(base | 4);
		RELOMOVE(relonami, rel_2);
		opsize_exp(exp_2, base & 1);
	} else if (is_expr(reg_2)) {
		int imm_bytes;

		DPRINTF(("add immediate (ea_2) to register or memory (ea_1)\n"));
		emit_prefixes(opc, -1, &op_1, 0);
		if ((base & 1) == 0) {
			emit1(0200);
			imm_bytes = 1;
		} else if (!small(exp_2.typ == S_ABS && fitb(exp_2.val), operand_long ? 3 : 1)) {
			emit1(0201);
			imm_bytes = operand_long ? 4 : 2;
		} else {
			emit1(0203);
			base &= ~1;
			imm_bytes = 1;
		}
		ea_1_imm(base & 070, imm_bytes);
		RELOMOVE(relonami, rel_2);
		opsize_exp(exp_2, base & 1);
	} else if (is_reg(reg_1)) {
		/* Add register or memory to register */
		emit_prefixes(opc, reg_1, &op_2, 0);
		emit1(base | 2);
		ea_2((reg_1 & 7) << 3);
	} else {
		badsyntax();
	}
}

void
rolop(int opc)
{
	int base;
	int oreg;

	oreg = reg_2;
	base = resolve_size1(opc);
	emit_prefixes(opc, -1, &op_1, 0);
	if ((oreg & (IS_R8 | 017)) == (IS_R8 | 1)) {
		/* %cl register */
		emit1(0322 | (base & 1));
		ea_1(base & 070);
	} else if (is_expr(oreg)) {
		if (small(exp_2.typ == S_ABS && exp_2.val == 1, 1)) {
			/* shift by 1 */
			emit1(0320 | (base & 1));
			ea_1(base & 070);
		} else {
			/* shift by byte count */
			emit1(0300 | (base & 1));
			ea_1_imm(base & 070, 1);
			RELOMOVE(relonami, rel_2);
			newrelo(exp_2.typ, RELO1);
			emit1((int)(exp_2.val));
		}
	} else {
		badsyntax();
	}
}

/* single-operand shift/rotate (GAS): implicit shift by 1 */
void
rolop1(int opc)
{
	int base = resolve_size1(opc);

	emit_prefixes(opc, -1, &op_1, 0);
	emit1(0320 | (base & 1));
	ea_1(base & 070);
}

void
incop(int opc)
{
	int base = resolve_size1(opc);

	emit_prefixes(opc, -1, &op_1, 0);
	/* 1-byte INC/DEC (0x40..0x4F) do NOT exist in 64-bit mode (they are REX prefixes) */
	if (use32 != 2 && (base & 1) && is_reg(reg_1)) {
		emit1(0100 | (base & 010) | (reg_1 & 7));
	} else {
		emit1(0376 | (base & 1));
		ea_1(base & 010);
	}
}

void
notop(int opc)
{
	int base = resolve_size1(opc);

	emit_prefixes(opc, -1, &op_1, 0);
	emit1(0366 | (base & 1));
	ea_1(base & 070);
}

void
callop(int opc)
{
	regsize(1);
	if (is_reg(reg_1)) {
		serror("bad operand (use '*' for indirect call/jmp)");
		return;
	}
	if (opc == (040 + (0351 << 8))) {
		RELOMOVE(relonami, rel_1);
		ebranch(0xeb, exp_1);
	} else {
		emit1(opc >> 8);
		RELOMOVE(relonami, rel_1);
		emit_reloc_val(exp_1, (address_long ? RELO4 : RELO2) | RELPC | RELPLT, address_long ? 4 : 2, 0);
	}
}

void
call_ind(int opc)
{
	/* Indirect near call/jmp (*r/m): default 64-bit in 64-bit mode (no REX.W needed) */
	emit_prefixes(0, -1, &op_1, 1);
	emit1(0xFF);
	ea_1(opc & 070);
}

void
xchg(int opc)
{
	int base = resolve_size2(opc);

	if (!is_reg(reg_1) || is_acc(reg_2)) {
		reverse();
	}
	if (base == 1 && is_acc(reg_1) && is_reg(reg_2)) {
		emit_prefixes(opc, -1, &op_2, 0);
		emit1(0220 | (reg_2 & 7));
	} else if (is_reg(reg_1)) {
		emit_prefixes(opc, reg_1, &op_2, 0);
		emit1(0206 | base);
		ea_2((reg_1 & 7) << 3);
	} else {
		badsyntax();
	}
}

void
test(int opc)
{
	int base = resolve_size2(opc);

	if (is_reg(reg_2) || is_expr(reg_1))
		reverse();
	if (is_expr(reg_2)) {
		if (is_acc(reg_1)) {
			emit_prefixes(opc, -1, &op_1, 0);
			emit1(0250 | base);
			RELOMOVE(relonami, rel_2);
			opsize_exp(exp_2, base & 1);
		} else {
			int imm_bytes;

			emit_prefixes(opc, -1, &op_1, 0);
			imm_bytes = (base & 1) ? (operand_long ? 4 : 2) : 1;
			emit1(0366 | base);
			ea_1_imm(0 << 3, imm_bytes);
			RELOMOVE(relonami, rel_2);
			opsize_exp(exp_2, base & 1);
		}
	} else if (is_reg(reg_1)) {
		emit_prefixes(opc, reg_1, &op_2, 0);
		emit1(0204 | base);
		ea_2((reg_1 & 7) << 3);
	} else {
		badsyntax();
	}
}

void
mov(int opc)
{
	int base = resolve_size2(opc);

	DPRINTF(("MOV: reg1=%x, reg2=%x, rm1=%x, rm2=%x\n", reg_1, reg_2, rm_1, rm_2));
	if (is_segreg(reg_1)) {
		/* to segment register */
		emit_prefixes(opc, -1, &op_2, 0);
		emit1(0216);
		ea_2((reg_1 & 07) << 3);
	} else if (is_segreg(reg_2)) {
		/* from segment register */
		emit_prefixes(opc, -1, &op_1, 0);
		emit1(0214);
		ea_1((reg_2 & 07) << 3);
	} else if (is_expr(reg_2)) {
		/* from immediate */
		if (is_reg(reg_1)) {
			if (use32 == 2 && is_reg64(reg_1)) {
				emit_prefixes(opc, -1, &op_1, 0);
				if (exp_2.typ == S_ABS && !fit32(exp_2.val)) {
					/* 64-bit immediate: REX.W + 0xB8+rd + imm64 */
					emit1(0270 | (reg_1 & 7));
					emit8(exp_2.val);
				} else {
					/* 32-bit sign-extended immediate: REX.W + 0xC7 /0 + imm32 */
					emit1(0307);
					ea_1(0 << 3);
					RELOMOVE(relonami, rel_2);
					emit_reloc_val(exp_2, RELO4, 4, 0);
				}
			} else {
				emit_prefixes(opc, -1, &op_1, 0);
				emit1(0260 | (base << 3) | (reg_1 & 7));
				RELOMOVE(relonami, rel_2);
				opsize_exp(exp_2, base & 1);
			}
		} else {
			int imm_bytes;

			emit_prefixes(opc, -1, &op_1, 0);
			imm_bytes = (base & 1) ? (operand_long ? 4 : 2) : 1;
			emit1(0306 | base);
			ea_1_imm(0 << 3, imm_bytes);
			RELOMOVE(relonami, rel_2);
			opsize_exp(exp_2, base & 1);
		}
	} else if (use32 != 2 && !rip_rel_1 && rm_1 == 05 && is_acc(reg_2)) {
		/* from accumulator to memory (displacement, 16/32-bit modes only) */
		emit_prefixes(opc, -1, &op_2, 0);
		emit1(0242 | base);
		RELOMOVE(relonami, rel_1);
		adsize_exp(exp_1, 0);
	} else if (use32 != 2 && !rip_rel_2 && rm_2 == 05 && is_acc(reg_1)) {
		/* from memory (displacement) to accumulator (16/32-bit modes only) */
		emit_prefixes(opc, -1, &op_1, 0);
		emit1(0240 | base);
		RELOMOVE(relonami, rel_2);
		adsize_exp(exp_2, 0);
	} else if (is_reg(reg_2)) {
		/* from register to memory or register */
		emit_prefixes(opc, reg_2, &op_1, 0);
		emit1(0210 | base);
		ea_1((reg_2 & 07) << 3);
	} else if (is_reg(reg_1)) {
		/* from memory or register to register */
		emit_prefixes(opc, reg_1, &op_2, 0);
		emit1(0212 | base);
		ea_2((reg_1 & 07) << 3);
	} else {
		badsyntax();
	}
}

void
movsxd(int reg)
{
	if (use32 != 2) {
		serror("movsxd/movslq only valid in 64-bit mode");
		return;
	}
	emit_prefixes(OP_Q, reg, &op_2, 0);
	emit1(0x63);
	ea_2((reg & 7) << 3);
}

void
leaop(int opc, int reg, int is_two_byte)
{
	emit_prefixes(opc, reg, &op_2, 0);
	if (is_two_byte)
		emit1(0x0F);
	emit1(opc & OP_MASK);
	ea_2((reg & 7) << 3);
}

void
extendop(int opc, int reg)
{
	emit_prefixes(opc, reg, &op_2, 0);
	emit1(0x0F);
	emit1(opc & OP_MASK);
	ea_2((reg & 7) << 3);
}

void
extshft(int opc, int reg)
{
	int base = opc & OP_MASK;

	if (reg < 0) {
		/* 2-operand form: shld/shrd src_reg, dst_rm (implicit %cl) */
		if (!is_reg(reg_1)) {
			badsyntax();
			return;
		}
		emit_prefixes(opc, reg_1, &op_2, 0);
		emit1(0x0F);
		emit1(base | 1);
		ea_2((reg_1 & 7) << 3);
		return;
	}

	/* 3-operand AT&T form: shld/shrd count ($imm8 or %cl), src_reg, dst_rm */
	emit_prefixes(opc, reg, &op_2, 0);
	emit1(0x0F);
	if ((reg_1 & (IS_R8 | 017)) == (IS_R8 | 1)) {
		/* %cl register */
		emit1(base | 1);
		ea_2((reg & 7) << 3);
	} else if (is_expr(reg_1)) {
		expr_t cnt = exp_1;
		int cnt_rel = rel_1;
		rel_1 = 0;

		emit1(base);
		op_1 = op_2;
		RELOMOVE(rel_1, rel_2);
		ea_1_imm((reg & 7) << 3, 1);
		RELOMOVE(relonami, cnt_rel);
		newrelo(cnt.typ, RELO1);
		emit1((int)(cnt.val));
	} else {
		badsyntax();
	}
}

void
bittestop(int opc)
{
	int base = opc & OP_MASK;

	regsize(1);
	if (is_expr(reg_2)) {
		emit_prefixes(opc, -1, &op_1, 0);
		emit1(0x0F);
		emit1(0272);
		ea_1_imm(base << 3, 1);
		RELOMOVE(relonami, rel_2);
		newrelo(exp_2.typ, RELO1);
		emit1((int)(exp_2.val));
	} else if (is_reg(reg_2)) {
		emit_prefixes(opc, reg_2, &op_1, 0);
		emit1(0x0F);
		emit1(0203 | (base << 3));
		ea_1((reg_2 & 7) << 3);
	} else {
		badsyntax();
	}
}

void
imul(int opc, int reg)
{
	regsize(1);
	if (reg < 0) {
		/* 1-operand: imul r/m */
		emit_prefixes(opc, -1, &op_2, 0);
		emit1(0367);
		ea_2(050);
		return;
	}

	if (is_expr(reg_1)) {
		/* Handle imul $imm, r/m, reg where ea_ea reversed into op_1=r/m, op_2=$imm */
		reverse();
	}

	if (is_expr(reg_2)) {
		/* 3-operand (or 2-operand $imm, reg): imul $imm, r/m, reg */
		emit_prefixes(opc, reg, &op_1, 0);
		if (small(exp_2.typ == S_ABS && fitb(exp_2.val), operand_long ? 3 : 1)) {
			emit1(0153);
			ea_1_imm((reg & 7) << 3, 1);
			emit1((int)(exp_2.val));
		} else {
			emit1(0151);
			ea_1_imm((reg & 7) << 3, operand_long ? 4 : 2);
			RELOMOVE(relonami, rel_2);
			opsize_exp(exp_2, 1);
		}
	} else {
		/* 2-operand: imul r/m, reg */
		emit_prefixes(opc, reg, &op_2, 0);
		emit1(0x0F);
		emit1(0257);
		ea_2((reg & 7) << 3);
	}
}

/* ---------- SSE / SSE2 scalar & packed floating-point ---------- */

static void
emit_sse_prefix_rex(int flags, int reg_num, int rm_is_xmm, int rm_xmm, const struct operand *rm_op)
{
	int pfx = (flags >> 8) & 3;
	int rex = 0;

	if (pfx == 1)
		emit1(0x66);
	else if (pfx == 2)
		emit1(0xF3);
	else if (pfx == 3)
		emit1(0xF2);

	if (use32 == 2) {
		if (flags & SSE_W)
			rex |= REXW;
		if (reg_num >= 8)
			rex |= REXR;
		if (rm_is_xmm) {
			if (rm_xmm >= 8)
				rex |= REXB;
		} else if (rm_op) {
			if (is_reg(rm_op->reg)) {
				if (rm_op->reg & 8)
					rex |= REXB;
			} else {
				if (rm_op->base_hi)
					rex |= REXB;
				if (rm_op->index_hi)
					rex |= REXX;
			}
		}
		if (rex)
			emit1(0x40 | rex);
	} else if ((flags & SSE_W) || reg_num >= 8 || (rm_is_xmm && rm_xmm >= 8)) {
		serror("SSE register/operand requires 64-bit mode");
	}
	emit1(0x0F);
}

void
sse_rm_xmm(int flags, int dst_xmm, int src_is_xmm, int src_xmm)
{
	emit_sse_prefix_rex(flags, dst_xmm, src_is_xmm, src_xmm, src_is_xmm ? NULL : &op_2);
	emit1(flags & 0xFF);
	if (src_is_xmm)
		emit1(0xC0 | ((dst_xmm & 7) << 3) | (src_xmm & 7));
	else
		ea_2((dst_xmm & 7) << 3);
}

void
sse_xmm_rm(int flags, int src_xmm)
{
	emit_sse_prefix_rex(flags, src_xmm, 0, 0, &op_1);
	emit1(flags & 0xFF);
	ea_1((src_xmm & 7) << 3);
}

void
sse_cvt_i2f(int flags, int dst_xmm)
{
	if (is_reg64(reg_2))
		flags |= SSE_W;
	sse_rm_xmm(flags, dst_xmm, 0, 0);
}

void
sse_cvt_f2i(int flags, int dst_reg, int src_is_xmm, int src_xmm)
{
	if (is_reg64(dst_reg))
		flags |= SSE_W;
	sse_rm_xmm(flags, dst_reg & 0xF, src_is_xmm, src_xmm);
}

void
sse_movq_to_xmm(int opc, int dst_xmm)
{
	if ((opc & OP_Q) == 0)
		serror("XMM operand requires movq");
	op_2 = op_1;
	RELOMOVE(rel_2, rel_1);
	if (is_reg64(reg_2))
		sse_rm_xmm(SSE_66 | SSE_W | 0x6E, dst_xmm, 0, 0);
	else if (!is_reg(reg_2))
		sse_rm_xmm(SSE_F3 | 0x7E, dst_xmm, 0, 0);
	else
		badsyntax();
}

void
sse_movq_from_xmm(int opc, int src_xmm)
{
	if ((opc & OP_Q) == 0)
		serror("XMM operand requires movq");
	if (is_reg64(reg_1))
		sse_xmm_rm(SSE_66 | SSE_W | 0x7E, src_xmm);
	else if (!is_reg(reg_1))
		sse_xmm_rm(SSE_66 | 0xD6, src_xmm);
	else
		badsyntax();
}
