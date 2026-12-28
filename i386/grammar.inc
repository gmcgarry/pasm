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

operation
	: PSEUDOOP_USE16		{ use32 = 0; address_long = 0; operand_long = 0; }
	| PSEUDOOP_USE32		{ use32 = 1; address_long = 1; operand_long = 1; }
	| PSEUDOOP_USE64		{ use32 = 2; address_long = 2; operand_long = 2; }
	| PSEUDOOP_CPU IDENT		{ }
	| PSEUDOOP_CPU NUMBER8		{ }
	| prefix oper			{ address_long = use32; operand_long = use32; }
	| prefix1			/* to allow for only prefixes on a line */
	;

prefix	: /* empty */
	| prefix1
	| prefix ATOGGLE		{ address_long = (use32 == 1) ? 0 : 1; }
	| prefix OTOGGLE		{ operand_long = (use32 == 0) ? 1 : 0; }
	;

prefix1	: prefix PREFIX			{ emit1($2); }
	;

oper	: NOOP_1			{ emit1($1); }
	| NOOP_2			{ emit2($1); }
	| JOP expr			{ branch($1, $2); }
	| JOP2 expr			{ ebranch($1, $2); }
	| PUSHOP ea_1			{ pushop($1); }
	| IOOP ACC ',' '(' R16 ')'	{ if ($5 != 2) serror("register error"); emit1($1+010); }
	| IOOP '(' R16 ')' ',' ACC	{ if ($3 != 2) serror("register error"); emit1($1+010); }
	| IOOP const ',' ACC 		{ emit1($1); fit(ufitb($2)); emit1((int)$2); }
	| IOOP ACC ',' const		{ emit1($1); fit(ufitb($4)); emit1((int)$4); }

	| BITTEST ea_ea			{ bittestop($1); }
	| ADDOP ea_ea			{ addop($1); }
	| ROLOP ea_ea			{ rolop($1); }
	| ROLOP ea_1			{ rolop1($1); }
	| INCOP ea_1			{ incop($1); }
	| NOTOP ea_1			{ notop($1); }
	| CALLOP ea_1 			{ callop($1 & 0xFFFF); }
	| CALLOP '*' ea_1		{ call_ind($1); }
	| CALFOP expr ',' expr		{ emit1($1>>8); adsize_exp($4, 0); newrelo($2.typ, RELO2); emit2((int)($2.val)); }
	| CALFOP '*' mem		{ emit_prefixes(0, -1, &op_2, 0); emit1(0xFF); ea_2($1 & 0xFF); }
	| ENTER const ',' const		{ fit(fitw($2)); fit(fitb($4)); emit1($1); emit2((int)$2); emit1((int)$4); }
	| LEAOP mem ',' xreg		{ leaop($1, $4, 0); }
	| LEAOP2 mem ',' xreg		{ leaop($1, $4, 1); }
	| ARPLOP R16 ',' ea_2 		{ emit1($1); ea_2(($2 & 7) << 3); }
	| ARPLOP R32 ',' ea_2 		{ emit1($1); ea_2(($2 & 7) << 3); }
	| LSHFT	ea_1 ',' xreg ',' ea_2	{ extshft($1, $4); }
	| LSHFT	ea_1 ',' ea_2		{ extshft($1, -1); }
	| EXTEND ea_2 ',' xreg		{ extendop($1, $4); }
	| EXTOP ea_2 ',' xreg 		{ extendop($1, $4); }
	| MOVSXD ea_2 ',' xreg		{ movsxd($4); }
	| EXTOP1 ea_1			{ emit_prefixes(0, -1, &op_1, 0); emit1(0x0F); emit1($1 & 07); ea_1($1 & 070); }
	| IMULB	ea_1			{ regsize(0); emit_prefixes(0, -1, &op_1, 0); emit1(0366); ea_1($1 & 070); }
	| IMUL ea_1			{ op_2 = op_1; RELOMOVE(rel_2, rel_1); imul($1, -1); }
	| IMUL ea_1 ',' ea_2		{ int dst = reg_2; if (!is_reg(dst) || (dst & IS_R8)) serror("register error"); op_2 = op_1; RELOMOVE(rel_2, rel_1); if (is_expr(reg_2)) { reg_1 = dst; rm_1 = base_hi_1 = index_hi_1 = rip_rel_1 = 0; } else { reg_1 = 0; } imul($1, dst); }
	| IMUL ea_1 ',' ea_2 ',' xreg	{ reverse(); imul($1, $6); }
	| INT const  			{ if ($2 == 3) emit1(0314); else { fit(ufitb($2)); emit1(0315); emit1((int)$2); } }
	| RET				{ emit1($1); }
	| RET expr			{ emit1($1-1); newrelo($2.typ, RELO2); emit2((int)($2.val)); }
	| SETCC ea_2			{ if (reg_2 & (IS_R16|IS_R32|IS_R64|IS_RSEG)) { serror("register error"); } emit_prefixes(0, -1, &op_2, 0); emit1(0x0F); emit1($1 | 0x90); ea_2(0); }
	| XCHG ea_ea			{ xchg($1); }
	| TEST ea_ea			{ test($1); }
	| MOV ea_ea			{ mov($1); }
	| MOV ea_1 ',' RSYSCR		{ if (($1 & OP_MASK) != 1 || !(reg_1 & (IS_R32|IS_R64))) serror("syntax error"); if (use32 == 2 && (reg_1 & 8)) emit1(0x41); emit1(0x0F); emit1(0x22); emit1(0300 | ($4 << 3) | (reg_1 & 07)); }
	| MOV ea_1 ',' RSYSDR		{ if (($1 & OP_MASK) != 1 || !(reg_1 & (IS_R32|IS_R64))) serror("syntax error"); if (use32 == 2 && (reg_1 & 8)) emit1(0x41); emit1(0x0F); emit1(0x23); emit1(0300 | ($4 << 3) | (reg_1 & 07)); }
	| MOV ea_1 ',' RSYSTR		{ if (($1 & OP_MASK) != 1 || !(reg_1 & (IS_R32|IS_R64))) serror("syntax error"); emit1(0x0F); emit1(0x26); emit1(0300 | ($4 << 3) | (reg_1 & 07)); }
	| MOV RSYSCR ',' xreg		{ if (($1 & OP_MASK) != 1) serror("syntax error"); if (use32 == 2 && ($4 & 8)) emit1(0x41); emit1(0x0F); emit1(0x20); emit1(0300 | ($2 << 3) | ($4 & 7)); }
	| MOV RSYSDR ',' xreg		{ if (($1 & OP_MASK) != 1) serror("syntax error"); if (use32 == 2 && ($4 & 8)) emit1(0x41); emit1(0x0F); emit1(0x21); emit1(0300 | ($2 << 3) | ($4 & 7)); }
	| MOV RSYSTR ',' xreg		{ if (($1 & OP_MASK) != 1) serror("syntax error"); emit1(0x0F); emit1(0x24); emit1(0300 | ($2 << 3) | ($4 & 7)); }
