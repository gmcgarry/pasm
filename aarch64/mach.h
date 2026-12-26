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

/* Register encoding flags packed into y_word register values */
#define REG_NUM(r)	((r) & 0x1F)
#define REG_64		0x100		/* X0..X30, XZR, SP, D0..D31 */
#define REG_SP		0x200		/* SP / WSP (distinct from XZR / WZR) */
#define REG_ZR		0x400		/* XZR / WZR */
#define REG_128		0x800		/* Q0..Q31 */

#define IS_64(r)	(((r) & REG_64) != 0)
#define IS_SP(r)	(((r) & REG_SP) != 0)
#define IS_ZR(r)	(((r) & REG_ZR) != 0)
#define IS_128(r)	(((r) & REG_128) != 0)

/* NEON vector register arrangement flags packed into VREG y_word */
#define VEC_Q		0x100		/* 1 = 128-bit, 0 = 64-bit */
#define VEC_8B		(0 << 9)
#define VEC_16B		(VEC_Q | (0 << 9))
#define VEC_4H		(1 << 9)
#define VEC_8H		(VEC_Q | (1 << 9))
#define VEC_2S		(2 << 9)
#define VEC_4S		(VEC_Q | (2 << 9))
#define VEC_2D		(VEC_Q | (3 << 9))
#define VEC_IS_Q(r)	(((r) & VEC_Q) != 0)
#define VEC_SZ(r)	(((r) >> 9) & 3)
#define VEC_ARR(r)	((r) & ~0x1F)
#define VLANE_IDX(r)	(((r) >> 12) & 0xF)
#define MAKE_VLANE(v,i)	((v) | (((i) & 0xF) << 12))

/* Shift types (bits 23:22 in shifted register instructions) */
#define SH_LSL		0
#define SH_LSR		1
#define SH_ASR		2
#define SH_ROR		3

/* AArch64 target-specific relocation tags (packed into bits 4..11 of reltype) */
#define A64_RELO_MASK		0x0FF0
#define A64_RELO_CALL26		(1 << 4)
#define A64_RELO_JUMP26		(2 << 4)
#define A64_RELO_CONDBR19	(3 << 4)
#define A64_RELO_TSTBR14	(4 << 4)
#define A64_RELO_ADR21		(5 << 4)
#define A64_RELO_ADRP21		(6 << 4)
#define A64_RELO_ADD_LO12	(7 << 4)
#define A64_RELO_LDST_LO12	(8 << 4)
#define A64_RELO_LD_LIT19	(9 << 4)
#define A64_RELO_LDST128	(10 << 4)
#define A64_RELO_GOT_PAGE	(11 << 4)
#define A64_RELO_GOT_LO12	(12 << 4)

/* Apple Mach-O / ELF relocation modifier tags */
#define MOD_NONE	0
#define MOD_PAGE	1
#define MOD_PAGEOFF	2
#define MOD_GOTPAGE	3
#define MOD_GOTPAGEOFF	4

/* Load/store size & sign flags */
#define LDST_STORE	0x000
#define LDST_LOAD	0x100
#define LDST_SIGNED	0x200
#define LDST_SW		0x400		/* ldrsw */

/* Addressing modes for load/store */
#define AM_UOFF		0		/* [base] or [base, #uimm] */
#define AM_PRE		1		/* [base, #simm9]! */
#define AM_POST		2		/* [base], #simm9 */
#define AM_REG		3		/* [base, Xm [, lsl #shift]] */

#define SYSREG(op0,op1,crn,crm,op2) \
	((((op0) & 1) << 14) | (((op1) & 7) << 11) | (((crn) & 15) << 7) | (((crm) & 15) << 3) | ((op2) & 7))

struct a64_mem {
	int	mode;
	int	base;
	int	index;
	int	ext_opt;	/* 2=uxtw, 3=lsl, 6=sxtw, 7=sxtx */
	int	shift;
	int	mod;
	expr_t	exp;
};

extern struct a64_mem cur_mem;

