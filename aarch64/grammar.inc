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

operation
	/* Apple Mach-O / GAS directives */
	: PSEUDOOP_CONST
		{
			switch_named_sect(".const", 0, NULL);
		}
	| PSEUDOOP_SECTION sectident ',' IDENT
		{ ignore_ident($2); newsect($4, 0, NULL); }
	| PSEUDOOP_SECTION sectident ',' IDENT ',' IDENT
		{ ignore_ident($2); ignore_ident($6); newsect($4, 0, NULL); }
	| PSEUDOOP_SECTION sectident ',' IDENT ',' IDENT ',' IDENT
		{ ignore_ident($2); ignore_ident($6); ignore_ident($8); newsect($4, 0, NULL); }
	| PSEUDOOP_SUBSECTIONS
		{ }
	| PSEUDOOP_BUILDVER IDENT ',' absexp ',' absexp
		{ ignore_ident($2); }
	| PSEUDOOP_PRIVATE_EXTERN IDENT
		{ $2->i_type |= S_EXTERN; }
	| PSEUDOOP_TYPE IDENT ',' '@' IDENT
		{
			if (PASS_SYMB) {
				if (strcmp($5->i_name, "function") == 0)
					$2->i_type |= S_FUNC;
				else if (strcmp($5->i_name, "object") == 0)
					$2->i_type |= S_OBJECT;
			}
			ignore_ident($5);
		}

	/* Add / Subtract */
	| ADDSUB gpr_sp ',' gpr_sp ',' imm_expr opt_lsl12
		{ emit_addsub_imm($1, $2, $4, $6, $7, MOD_NONE); }
	| ADDSUB gpr_sp ',' gpr_sp ',' expr '@' RELOC_MOD
		{ emit_addsub_imm($1, $2, $4, $6, 0, $8); }
	| ADDSUB gpr_sp ',' gpr_sp ',' ':' RELOC_MOD ':' expr
		{ emit_addsub_imm($1, $2, $4, $9, 0, $7); }
	| ADDSUB gpr_sp ',' gpr_sp ',' '#' ':' RELOC_MOD ':' expr
		{ emit_addsub_imm($1, $2, $4, $10, 0, $8); }
	| ADDSUB gpr_sp ',' gpr_sp ',' gpr
		{ emit_addsub_reg($1, $2, $4, $6, SH_LSL, 0); }
	| ADDSUB gpr_sp ',' gpr_sp ',' gpr ',' SHIFT imm_expr
		{ emit_addsub_reg($1, $2, $4, $6, $8, (int)$9.val); }

	| CMPOP gpr_sp ',' imm_expr opt_lsl12
		{ emit_cmp_imm($1, $2, $4, $5); }
	| CMPOP gpr_sp ',' gpr
		{ emit_cmp_reg($1, $2, $4, SH_LSL, 0); }
	| CMPOP gpr_sp ',' gpr ',' SHIFT imm_expr
		{ emit_cmp_reg($1, $2, $4, $6, (int)$7.val); }

	| NEGOP gpr ',' gpr
		{ emit_addsub_reg($1, $2, IS_64($2) ? (31|REG_64|REG_ZR) : (31|REG_ZR), $4, SH_LSL, 0); }
	| NEGOP gpr ',' gpr ',' SHIFT imm_expr
		{ emit_addsub_reg($1, $2, IS_64($2) ? (31|REG_64|REG_ZR) : (31|REG_ZR), $4, $6, (int)$7.val); }

	/* Logical */
	| LOGICOP gpr_sp ',' gpr ',' imm_expr
		{ emit_logic_imm($1, $2, $4, (uint64_t)$6.val); }
	| LOGICOP gpr_sp ',' gpr ',' gpr
		{ emit_logic_reg($1, $2, $4, $6, SH_LSL, 0); }
	| LOGICOP gpr_sp ',' gpr ',' gpr ',' SHIFT imm_expr
		{ emit_logic_reg($1, $2, $4, $6, $8, (int)$9.val); }

	| TSTOP gpr ',' imm_expr
		{ emit_logic_imm(6, IS_64($2) ? (31|REG_64|REG_ZR) : (31|REG_ZR), $2, (uint64_t)$4.val); }
	| TSTOP gpr ',' gpr
		{ emit_logic_reg(6, IS_64($2) ? (31|REG_64|REG_ZR) : (31|REG_ZR), $2, $4, SH_LSL, 0); }
	| TSTOP gpr ',' gpr ',' SHIFT imm_expr
		{ emit_logic_reg(6, IS_64($2) ? (31|REG_64|REG_ZR) : (31|REG_ZR), $2, $4, $6, (int)$7.val); }

	| MVNOP gpr ',' gpr
		{ emit_logic_reg(3, $2, IS_64($2) ? (31|REG_64|REG_ZR) : (31|REG_ZR), $4, SH_LSL, 0); }
	| MVNOP gpr ',' gpr ',' SHIFT imm_expr
		{ emit_logic_reg(3, $2, IS_64($2) ? (31|REG_64|REG_ZR) : (31|REG_ZR), $4, $6, (int)$7.val); }

	/* Moves */
	| MOVOP gpr_sp ',' gpr_sp
		{ emit_mov_reg($2, $4); }
	| MOVOP gpr_sp ',' imm_expr
		{ emit_mov_imm($2, $4.val); }
	| MOVWIDE gpr ',' imm_expr opt_lsl_wide
		{ emit_movwide($1, $2, $4.val, $5); }

	/* Shifts & Sign/Zero Extend */
	| SHIFT gpr ',' gpr ',' imm_expr
		{ emit_shift_imm($1, $2, $4, $6.val); }
	| SHIFT gpr ',' gpr ',' gpr
		{ emit_shift_reg($1, $2, $4, $6); }
	| SHIFTVOP gpr ',' gpr ',' gpr
		{ emit_shift_reg($1, $2, $4, $6); }
	| EXTENDOP gpr ',' gpr
		{ emit_extend($1, $2, $4); }
	| BFOP gpr ',' gpr ',' imm_expr ',' imm_expr
		{ emit_bitfield($1, $2, $4, (int)$6.val, (int)$8.val); }

	/* Multiply & Divide */
	| MULOP gpr ',' gpr ',' gpr
		{ emit_madd($1, $2, $4, $6, IS_64($2) ? (31|REG_64|REG_ZR) : (31|REG_ZR)); }
	| MADDOP gpr ',' gpr ',' gpr ',' gpr
		{ emit_madd($1, $2, $4, $6, $8); }
	| MULLOP XREG ',' WREG ',' WREG
		{ emit_mull($1, $2, $4, $6); }
	| DIVOP gpr ',' gpr ',' gpr
		{ emit_div($1, $2, $4, $6); }

	/* System register access & Scalar FP */
	| MRSOP XREG ',' SYSREG_TOK
		{ emit_mrs_msr(1, $2, $4); }
	| MSROP SYSREG_TOK ',' XREG
		{ emit_mrs_msr(0, $4, $2); }
	| FPBINOP fpreg ',' fpreg ',' fpreg
		{ emit_fp_bin($1, $2, $4, $6); }
	| FPUNOP fpreg ',' fpreg
		{ emit_fp_un($1, $2, $4); }
	| FMOVOP fpreg ',' fpreg
		{ emit_fmov_fp($2, $4); }
	| FMOVOP fpreg ',' gpr
		{ emit_fmov_gpr_to_fp($2, $4); }
	| FMOVOP gpr ',' fpreg
		{ emit_fmov_fp_to_gpr($2, $4); }
	| FCMPOP fpreg ',' fpreg
		{ emit_fcmp($2, $4); }
	| FCVTOP fpreg ',' fpreg
		{ emit_fcvt($2, $4); }
	| FCVTINT gpr ',' fpreg
		{ emit_fp_int_cvt($1, $2, $4); }
	| FCVTINT fpreg ',' gpr
		{ emit_fp_int_cvt($1, $2, $4); }
	| FPMADDOP fpreg ',' fpreg ',' fpreg ',' fpreg
		{ emit_fp_madd($1, $2, $4, $6, $8); }

	/* NEON / Advanced SIMD vector instructions */
	| ADDSUB VREG ',' VREG ',' VREG
		{ emit_vec_addsub($1, $2, $4, $6); }
	| MULOP VREG ',' VREG ',' VREG
		{ emit_vec_mul($1, $2, $4, $6); }
	| LOGICOP VREG ',' VREG ',' VREG
		{ emit_vec_logic($1, $2, $4, $6); }
	| MOVOP VREG ',' VREG
		{ emit_vec_logic(2, $2, $4, $4); }
	| FPBINOP VREG ',' VREG ',' VREG
		{ emit_vec_fp_bin($1, $2, $4, $6); }
	| FPUNOP VREG ',' VREG
		{ emit_vec_fp_un($1, $2, $4); }
	| DUPOP VREG ',' gpr
		{ emit_vec_dup($2, $4); }
	| INSOP vlane ',' gpr
		{ emit_vec_ins_gpr($2, $4); }
	| INSOP vlane ',' vlane
		{ emit_vec_ins_elem($2, $4); }
	| UMOVOP gpr ',' vlane
		{ emit_vec_mov_to_gpr($1, $2, $4); }
	| MOVIOP VREG ',' imm_expr
		{ emit_vec_movi($2, $4.val); }
	| ADDVOP SREG ',' VREG
		{ emit_vec_addv($2, $4); }
	| FMLAOP VREG ',' VREG ',' VREG
		{ emit_vec_fmla($1, $2, $4, $6); }
	| LDST1OP '{' VREG '}' ',' '[' reg64_sp ']'
		{ emit_vec_ldst1($1, $3, $7); }
	| WIDENOP VREG ',' VREG ',' VREG
		{ emit_vec_widen($1, $2, $4, $6); }
	| XTNOP VREG ',' VREG
		{ emit_vec_xtn($2, $4); }
	| CASOP gpr ',' gpr ',' '[' reg64_sp ']'
		{ emit_cas($1, $2, $4, $7); }

	/* Conditional Select & Set */
	| CSELOP gpr ',' gpr ',' gpr ',' cond
		{ emit_csel($1, $2, $4, $6, $8); }
	| CSETOP gpr ',' cond
		{ emit_cset($1, $2, $4); }

	/* Unary bit manipulation */
	| UNARYOP gpr ',' gpr
		{ emit_unary($1, $2, $4); }

	/* Branches & Calls */
	| BRANCH expr
		{ emit_branch26($1, $2); }
	| BCOND expr
		{ emit_bcond($1, $2); }
	| CBZOP gpr ',' expr
		{ emit_cbz($1, $2, $4); }
	| TBZOP gpr ',' imm_expr ',' expr
		{ emit_tbz($1, $2, (int)$4.val, $6); }
	| BROP XREG
		{ emit_br($1, $2); }
	| RET
		{ emit_br(2, 30 | REG_64); }
	| RET XREG
		{ emit_br(2, $2); }

	/* PC-relative address */
	| ADROP XREG ',' expr
		{ emit_adr($1, $2, $4, MOD_NONE); }
	| ADROP XREG ',' expr '@' RELOC_MOD
		{ emit_adr($1, $2, $4, $6); }
	| ADROP XREG ',' ':' RELOC_MOD ':' expr
		{ emit_adr($1, $2, $7, $5); }

	/* Loads & Stores */
	| LDSTOP gpr ',' mem
		{ emit_ldst($1, $2, &cur_mem); }
	| LDSTOP fpreg_q ',' mem
		{ emit_ldst_fp($1, $2, &cur_mem); }
	| LDSTOP gpr ',' expr
		{ if ($1 != LDST_LOAD) serror("PC-relative literal only valid for ldr"); emit_ldr_lit($2, $4); }
	| LDUROP gpr ',' mem
		{ emit_ldur($1, $2, &cur_mem); }
	| LDPSTP gpr ',' gpr ',' mem
		{ emit_ldpstp($1, $2, $4, &cur_mem); }
	| LDPSTP fpreg_q ',' fpreg_q ',' mem
		{ emit_ldpstp_fp($1, $2, $4, &cur_mem); }
	| LDPSWOP XREG ',' XREG ',' mem
		{ emit_ldpsw($2, $4, &cur_mem); }
	| LDXROP gpr ',' '[' reg64_sp ']'
		{ emit_ldxr_ar($1, $2, $5); }
	| STXROP WREG ',' gpr ',' '[' reg64_sp ']'
		{ emit_stxr($1, $2, $4, $7); }

	/* System & Hints */
	| SYSIMM imm_expr
		{ emit_sys_imm($1, $2.val); }
	| IMPL
		{ emit4($1); }
	;