/* Intel 80[23]87 coprocessor instructions */
	| FNOOP				{ emit1($1); emit1($1 >> 8); }
	| FMEM mem			{ emit_prefixes(0, -1, &op_2, 0); emit1($1); ea_2(($1 >> 8) & 070); }
	| FMEM_AX mem			{ emit_prefixes(0, -1, &op_2, 0); emit1($1); ea_2(($1 >> 8) & 070); }
	| FMEM_AX R16			{ if ($2 != 0) { serror("illegal register"); } emit1(FESC | 7); emit1(7 << 5); }
	| FMEM_AX R32			{ if ($2 != 0) { serror("illegal register"); } emit1(FESC | 7); emit1(7 << 5); }
	| FST_I st_i			{ emit1($1); emit1(($1 >> 8) | $2); }
	| FST_I ST			{ emit1($1); emit1($1 >> 8); }
	| FST_ST ST ',' st_i		{ emit1($1 | 4); emit1(($1 >> 8) | $4); }
	| FST_ST2 ST ',' st_i		{ emit1($1 | 4); emit1(($1 >> 8) | $4); }
	| FST_ST st_i ',' ST		{ emit1($1); emit1(($1 >> 8) | $2); }
	| FST_ST2 st_i ',' ST		{ emit1($1); emit1((($1 >> 8) | $2) ^ 010); }
	| FST_I 			{ emit1($1 | 4); emit1(($1 >> 8) | 1); }
	| FST_ST 			{ emit1($1 | 4); emit1(($1 >> 8) | 1); } 
	| FST_ST2			{ emit1($1 | 4); emit1(($1 >> 8) | 1); }
	| FCOMI st_i ',' ST		{ emit1($1); emit1(($1 >> 8) | $2); }
	| FCOMI ST ',' st_i		{ emit1($1); emit1(($1 >> 8) | $4); }
	| FCOMI st_i			{ emit1($1); emit1(($1 >> 8) | $2); }
