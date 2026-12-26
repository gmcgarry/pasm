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
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE IMPLIED WARRANTIES OF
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

#include "as.h"
#include "error.h"
#include "y.tab.h"

int deviceid = DEVICE_STM8;
struct operand cur_op, op_1, op_2;


static void
check_stm8(void)
{
	if (deviceid != DEVICE_STM8)
		serror("STM8 instruction not supported on selected device");
}

static int
is_short_expr(const expr_t *e, int wide, int gain)
{
	int known = ((e->typ & S_SCTMASK) == S_ABS) ||
	            ((e->typ & S_SCTMASK) == DOTSCT);
	if (wide)
		return 0;
	return small(known && fitx(e->val, 8), gain);
}

static void
emit_addr8(const expr_t *e)
{
	if (pass == PASS_3 && (e->val < -128 || e->val > 255))
		serror("8-bit value out of range");
	newrelo(e->typ, RELO1);
	emit1((int)e->val);
}

static void
emit_addr16(const expr_t *e)
{
	newrelo(e->typ, RELO2 | RELBR);
	emit2((int)e->val);
}

void
mflag(const char* flag)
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

void
branch(int opc, expr_t exp, expr_t cell)
{
	int sm, dist;
	int saving;

	if (opc & 0xff00)
		emit1(opc >> 8);

	DPRINTF(("opcode = 0x%02x\n", opc));
	DPRINTF(("DOTVAL=0x%04x exp=0x%04x, cell=0x%04x\n", DOTVAL, exp.val, cell.val));

	dist = (int)(exp.val - (DOTVAL + 2));
	DPRINTF(("dist = %d\n", dist));
	if ((opc & 0xf0) == 0) { /* bitbranch */
		if (opc & 0xff00)
			dist -= 2;
		else
			dist -= 1;  /* bitbranch */
	}
	if (pass == PASS_2 && dist > 0 && !(exp.typ & S_DOT))
		dist -= sect[DOTSCT].s_gain;
	sm = fitj(dist);
	DPRINTF(("sm = %d\n", sm));
	if ((exp.typ & S_SCTMASK) != DOTSCT)
		sm = 0;
	if (opc == 0x20 || opc == 0xAD)
		saving = 1;
	else
		saving = 3;
	if (small(sm, saving)) {
		emit1(opc);
		if ((opc & 0xF0) == 0) {	/* bit branch */
			if (opc & 0xff00)
				emit1((int)(cell.val >> 8));
			emit1((int)cell.val);
		}
#ifdef RELOCATION
		newrelo(exp.typ, RELPC|RELO1);
#endif
		emit1(dist);
	} else {
		if (opc == 0xAD) {		/* callr */
			emit1(0xCD);		/* call */
		} else {
			if (opc != 0x20) {	/* bra */
				/* reverse condition : */
				emit1(opc ^ 1);
				if ((opc & 0xF0) == 0) { /* bitbranch */
					if (opc & 0xff00)
						emit1((int)(cell.val >> 8));
					emit1((int)cell.val);
				}
				emit1(3);
			}
			emit1(0xCC);		/* jmp */
		}
#ifdef RELOCATION
		newrelo(exp.typ, RELPC|RELO2|RELBR);
#endif
		emit2((int)exp.val);
	}
}

void
emit_mov(const struct operand *dst, const struct operand *src)
{
	check_stm8();

	if (dst->mode == MODE_DIRECT && src->mode == MODE_IMM) {
		/* MOV longmem, #byte -> 0x35 imm8 longmem16 */
		emit1(0x35);
		emit_addr8(&src->exp);
		emit_addr16(&dst->exp);
		return;
	}
	if (dst->mode == MODE_DIRECT && src->mode == MODE_DIRECT) {
		int known = (((dst->exp.typ & S_SCTMASK) == S_ABS || (dst->exp.typ & S_SCTMASK) == DOTSCT) &&
		             ((src->exp.typ & S_SCTMASK) == S_ABS || (src->exp.typ & S_SCTMASK) == DOTSCT));
		if (small(known && fitx(dst->exp.val, 8) && fitx(src->exp.val, 8), 2)) {
			/* MOV shortmem_dst, shortmem_src -> 0x45 src8 dst8 */
			emit1(0x45);
			emit_addr8(&src->exp);
			emit_addr8(&dst->exp);
		} else {
			/* MOV longmem_dst, longmem_src -> 0x55 src16 dst16 */
			emit1(0x55);
			emit_addr16(&src->exp);
			emit_addr16(&dst->exp);
		}
		return;
	}
	serror("invalid addressing mode for mov");
}