mem
	: '[' reg64_sp ']'
		{ cur_mem.mode = AM_UOFF; cur_mem.base = $2; cur_mem.mod = MOD_NONE; cur_mem.exp.typ = S_ABS; cur_mem.exp.val = 0; }
	| '[' reg64_sp ',' imm_expr ']'
		{ cur_mem.mode = AM_UOFF; cur_mem.base = $2; cur_mem.mod = MOD_NONE; cur_mem.exp = $4; }
	| '[' reg64_sp ',' expr '@' RELOC_MOD ']'
		{ cur_mem.mode = AM_UOFF; cur_mem.base = $2; cur_mem.mod = $6; cur_mem.exp = $4; }
	| '[' reg64_sp ',' ':' RELOC_MOD ':' expr ']'
		{ cur_mem.mode = AM_UOFF; cur_mem.base = $2; cur_mem.mod = $5; cur_mem.exp = $7; }
	| '[' reg64_sp ',' '#' ':' RELOC_MOD ':' expr ']'
		{ cur_mem.mode = AM_UOFF; cur_mem.base = $2; cur_mem.mod = $6; cur_mem.exp = $8; }
	| '[' reg64_sp ',' imm_expr ']' '!'
		{ cur_mem.mode = AM_PRE; cur_mem.base = $2; cur_mem.mod = MOD_NONE; cur_mem.exp = $4; }
	| '[' reg64_sp ']' ',' imm_expr
		{ cur_mem.mode = AM_POST; cur_mem.base = $2; cur_mem.mod = MOD_NONE; cur_mem.exp = $5; }
	| '[' reg64_sp ',' XREG ']'
		{ cur_mem.mode = AM_REG; cur_mem.base = $2; cur_mem.index = $4; cur_mem.ext_opt = 3; cur_mem.shift = 0; cur_mem.mod = MOD_NONE; }
	| '[' reg64_sp ',' XREG ',' SHIFT imm_expr ']'
		{ if ($6 != SH_LSL) serror("only lsl allowed in register-offset addressing"); cur_mem.mode = AM_REG; cur_mem.base = $2; cur_mem.index = $4; cur_mem.ext_opt = 3; cur_mem.shift = (int)$7.val; cur_mem.mod = MOD_NONE; }
	| '[' reg64_sp ',' XREG ',' MEMEXT ']'
		{ if ($6 != 7) serror("only sxtx allowed with 64-bit X index"); cur_mem.mode = AM_REG; cur_mem.base = $2; cur_mem.index = $4; cur_mem.ext_opt = 7; cur_mem.shift = 0; cur_mem.mod = MOD_NONE; }
	| '[' reg64_sp ',' XREG ',' MEMEXT imm_expr ']'
		{ if ($6 != 7) serror("only sxtx allowed with 64-bit X index"); cur_mem.mode = AM_REG; cur_mem.base = $2; cur_mem.index = $4; cur_mem.ext_opt = 7; cur_mem.shift = (int)$7.val; cur_mem.mod = MOD_NONE; }
	| '[' reg64_sp ',' WREG ',' MEMEXT ']'
		{ if ($6 != 2) serror("only uxtw/sxtw allowed with 32-bit W index"); cur_mem.mode = AM_REG; cur_mem.base = $2; cur_mem.index = $4; cur_mem.ext_opt = 2; cur_mem.shift = 0; cur_mem.mod = MOD_NONE; }
	| '[' reg64_sp ',' WREG ',' MEMEXT imm_expr ']'
		{ if ($6 != 2) serror("only uxtw/sxtw allowed with 32-bit W index"); cur_mem.mode = AM_REG; cur_mem.base = $2; cur_mem.index = $4; cur_mem.ext_opt = 2; cur_mem.shift = (int)$7.val; cur_mem.mod = MOD_NONE; }
	| '[' reg64_sp ',' WREG ',' EXTENDOP ']'
		{ if ($6 != 2) serror("only sxtw allowed in register-offset addressing"); cur_mem.mode = AM_REG; cur_mem.base = $2; cur_mem.index = $4; cur_mem.ext_opt = 6; cur_mem.shift = 0; cur_mem.mod = MOD_NONE; }
	| '[' reg64_sp ',' WREG ',' EXTENDOP imm_expr ']'
		{ if ($6 != 2) serror("only sxtw allowed in register-offset addressing"); cur_mem.mode = AM_REG; cur_mem.base = $2; cur_mem.index = $4; cur_mem.ext_opt = 6; cur_mem.shift = (int)$7.val; cur_mem.mod = MOD_NONE; }
	;

