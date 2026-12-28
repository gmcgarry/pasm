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

/*
 * INTEL 80386 / x86-64 C declarations
 */

#define fitb(x)		fitx((x)+0x80, 8)
#define fitw(x)		fitx((x)+0x8000L, 16)
#define fit32(x)	((int64_t)(x) >= -2147483648LL && (int64_t)(x) <= 2147483647LL)
#define ufitb(z)	((unsigned)(z) <= 255)

#define low6(z)		((z) & 0x3f)
#define fit6(z)		(low6(z) == (z))
#define low3(z)		((z) & 07)
#define fit3(z)		(low3(z) == (z))

#define RELOMOVE(a,b)   {a = b; b = 0;}

#define FESC		0xD8		/* escape for 80[23]87 processor */

#define IS_R8		0x0100
#define IS_R16		0x0200
#define IS_R32		0x0400
#define IS_EXPR		0x0800
#define IS_RSEG		0x1000
#define IS_R64		0x2000
#define IS_REX8		0x4000		/* %spl, %bpl, %sil, %dil require REX */

/* Explicit mnemonic operand-size suffix flags (packed in high bits of keyword i_valu) */
#define OP_W		0x1000		/* 16-bit suffix (e.g. movw, addw) */
#define OP_Q		0x2000		/* 64-bit suffix (e.g. movq, addq) */
#define OP_AUTO		0x4000		/* unsuffixed: infer 8-bit if operand is R8 */
#define OP_MASK		0x0FFF

#define REXW		0x8
#define REXR		0x4
#define REXX		0x2
#define REXB		0x1

/* SSE/SSE2 prefix & REX.W flags packed into keyword i_valu */
#define SSE_NP		0x0000		/* no mandatory prefix */
#define SSE_66		0x0100		/* 0x66 prefix */
#define SSE_F3		0x0200		/* 0xF3 prefix */
#define SSE_F2		0x0300		/* 0xF2 prefix */
#define SSE_W		0x0400		/* REX.W (64-bit integer operand) */

#define is_expr(reg)	(((reg)&IS_EXPR) != 0)
#define is_segreg(reg)	(((reg)&IS_RSEG) != 0)
#define is_reg(reg)	(((reg)&(IS_R8|IS_R16|IS_R32|IS_R64)) != 0)
#define is_acc(reg)	(is_reg(reg) && (((reg) & 017) == 0))
#define is_reg16(reg)	(((reg)&IS_R16) != 0)
#define is_reg64(reg)	(((reg)&IS_R64) != 0)

struct operand {
	int	mod;
	int	rm;
	int	reg;
	int	sib;		/* scale-index-base */
	int	base_hi;	/* REX.B for memory base register (r8..r15) */
	int	index_hi;	/* REX.X for memory index register (r8..r15) */
	int	rip_rel;	/* 1 if expr(%rip) */
	int	got_rel;	/* 1 if expr@GOTPCREL(%rip) */
	expr_t	exp;
};

extern struct operand	op_1, op_2;

#define mod_1		op_1.mod
#define mod_2		op_2.mod
#define rm_1		op_1.rm
#define rm_2		op_2.rm
#define reg_1		op_1.reg
#define reg_2		op_2.reg
#define sib_1		op_1.sib
#define sib_2		op_2.sib
#define base_hi_1	op_1.base_hi
#define base_hi_2	op_2.base_hi
#define index_hi_1	op_1.index_hi
#define index_hi_2	op_2.index_hi
#define rip_rel_1	op_1.rip_rel
#define rip_rel_2	op_2.rip_rel
#define exp_1		op_1.exp
#define exp_2		op_2.exp

extern int	rel_1, rel_2;

extern int	use32;
extern int	address_long;
extern int	operand_long;

extern char	regindex_ind[8][8];
extern char	sr_m[8];
extern char	dr_m[8][8];

/* i386 / x86-64 routines */
void ea_1_16(int param);
void ea_1_imm(int param, int imm_bytes);
void ea_1(int param);
void ea_2(int param);
int checkscale(ADDR_T val);
void reverse(void);
void badsyntax(void);
void regsize(int sz);
void indexed(void);
void ebranch(int opc, expr_t exp);
void branch(int opc, expr_t exp);
void pushop(int opc);
void opsize_exp(expr_t exp, int nobyte);
void adsize_exp(expr_t exp, int relpc);
void addop(int opc);
void rolop(int opc);
void rolop1(int opc);
void incop(int opc);
void notop(int opc);
void callop(int opc);
void call_ind(int opc);
void xchg(int opc);
void test(int opc);
void mov(int opc);
void movsxd(int reg);
void leaop(int opc, int reg, int is_two_byte);
int mach_skip_keyword(const item_t *ip);
void extendop(int opc, int reg);
void extshft(int opc, int reg);
void bittestop(int opc);
void imul(int opc, int reg);
void sse_rm_xmm(int flags, int dst_xmm, int src_is_xmm, int src_xmm);
void sse_xmm_rm(int flags, int src_xmm);
void sse_cvt_i2f(int flags, int dst_xmm);
void sse_cvt_f2i(int flags, int dst_reg, int src_is_xmm, int src_xmm);
void sse_movq_to_xmm(int opc, int dst_xmm);
void sse_movq_from_xmm(int opc, int src_xmm);
void emit_prefixes(int op_flags, int reg_field, const struct operand *rm_op, int default_64);