void
emit_ldw(int opc, const struct operand *dst, const struct operand *src)
{
	check_stm8();

	/* Register-to-register transfers */
	if (dst->mode == MODE_REG && src->mode == MODE_REG) {
		if (dst->reg == SP && (src->reg == X || src->reg == Y)) {
			if (src->reg == Y)
				emit1(0x90);
			emit1(0x94);
			return;
		}
		if ((dst->reg == X || dst->reg == Y) && src->reg == SP) {
			if (dst->reg == Y)
				emit1(0x90);
			emit1(0x96);
			return;
		}
		if ((dst->reg == X && src->reg == Y) || (dst->reg == Y && src->reg == X)) {
			if (dst->reg == Y)
				emit1(0x90);
			emit1(0x93);
			return;
		}
		serror("invalid register transfer for ldw");
		return;
	}

	/* Loads: LDW X/Y, <src> */
	if (dst->mode == MODE_REG && (dst->reg == X || dst->reg == Y)) {
		int is_y = (dst->reg == Y);
		switch (src->mode) {
		case MODE_IMM:
			if (is_y) emit1(0x90);
			emit1(opc);
			emit_addr16(&src->exp);
			return;
		case MODE_DIRECT:
			if (is_y) emit1(0x90);
			if (is_short_expr(&src->exp, 0, 1)) {
				emit1(opc + 0x10);
				emit_addr8(&src->exp);
			} else {
				emit1(opc + 0x20);
				emit_addr16(&src->exp);
			}
			return;
		case MODE_INDEXED:
			if (src->reg != dst->reg) {
				serror("mismatched index register for ldw");
				return;
			}
			if (is_y) emit1(0x90);
			if (!src->has_offset) {
				emit1(opc + 0x50);
			} else if (is_short_expr(&src->exp, 0, 1)) {
				emit1(opc + 0x40);
				emit_addr8(&src->exp);
			} else {
				emit1(opc + 0x30);
				emit_addr16(&src->exp);
			}
			return;
		case MODE_SP_INDEXED:
			emit1(is_y ? 0x16 : 0x1E);
			emit_addr8(&src->exp);
			return;
		case MODE_INDIRECT:
			if (is_short_expr(&src->exp, src->wide, 1)) {
				emit1(is_y ? 0x91 : 0x92);
				emit1(opc + 0x20);
				emit_addr8(&src->exp);
			} else {
				if (is_y) serror("long indirect addressing not supported with Y");
				emit1(0x72);
				emit1(opc + 0x20);
				emit_addr16(&src->exp);
			}
			return;
		case MODE_INDIRECT_INDEXED:
			if (src->reg != dst->reg) {
				serror("mismatched index register for ldw");
				return;
			}
			if (is_short_expr(&src->exp, src->wide, 1)) {
				emit1(is_y ? 0x91 : 0x92);
				emit1(opc + 0x30);
				emit_addr8(&src->exp);
			} else {
				if (is_y) serror("long indirect indexed addressing not supported with Y");
				emit1(0x72);
				emit1(opc + 0x30);
				emit_addr16(&src->exp);
			}
			return;
		default:
			serror("invalid source operand for ldw");
			return;
		}
	}

	/* Stores: LDW <dst>, X/Y */
	if (src->mode == MODE_REG && (src->reg == X || src->reg == Y)) {
		int is_y = (src->reg == Y);
		switch (dst->mode) {
		case MODE_DIRECT:
			if (is_y) emit1(0x90);
			if (is_short_expr(&dst->exp, 0, 1)) {
				emit1(0xBF);
				emit_addr8(&dst->exp);
			} else {
				emit1(0xCF);
				emit_addr16(&dst->exp);
			}
			return;
		case MODE_INDEXED:
			/* STM8 encodes LDW (X),Y as 0xFF and LDW (Y),X as 0x90 0xFF */
			if (dst->reg == src->reg) {
				serror("index and source registers must differ for ldw store");
				return;
			}
			if (dst->reg == Y) emit1(0x90);
			if (!dst->has_offset) {
				emit1(0xFF);
			} else if (is_short_expr(&dst->exp, 0, 1)) {
				emit1(0xEF);
				emit_addr8(&dst->exp);
			} else {
				emit1(0xDF);
				emit_addr16(&dst->exp);
			}
			return;
		case MODE_SP_INDEXED:
			emit1(is_y ? 0x17 : 0x1F);
			emit_addr8(&dst->exp);
			return;
		case MODE_INDIRECT:
			if (is_short_expr(&dst->exp, dst->wide, 1)) {
				emit1(is_y ? 0x91 : 0x92);
				emit1(0xCF);
				emit_addr8(&dst->exp);
			} else {
				if (is_y) serror("long indirect addressing not supported with Y");
				emit1(0x72);
				emit1(0xCF);
				emit_addr16(&dst->exp);
			}
			return;
		case MODE_INDIRECT_INDEXED:
			if (dst->reg == src->reg) {
				serror("index and source registers must differ for ldw store");
				return;
			}
			if (is_short_expr(&dst->exp, dst->wide, 1)) {
				emit1(dst->reg == Y ? 0x91 : 0x92);
				emit1(0xDF);
				emit_addr8(&dst->exp);
			} else {
				if (dst->reg == Y) serror("long indirect indexed addressing not supported with Y");
				emit1(0x72);
				emit1(0xDF);
				emit_addr16(&dst->exp);
			}
			return;
		default:
			serror("invalid destination operand for ldw");
			return;
		}
	}

	serror("invalid operands for ldw");
}