/* Instruction emitters */
void emit_addsub_imm(int opc, int rd, int rn, expr_t imm, int shift, int mod);
void emit_addsub_reg(int opc, int rd, int rn, int rm, int sh_type, int sh_amt);
void emit_cmp_imm(int is_cmn, int rn, expr_t imm, int shift);
void emit_cmp_reg(int is_cmn, int rn, int rm, int sh_type, int sh_amt);
void emit_logic_imm(int opc, int rd, int rn, uint64_t imm);
void emit_logic_reg(int opc, int rd, int rn, int rm, int sh_type, int sh_amt);
void emit_mov_reg(int rd, int rm);
void emit_mov_imm(int rd, int64_t val);
void emit_movwide(int opc, int rd, int64_t imm16, int shift);
void emit_shift_imm(int kind, int rd, int rn, int64_t amt);
void emit_shift_reg(int kind, int rd, int rn, int rm);
void emit_extend(int kind, int rd, int rn);
void emit_madd(int opc, int rd, int rn, int rm, int ra);
void emit_div(int is_signed, int rd, int rn, int rm);
void emit_csel(int opc, int rd, int rn, int rm, int cond);
void emit_cset(int is_mask, int rd, int cond);
void emit_unary(int opc, int rd, int rn);
void emit_branch26(int is_link, expr_t target);
void emit_bcond(int cond, expr_t target);
void emit_cbz(int is_nz, int rt, expr_t target);
void emit_tbz(int is_nz, int rt, int bit, expr_t target);
void emit_br(int opc, int rn);
void emit_adr(int is_page, int rd, expr_t target, int mod);
void emit_ldst(int flags, int rt, const struct a64_mem *m);
void emit_ldst_fp(int flags, int ft, const struct a64_mem *m);
void emit_ldpstp_fp(int is_load, int ft1, int ft2, const struct a64_mem *m);
void emit_ldur(int flags, int rt, const struct a64_mem *m);
void emit_ldr_lit(int rt, expr_t target);
void emit_ldpstp(int is_load, int rt1, int rt2, const struct a64_mem *m);
void emit_mull(int is_unsigned, int rd, int rn, int rm);
void emit_mrs_msr(int is_mrs, int rt, int sysreg);
void emit_fp_bin(int opc, int fd, int fn, int fm);
void emit_fp_un(int opc, int fd, int fn);
void emit_fmov_fp(int fd, int fn);
void emit_fmov_gpr_to_fp(int fd, int rn);
void emit_fmov_fp_to_gpr(int rd, int fn);
void emit_fcmp(int fn, int fm);
void emit_fcvt(int fd, int fn);
void emit_fp_int_cvt(int opc, int dst, int src);
void emit_fp_madd(int opc, int fd, int fn, int fm, int fa);
void emit_bitfield(int opc, int rd, int rn, int lsb, int width);
void emit_ldxr_ar(int opc, int rt, int rn);
void emit_stxr(int is_rel, int rs, int rt, int rn);
void emit_ldpsw(int rt1, int rt2, const struct a64_mem *m);
void emit_vec_addsub(int opc, int vd, int vn, int vm);
void emit_vec_mul(int opc, int vd, int vn, int vm);
void emit_vec_logic(int opc, int vd, int vn, int vm);
void emit_vec_fp_bin(int opc, int vd, int vn, int vm);
void emit_vec_fp_un(int opc, int vd, int vn);
void emit_vec_dup(int vd, int rn);
void emit_vec_ins_gpr(int vlane, int rn);
void emit_vec_ins_elem(int dst_lane, int src_lane);
void emit_vec_mov_to_gpr(int is_signed, int rd, int vlane);
void emit_vec_movi(int vd, int64_t imm);
void emit_vec_addv(int sd, int vn);
void emit_vec_fmla(int is_sub, int vd, int vn, int vm);
void emit_vec_ldst1(int is_load, int vt, int rn);
void emit_vec_widen(int opc, int vd, int vn, int vm);
void emit_vec_xtn(int vd, int vn);
void emit_cas(int opc, int rs, int rt, int rn);
void emit_sys_imm(int opc, int64_t imm16);