/* 486 instructions */
	| BSWAP R32			{ emit1(0x0F); emit1($1 | ($2 & 7)); }
	| BSWAP R32X			{ if (use32 != 2) serror("bad register"); emit1(0x41); emit1(0x0F); emit1($1 | ($2 & 7)); }
	| BSWAP R64			{ if (use32 != 2) serror("bad register"); emit1(0x48 | (($2 & 8) ? 1 : 0)); emit1(0x0F); emit1($1 | ($2 & 7)); }
	| EXTOPBW ea_ea			{ regsize($1); if (!is_reg(reg_2)) serror("register error"); emit_prefixes($1, reg_2, &op_1, 0); emit1(0x0F); emit1($1 & OP_MASK); ea_1((reg_2 & 7) << 3); }
	| MOVABS '$' expr ',' R64
	  {
		if (use32 != 2) serror("movabsq requires 64-bit mode");
		emit1(0x48 | (($5 & 8) ? 1 : 0));
		emit1(0xB8 | ($5 & 7));
		emit_reloc_val($3, RELO8, 8, 0);
	  }
	| ENDBR				{ emit1(0xF3); emit1(0x0F); emit1(0x1E); emit1($1); }
	| CMOVOP ea_ea
	  {
		if (!is_reg(reg_1) || (reg_1 & IS_R8))
			serror("cmov requires 16/32/64-bit destination register");
		emit_prefixes($1, reg_1, &op_2, 0);
		emit1(0x0F);
		emit1($1 & OP_MASK);
		ea_2((reg_1 & 7) << 3);
	  }

/* SSE / SSE2 scalar & packed floating-point */
	| SSE_RM XMM ',' XMM		{ sse_rm_xmm($1, $4, 1, $2); }
	| SSE_RM mem ',' XMM		{ sse_rm_xmm($1, $4, 0, 0); }
	| SSE_MOV XMM ',' XMM		{ sse_rm_xmm($1, $4, 1, $2); }
	| SSE_MOV mem ',' XMM		{ sse_rm_xmm($1, $4, 0, 0); }
	| SSE_MOV XMM ',' mem		{ op_1 = op_2; RELOMOVE(rel_1, rel_2); sse_xmm_rm($1 + 1, $2); }
	| SSE_MOVDQ XMM ',' XMM		{ sse_rm_xmm($1, $4, 1, $2); }
	| SSE_MOVDQ mem ',' XMM		{ sse_rm_xmm($1, $4, 0, 0); }
	| SSE_MOVDQ XMM ',' mem		{ op_1 = op_2; RELOMOVE(rel_1, rel_2); sse_xmm_rm(($1 & ~0xFF) | 0x7F, $2); }
	| SSE_MOVD ea_2 ',' XMM		{ sse_rm_xmm($1, $4, 0, 0); }
	| SSE_MOVD XMM ',' ea_1		{ sse_xmm_rm(($1 & ~0xFF) | 0x7E, $2); }
	| SSE_CVT_I2F ea_2 ',' XMM	{ sse_cvt_i2f($1, $4); }
	| SSE_CVT_F2I XMM ',' xreg	{ sse_cvt_f2i($1, $4, 1, $2); }
	| SSE_CVT_F2I mem ',' xreg	{ sse_cvt_f2i($1, $4, 0, 0); }
	| MOV XMM ',' XMM		{ sse_rm_xmm(SSE_F3 | 0x7E, $4, 1, $2); }
	| MOV ea_1 ',' XMM		{ sse_movq_to_xmm($1, $4); }
	| MOV XMM ',' ea_1		{ sse_movq_from_xmm($1, $2); }
	;