void
emit_cpw(int opc, const struct operand *dst, const struct operand *src)
{
	int is_y;

	check_stm8();
	if (dst->mode != MODE_REG || (dst->reg != X && dst->reg != Y)) {
		serror("cpw destination must be X or Y");
		return;
	}
	is_y = (dst->reg == Y);

	switch (src->mode) {
	case MODE_IMM:
		if (is_y) emit1(0x90);
		emit1(opc);
		emit_addr16(&src->exp);
		return;
	case MODE_DIRECT:
		if (is_y) emit1(0x90);
		if (is_short_expr(&src->exp, 0, 1)) {
			emit1(opc + 0x10);
			emit_addr8(&src->exp);
		} else {
			emit1(opc + 0x20);
			emit_addr16(&src->exp);
		}
		return;
	case MODE_INDEXED:
		/* CPW X, (Y) has 0x90 prefix; CPW Y, (X) has no prefix */
		if (src->reg == dst->reg) {
			serror("cpw index register must differ from destination");
			return;
		}
		if (src->reg == Y) emit1(0x90);
		if (!src->has_offset) {
			emit1(opc + 0x50);
		} else if (is_short_expr(&src->exp, 0, 1)) {
			emit1(opc + 0x40);
			emit_addr8(&src->exp);
		} else {
			emit1(opc + 0x30);
			emit_addr16(&src->exp);
		}
		return;
	case MODE_SP_INDEXED:
		if (is_y) serror("cpw Y, (off,SP) not supported");
		emit1(0x13);
		emit_addr8(&src->exp);
		return;
	case MODE_INDIRECT:
		if (is_short_expr(&src->exp, src->wide, 1)) {
			emit1(is_y ? 0x91 : 0x92);
			emit1(opc + 0x20);
			emit_addr8(&src->exp);
		} else {
			if (is_y) serror("long indirect addressing not supported with Y");
			emit1(0x72);
			emit1(opc + 0x20);
			emit_addr16(&src->exp);
		}
		return;
	case MODE_INDIRECT_INDEXED:
		if (src->reg == dst->reg) {
			serror("cpw index register must differ from destination");
			return;
		}
		if (is_short_expr(&src->exp, src->wide, 1)) {
			emit1(src->reg == Y ? 0x91 : 0x92);
			emit1(opc + 0x30);
			emit_addr8(&src->exp);
		} else {
			if (src->reg == Y) serror("long indirect indexed addressing not supported with Y");
			emit1(0x72);
			emit1(opc + 0x30);
			emit_addr16(&src->exp);
		}
		return;
	default:
		serror("invalid operand for cpw");
		return;
	}
}