fpreg
	: SREG		{ $$ = $1; }
	| DREG		{ $$ = $1; }
	;

fpreg_q
	: fpreg		{ $$ = $1; }
	| QREG		{ $$ = $1; }
	;

gpr
	: XREG		{ $$ = $1; }
	| WREG		{ $$ = $1; }
	| XZR		{ $$ = $1; }
	| WZR		{ $$ = $1; }
	;

gpr_sp
	: gpr		{ $$ = $1; }
	| SP		{ $$ = $1; }
	| WSP		{ $$ = $1; }
	;

reg64_sp
	: XREG		{ $$ = $1; }
	| SP		{ $$ = $1; }
	;

cond
	: COND		{ $$ = $1; }
	;

vlane
	: VLANE '[' absexp ']'
		{
			int sz = VEC_SZ($1);
			int max_idx = (16 >> sz) - 1;
			if ($3 < 0 || $3 > max_idx)
				serror("NEON lane index out of range");
			$$ = MAKE_VLANE($1, (int)$3);
		}
	;

imm_expr
	: '#' expr	{ $$ = $2; }
	| expr		{ $$ = $1; }
	;

opt_lsl12
	: /* empty */		{ $$ = 0; }
	| ',' SHIFT imm_expr	{ if ($2 != SH_LSL || ($3.val != 0 && $3.val != 12)) serror("only lsl #0 or lsl #12 allowed"); $$ = (int)$3.val; }
	;

opt_lsl_wide
	: /* empty */		{ $$ = 0; }
	| ',' SHIFT imm_expr	{ if ($2 != SH_LSL) serror("only lsl allowed"); $$ = (int)$3.val; }
	;