st_i	: ST '(' absexp ')'		{ if (!fit3($3)) { serror("illegal index in FP stack"); } $$ = $3; }
	;

mem	: expr optPLT
	  {
		base_hi_2 = 0; index_hi_2 = 0; rip_rel_2 = 0; op_2.got_rel = 0;
		exp_2 = $1;
		RELOMOVE(rel_2, relonami);
		if (use32 == 2) {
			/* 64-bit mode: bare disp32 must use SIB 0x25 (otherwise mod=0,rm=5 is RIP-relative) */
			reg_2 = 05; mod_2 = 0; rm_2 = 04; sib_2 = 040;
		} else {
			reg_2 = (address_long ? 05 : 06); mod_2 = 0; rm_2 = 05; sib_2 = 0;
		}
	  }
	| bases				{ exp_2.val = 0; exp_2.typ = S_ABS; op_2.got_rel = 0; indexed(); }
	| expr bases			{ exp_2 = $1; op_2.got_rel = 0; indexed(); RELOMOVE(rel_2, relonami); }
	| expr '(' RIP ')'
	  {
		if (use32 != 2) serror("bad register");
		reg_2 = 5; mod_2 = 0; rm_2 = 05; sib_2 = 0;
		base_hi_2 = 0; index_hi_2 = 0; rip_rel_2 = 1; op_2.got_rel = 0;
		exp_2 = $1;
		RELOMOVE(rel_2, relonami);
	  }
	| expr GOTPCREL '(' RIP ')'
	  {
		if (use32 != 2) serror("bad register");
		reg_2 = 5; mod_2 = 0; rm_2 = 05; sib_2 = 0;
		base_hi_2 = 0; index_hi_2 = 0; rip_rel_2 = 1; op_2.got_rel = 1;
		exp_2 = $1;
		RELOMOVE(rel_2, relonami);
	  }
	;

optPLT	: /* empty */
	| PLT
	;

bases	: '(' ireg ')'
	  {
		base_hi_2 = ($2 & 8) ? 1 : 0;
		index_hi_2 = 0;
		rip_rel_2 = 0;
		reg_2 = (address_long ? ($2 & 7) : sr_m[$2 & 7]);
		sib_2 = 0;
		rm_2 = 0;
	  }
	| '(' ireg ',' ireg ',' scale ')'
	  {
		base_hi_2 = ($2 & 8) ? 1 : 0;
		index_hi_2 = ($4 & 8) ? 1 : 0;
		rip_rel_2 = 0;
		if (address_long) {
			if ($4 == 4) serror("register error");
			reg_2 = $2 & 7;
			rm_2 = 04;
			sib_2 |= (($4 & 7) << 3) | ($2 & 7);
		} else {
			reg_2 = dr_m[$2 & 7][$4 & 7];
			rm_2 = 0;
		}
	  }
	| '(' ireg ',' ireg ')'
	  {
		base_hi_2 = ($2 & 8) ? 1 : 0;
		index_hi_2 = ($4 & 8) ? 1 : 0;
		rip_rel_2 = 0;
		if (address_long) {
			if ($4 == 4) serror("register error");
			reg_2 = $2 & 7;
			rm_2 = 04;
			sib_2 = (($4 & 7) << 3) | ($2 & 7);
		} else {
			reg_2 = dr_m[$2 & 7][$4 & 7];
			rm_2 = 0;
		}
	  }
	| '(' ',' ireg ',' absexp ')'
	  {
		rip_rel_2 = 0;
		if ($5 == 1) {
			base_hi_2 = ($3 & 8) ? 1 : 0;
			index_hi_2 = 0;
			reg_2 = $3 & 7;
			sib_2 = 0;
			rm_2 = 0;
		} else {
			if ($3 == 4) serror("register error");
			base_hi_2 = 0;
			index_hi_2 = ($3 & 8) ? 1 : 0;
			rm_2 = 04;
			sib_2 = checkscale($5) | (($3 & 7) << 3) | 5;
			reg_2 = 015;
		}
	  }
	;