void
emit_rmw(int opc, const struct operand *op)
{
	switch (op->mode) {
	case MODE_REG:
		if (op->reg != A) {
			serror("invalid register for rmw instruction");
			return;
		}
		emit1(opc + 0x10);
		return;
	case MODE_DIRECT:
		if (is_short_expr(&op->exp, 0, 2)) {
			emit1(opc);
			emit_addr8(&op->exp);
		} else {
			if (opc != 0xAD)
				emit1(0x72);
			emit1(opc + 0x20);
			emit_addr16(&op->exp);
		}
		return;
	case MODE_INDEXED:
		if (op->reg == Y) emit1(0x90);
		if (!op->has_offset) {
			emit1(opc + 0x40);
		} else if (is_short_expr(&op->exp, 0, (op->reg == Y) ? 1 : 2)) {
			emit1(opc + 0x30);
			emit_addr8(&op->exp);
		} else {
			if (op->reg != Y) emit1(0x72);
			emit1(opc + 0x10);
			emit_addr16(&op->exp);
		}
		return;
	case MODE_SP_INDEXED:
		check_stm8();
		emit1(opc - 0x30);
		emit_addr8(&op->exp);
		return;
	case MODE_INDIRECT:
		check_stm8();
		if (is_short_expr(&op->exp, op->wide, 1)) {
			emit1(0x92);
			emit1(opc);
			emit_addr8(&op->exp);
		} else {
			emit1(0x72);
			emit1(opc);
			emit_addr16(&op->exp);
		}
		return;
	case MODE_INDIRECT_INDEXED:
		check_stm8();
		if (is_short_expr(&op->exp, op->wide, 1)) {
			emit1(op->reg == Y ? 0x91 : 0x92);
			emit1(opc + 0x30);
			emit_addr8(&op->exp);
		} else {
			if (op->reg == Y) serror("long indirect indexed addressing not supported with Y");
			emit1(0x72);
			emit1(opc + 0x30);
			emit_addr16(&op->exp);
		}
		return;
	default:
		serror("invalid addressing mode for rmw instruction");
		return;
	}
}

void
emit_rm(int opc, const struct operand *dst, const struct operand *src)
{
	const struct operand *mem;

	/* ADDW (0x80) / SUBW (0x89) */
	if (opc == 0x80 || opc == 0x89) {
		int is_sub = (opc == 0x89);
		check_stm8();
		if (dst->mode == MODE_REG && dst->reg == SP && src->mode == MODE_IMM) {
			emit1(is_sub ? 0x52 : 0x5B);
			emit_addr8(&src->exp);
			return;
		}
		if (dst->mode == MODE_REG && (dst->reg == X || dst->reg == Y)) {
			int is_y = (dst->reg == Y);
			if (src->mode == MODE_IMM) {
				if (!is_y) emit1(is_sub ? 0x1D : 0x1C);
				else emit2(is_sub ? 0x72A2 : 0x72A9);
				emit_addr16(&src->exp);
				return;
			}
			if (src->mode == MODE_DIRECT) {
				emit2(is_y ? (is_sub ? 0x72B2 : 0x72B9) : (is_sub ? 0x72B0 : 0x72BB));
				emit_addr16(&src->exp);
				return;
			}
			if (src->mode == MODE_SP_INDEXED) {
				emit2(is_y ? (is_sub ? 0x72F2 : 0x72F9) : (is_sub ? 0x72F0 : 0x72FB));
				emit_addr8(&src->exp);
				return;
			}
		}
		serror("invalid operands for addw/subw");
		return;
	}

	/* ADD SP, #imm8 (0x5B) / SUB SP, #imm8 (0x52) */
	if ((opc == 0xAB || opc == 0xA0) && dst->mode == MODE_REG && dst->reg == SP && src->mode == MODE_IMM) {
		check_stm8();
		emit1(opc == 0xA0 ? 0x52 : 0x5B);
		emit_addr8(&src->exp);
		return;
	}

	/* Special LD register-half transfers */
	if (opc == 0xA6 && dst->mode == MODE_REG && src->mode == MODE_REG) {
		if (src->reg == A) {
			switch (dst->reg) {
			case XH: emit1(0x95); return;
			case YH: emit2(0x9095); return;
			case XL: emit1(0x97); return;
			case YL: emit2(0x9097); return;
			default: break;
			}
		} else if (dst->reg == A) {
			switch (src->reg) {
			case XH: emit1(0x9E); return;
			case YH: emit2(0x909E); return;
			case XL: emit1(0x9F); return;
			case YL: emit2(0x909F); return;
			default: break;
			}
		}
		serror("invalid register transfer for ld");
		return;
	}

	/* LD <mem>, A uses store opcode 0xA7 */
	if (opc == 0xA6 && src->mode == MODE_REG && src->reg == A) {
		opc = 0xA7;
		mem = dst;
	} else if (dst->mode == MODE_REG && dst->reg == A) {
		mem = src;
	} else {
		serror("invalid operands");
		return;
	}

	switch (mem->mode) {
	case MODE_IMM:
		switch (opc) {
		case 0xA7:
		case 0xAC:
		case 0xAD:
		case 0xAF:
			serror("immediate mode not allowed");
			return;
		default:
			emit1(opc);
			emit_addr8(&mem->exp);
			return;
		}
	case MODE_DIRECT:
		if (is_short_expr(&mem->exp, 0, 1)) {
			emit1(opc + 0x10);
			emit_addr8(&mem->exp);
		} else {
			emit1(opc + 0x20);
			emit_addr16(&mem->exp);
		}
		return;
	case MODE_INDEXED:
		if (mem->reg == Y) emit1(0x90);
		if (!mem->has_offset) {
			emit1(opc + 0x50);
		} else if (is_short_expr(&mem->exp, 0, 1)) {
			emit1(opc + 0x40);
			emit_addr8(&mem->exp);
		} else {
			emit1(opc + 0x30);
			emit_addr16(&mem->exp);
		}
		return;
	case MODE_SP_INDEXED:
		check_stm8();
		if (opc == 0xA6)
			emit1(0x7B);
		else if (opc == 0xA7)
			emit1(0x6B);
		else
			emit1(opc - 0x90);
		emit_addr8(&mem->exp);
		return;
	case MODE_INDIRECT:
		check_stm8();
		if (is_short_expr(&mem->exp, mem->wide, 1)) {
			emit1(0x92);
			emit1(opc + 0x20);
			emit_addr8(&mem->exp);
		} else {
			emit1(0x72);
			emit1(opc + 0x20);
			emit_addr16(&mem->exp);
		}
		return;
	case MODE_INDIRECT_INDEXED:
		check_stm8();
		if (is_short_expr(&mem->exp, mem->wide, 1)) {
			emit1(mem->reg == Y ? 0x91 : 0x92);
			emit1(opc + 0x30);
			emit_addr8(&mem->exp);
		} else {
			if (mem->reg == Y) serror("long indirect indexed addressing not supported with Y");
			emit1(0x72);
			emit1(opc + 0x30);
			emit_addr16(&mem->exp);
		}
		return;
	default:
		serror("invalid addressing mode");
		return;
	}
}

void
emit_push(const struct operand *op)
{
	switch (op->mode) {
	case MODE_REG:
		check_stm8();
		if (op->reg == A) emit1(0x88);
		else if (op->reg == CC) emit1(0x8A);
		else serror("invalid register for push");
		return;
	case MODE_IMM:
		emit1(0x4B);
		emit_addr8(&op->exp);
		return;
	case MODE_DIRECT:
		emit1(0x3B);
		emit_addr16(&op->exp);
		return;
	default:
		serror("invalid operand for push");
		return;
	}
}

void
emit_pop(const struct operand *op)
{
	switch (op->mode) {
	case MODE_REG:
		check_stm8();
		if (op->reg == A) emit1(0x84);
		else if (op->reg == CC) emit1(0x86);
		else serror("invalid register for pop");
		return;
	case MODE_DIRECT:
		emit1(0x32);
		emit_addr16(&op->exp);
		return;
	default:
		serror("invalid operand for pop");
		return;
	}
}

void
emit_jump(int opc, const struct operand *op)
{
	/* opc: 0xCC (JP) or 0xCD (CALL) */
	switch (op->mode) {
	case MODE_DIRECT:
		if (pass == PASS_3 && (op->exp.val < 0 || op->exp.val > 0xFFFF))
			serror("16-bit jump target out of range");
		emit1(opc);
		emit_addr16(&op->exp);
		return;
	case MODE_INDEXED:
		if (op->reg == Y) emit1(0x90);
		if (!op->has_offset) {
			emit1(opc + 0x30);
		} else if (is_short_expr(&op->exp, 0, 1)) {
			emit1(opc + 0x20);
			emit_addr8(&op->exp);
		} else {
			emit1(opc + 0x10);
			emit_addr16(&op->exp);
		}
		return;
	case MODE_INDIRECT:
		check_stm8();
		if (is_short_expr(&op->exp, op->wide, 1)) {
			emit1(0x92);
			emit1(opc);
			emit_addr8(&op->exp);
		} else {
			emit1(0x72);
			emit1(opc);
			emit_addr16(&op->exp);
		}
		return;
	case MODE_INDIRECT_INDEXED:
		check_stm8();
		if (is_short_expr(&op->exp, op->wide, 1)) {
			emit1(op->reg == Y ? 0x91 : 0x92);
			emit1(opc + 0x10);
			emit_addr8(&op->exp);
		} else {
			if (op->reg == Y) serror("long indirect indexed addressing not supported with Y");
			emit1(0x72);
			emit1(opc + 0x10);
			emit_addr16(&op->exp);
		}
		return;
	default:
		serror("invalid addressing mode for jp/call");
		return;
	}
}