ireg	: R16				{ if ($1 >= 8) serror("bad register"); $$ = $1; }
	| R32				{ if (use32 == 2) address_long = 1; $$ = $1; }
	| R32X				{ if (use32 != 2) serror("bad register"); address_long = 1; $$ = $1; }
	| R64				{ if (use32 != 2) serror("bad register"); $$ = $1; }
	;

xreg	: R16				{ if ($1 >= 8 && use32 != 2) serror("bad register"); $$ = $1 | IS_R16 | IS_R32; }
	| R32				{ $$ = $1 | IS_R32; }
	| R32X				{ if (use32 != 2) serror("bad register"); $$ = $1 | IS_R32; }
	| R64				{ if (use32 != 2) serror("bad register"); $$ = $1 | IS_R32 | IS_R64; }
	;

scale	: /* empty */			{ sib_2 = 0; }
	| absexp			{ sib_2 = checkscale($1); }
	;

const	: '$' absexp			{ $$ = $2; }
	;

ea_2	: mem				{ }
	| R8				{ reg_2 = ($1 | IS_R8) | (address_long ? 0 : 0300); rm_2 = 0; base_hi_2 = index_hi_2 = rip_rel_2 = 0; }
	| R8X				{ if (use32 != 2) serror("bad register"); reg_2 = $1 | IS_R8 | ($1 < 8 ? IS_REX8 : 0); rm_2 = 0; base_hi_2 = index_hi_2 = rip_rel_2 = 0; }
	| R16 				{ if ($1 >= 8 && use32 != 2) serror("bad register"); reg_2 = ($1 | IS_R16 | IS_R32) | (address_long ? 0 : 0310); rm_2 = 0; base_hi_2 = index_hi_2 = rip_rel_2 = 0; }
	| R32 				{ reg_2 = ($1 | IS_R32) | (address_long ? 0 : 0310); rm_2 = 0; base_hi_2 = index_hi_2 = rip_rel_2 = 0; }
	| R32X				{ if (use32 != 2) serror("bad register"); reg_2 = ($1 | IS_R32); rm_2 = 0; base_hi_2 = index_hi_2 = rip_rel_2 = 0; }
	| R64 				{ if (use32 != 2) serror("bad register"); reg_2 = ($1 | IS_R32 | IS_R64); rm_2 = 0; base_hi_2 = index_hi_2 = rip_rel_2 = 0; }
	| RSEG				{ reg_2 = ($1 | IS_RSEG) | (address_long ? 0 : 020); rm_2 = 0; base_hi_2 = index_hi_2 = rip_rel_2 = 0; }
	| '$' expr 			{ reg_2 = IS_EXPR | (address_long ? 0 : 040); exp_2 = $2; rm_2 = 0; base_hi_2 = index_hi_2 = rip_rel_2 = 0; RELOMOVE(rel_2, relonami); }
	| RSEG ':' mem			{ static const int prefix[] = { 0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65 }; emit1(prefix[$1]); }
	;

ACC	: R8				{ if ($1 != 0) serror("bad register"); $$ = $1; }
	| R16				{ if ($1 != 0) serror("bad register"); $$ = $1; }
	| R32				{ if ($1 != 0) serror("bad register"); $$ = $1; }
	;


ea_1	: ea_2				{ op_1 = op_2; RELOMOVE(rel_1, rel_2); }
	;

ea_ea	: ea_1 ',' ea_2			{ reverse(); /* swapping operand order; Intel to AT&T format */ }
	;