void
emit_farjump(int opc, const struct operand *op)
{
	/* opc: 0x82 (INT), 0x8D (CALLF), 0xAC (JPF) */
	check_stm8();
	if (op->mode == MODE_DIRECT) {
		emit1(opc);
		emit1((op->exp.val >> 16) & 0xFF);
		emit_addr16(&op->exp);
		return;
	}
	if (op->mode == MODE_INDIRECT && opc != 0x82) {
		emit1(0x92);
		emit1(opc);
		emit_addr16(&op->exp);
		return;
	}
	serror("invalid operand for far jump/call/int");
}

void
emit_tworeg(int opc, const struct operand *dst, const struct operand *src)
{
	/* opc: 0x41 (EXG), 0x51 (EXGW), 0x62 (DIV), 0x65 (DIVW), 0x42 (MUL) */
	check_stm8();
	if (opc == 0x41) { /* EXG */
		if (dst->mode == MODE_REG && dst->reg == A) {
			if (src->mode == MODE_REG && src->reg == XL) { emit1(0x41); return; }
			if (src->mode == MODE_REG && src->reg == YL) { emit1(0x61); return; }
			if (src->mode == MODE_DIRECT) { emit1(0x31); emit_addr16(&src->exp); return; }
		}
		serror("invalid operands for exg");
		return;
	}
	if (opc == 0x51 || opc == 0x65) { /* EXGW X,Y / DIVW X,Y */
		if (dst->mode == MODE_REG && dst->reg == X && src->mode == MODE_REG && src->reg == Y) {
			emit1(opc);
			return;
		}
		serror("invalid operands for exgw/divw");
		return;
	}
	if (opc == 0x62 || opc == 0x42) { /* DIV / MUL X|Y, A */
		if (dst->mode == MODE_REG && (dst->reg == X || dst->reg == Y) &&
		    src->mode == MODE_REG && src->reg == A) {
			if (dst->reg == Y) emit1(0x90);
			emit1(opc);
			return;
		}
		serror("invalid operands for div/mul");
		return;
	}
	serror("unknown two-register instruction");
}

void
emit_ldf(const struct operand *dst, const struct operand *src)
{
	int is_store = 0;
	const struct operand *mem;

	check_stm8();
	if (dst->mode == MODE_REG && dst->reg == A) {
		mem = src;
	} else if (src->mode == MODE_REG && src->reg == A) {
		is_store = 1;
		mem = dst;
	} else {
		serror("invalid operands for ldf");
		return;
	}

	if (mem->mode == MODE_DIRECT) {
		emit1(is_store ? 0xBD : 0xBC);
		emit1((mem->exp.val >> 16) & 0xFF);
		emit_addr16(&mem->exp);
	} else if (mem->mode == MODE_INDEXED && mem->has_offset) {
		if (mem->reg == Y) emit1(0x90);
		emit1(is_store ? 0xA7 : 0xAF);
		emit1((mem->exp.val >> 16) & 0xFF);
		emit_addr16(&mem->exp);
	} else if (mem->mode == MODE_INDIRECT) {
		emit1(0x92);
		emit1(is_store ? 0xBD : 0xBC);
		emit_addr16(&mem->exp);
	} else if (mem->mode == MODE_INDIRECT_INDEXED) {
		emit1(mem->reg == Y ? 0x91 : 0x92);
		emit1(is_store ? 0xA7 : 0xAF);
		emit_addr16(&mem->exp);
	} else {
		serror("invalid addressing mode for ldf");
	}
}
