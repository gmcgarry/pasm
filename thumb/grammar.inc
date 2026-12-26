/*-
 * Copyright (c) 2021 Gregory McGarry <g.mcgarry@ieee.org>
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

/*
 *  Pre-UAL syntax.  COMPAT_GAS includes support for common UAL syntax.
 */

#define MASK(val,nbits)				((val)&((1<<(nbits))-1))
#define BITS(val,nbits,shift)			(MASK((val),(nbits))<<(shift))

#define ISA(val)				do { if (isa < val) serror("invalid instruction for ISA"); } while(0)

operation
	: PSEUDOOP_ARCH IDENT			{ setarch($2->i_name); }
	| PSEUDOOP_CPU IDENT 			{ setcpu($2->i_name); }
	| PSEUDOOP_FPU IDENT			{ setfpu($2->i_name); }
	| PSEUDOOP_MODE				{ if (pass == PASS_1) warning("ignoring .thumb directive"); }
	| PSEUDOOP_THUMBFUNC			{ if (pass == PASS_1) warning("ignoring .thumb_func directive"); }
	| PSEUDOOP_POOL				{ emit_literals(); }
#ifdef COMPAT_GAS
	| PSEUDOOP_EABIATTR NUMBER8 ',' NUMBER8	{ if (pass == PASS_1) warning("ignoring .eabi directive"); }
	| PSEUDOOP_SYNTAX IDENT			{ if (pass == PASS_1) warning("ignoring .syntax directive"); }
	| PSEUDOOP_CODE NUMBER8			{ if (pass == PASS_1) warning("ignoring .code directive"); }
#endif

	| IMPL					{ emit2($1); }

	| SHIFT format_01			{ emit2($1|$2); }
	| SHIFT REG ',' REG			{ emit2(0x4000|BITS($1>>12,1,8)|BITS(~($1>>12),1,7)|BITS($1>>11,1,6)|BITS($4,3,3)|BITS($2,3,0)); }
#ifdef COMPAT_GAS
	| SHIFT REG ',' REG ',' REG		{ if ($2 != $4) serror("bad operands"); emit2(0x4000|BITS($1>>12,1,8)|BITS(~($1>>12),1,7)|BITS($1>>11,1,6)|BITS($6,3,3)|BITS($2,3,0)); }
#endif

	| ADD format_02				{ emit2($1|$2); }
	| ADD format_03				{ emit2(0x3000|BITS($1>>9,1,11)|$2); }
	| ADD format_13				{ emit2(0xB000|BITS($1>>9,1,7)|$2); }
	| ADD format_05b			{ emit2(0x4400|$2); }
	| ADD format_12b			{ emit2(0xa000|$2); }

	| SUB format_02				{ emit2($1|$2); }
	| SUB format_03				{ emit2(0x3800|$2); }
	| SUB format_13				{ emit2(0xB080|$2); }

	| MOV format_03				{ emit2(0x2000|$2); }
	| MOV format_04				{ emit2(0x0000|$2); }
	| MOV format_05				{ emit2(0x4600|$2); }

	| CMP format_03				{ emit2(0x2800|$2); }
	| CMP format_04				{ emit2(0x4280|$2); }
	| CMP format_05				{ emit2(0x4500|$2); }

	| ADR format_12				{ emit2($1|$2); }

	| DATA1 format_04			{ emit2($1|$2); }

	| LDST format_07			{ emit2(0x5000|BITS($1,1,11)|$2); }
	| LDST format_09			{ emit2(0x6000|BITS($1,1,11)|$2); }
	| LDST format_11			{ emit2(0x9000|BITS($1,1,11)|$2); }
	| LDST format_12_pc			{ emit2(0x4800|$2); if ($1 != 1) serror("invalid format"); }
	| LDST format_06			{ emit2(0x4800|$2); if ($1 != 1) serror("invalid format"); }

	| LDSTB format_07			{ emit2(0x5400|BITS($1,1,11)|$2); }
	| LDSTB format_09b			{ emit2(0x7000|BITS($1,1,11)|$2); }

	| LDSTH format_08			{ emit2(0x5200|BITS($1,1,11)|$2); }
	| LDSTH format_10			{ emit2(0x8000|BITS($1,1,11)|$2); }

	| LDRS format_08			{ emit2(0x5600|BITS($1,1,11)|$2); }

	| STACK format_14			{
							int is_pop = ($1 & 0x0800) != 0;
							if (!is_pop && ($2 & (1 << 9)))
								serror("cannot push PC");
							if (is_pop && ($2 & (1 << 8)))
								serror("cannot pop LR");
							emit2($1 | ($2 & 0xFF) | (($2 & 0x300) ? (1 << 8) : 0));
						}

	| LDM format_15				{ emit2($1|$2); }

	| BREXCH REG				{ emit2($1|BITS($2,4,3)); }
	| BREXCH PC				{ emit2($1|BITS($2,4,3)); }
	| BREXCH LR				{ emit2($1|BITS($2,4,3)); }
	| LBRANCH expr				{
							int off;
#ifdef OBJECT_FORMAT
							if (obj_is_active() && relo_needed($2.typ, RELO4 | RELPC | RELPLT)) {
								newrelo_addend($2.typ, RELO4 | RELPC | RELPLT, 0);
								off = -2;
							} else
#endif
							{
								long rel = $2.val - (DOTVAL + 4);
								if (pass == PASS_3 && (rel & 1)) serror("bad alignment");
								off = (int)(rel >> 1);
							}
							emit2(0xf000|BITS(off>>21,1,10)|BITS(off>>11,10,0));
							emit2(0xf800|BITS(off,11,0));
						}
#if 0
	| BREXCH offset				{ XXXX }
#endif
	| BRANCH format_16			{ emit2($1|BITS($2,8,0)); }
	| UBRANCH format_18			{ emit2($1|BITS($2,11,0)); }

	| SVC format_17				{ emit2($1|BITS($2,8,0)); }
	| SWI absexp				{ emit2($1|BITS($2,8,0)); }
	| IT					{ emit2(0xBF08); }
	| IT COND				{
							int opc = 0xBF00|BITS($2,4,4);
							int mask = 0x1;
							int v = $2&mask;
							while (($1&mask) == 0) {
								mask <<= 1;
								v <<= 1;
							}
							opc |= mask;
							mask <<= 1;
							v <<= 1;
							while (mask != 0x10) {
								opc |= ($1&mask) ^ v;
								mask <<= 1;
								v <<= 1;
							}
							emit2(opc);
						}

	| CPS IDENT				{
							const char *p = $2->i_name;
							int flags = 0;
							if (pass == PASS_1 && ($2->i_type & S_SCTMASK) == S_UND) {
								$2->i_type = S_ABS;
								unresolved--;
							}
							for (; *p; p++) {
								if (*p == 'a' || *p == 'A') flags |= 4;
								else if (*p == 'i' || *p == 'I') flags |= 2;
								else if (*p == 'f' || *p == 'F') flags |= 1;
								else serror("invalid CPS flag");
							}
							emit2($1 | flags);
						}
	| MSR PSR ',' REG			{ ISA(ARMv6M); emit2(0xF380|BITS($4,4,0)); emit2(0x8800|BITS($2,8,0)); }
	| MSR APSR ',' REG			{ ISA(ARMv6M); emit2(0xF380|BITS($4,4,0)); emit2(0x8800); }
	| MRS REG ',' PSR			{ ISA(ARMv6M); emit2(0xF3EF); emit2(0x8000|BITS($2,4,8)|BITS($4,8,0)); }
	| MRS REG ',' APSR			{ ISA(ARMv6M); emit2(0xF3EF); emit2(0x8000|BITS($2,4,8)); }

	| CBNZ format_20			{ ISA(ARMv6T2); emit2($1|$2); }
	;

format_01
	: REG ',' REG ',' '#' absexp		{ $$ = BITS($6,5,6)|BITS($3,3,3)|BITS($1,3,0); }
	;

format_02
	: REG ',' REG ',' REG			{ $$ = BITS(0,1,10)|BITS($5,3,6)|BITS($3,3,3)|BITS($1,3,0); }
	| REG ',' REG ',' '#' absexp		{ $$ = BITS(1,1,10)|BITS($6,3,6)|BITS($3,3,3)|BITS($1,3,0); }
	;

format_03
	: REG ',' '#' absexp			{ $$ = BITS($1,3,8)|BITS($4,8,0); }
	;

format_04
	: REG ',' REG				{ $$ = BITS($3,3,3)|BITS($1,3,0); }
#ifdef COMPAT_GAS
	| REG ',' REG ',' zero			{ $$ = BITS($3,3,3)|BITS($1,3,0); }
	| REG ',' REG ',' REG			{ $$ = BITS($5,3,3)|BITS($1,3,0); if ($1 != $3) serror("bad operands"); }
#endif
	;

//        46de            mov     lr, fp
//        46de            mov     r14, r11
//	0x46de -> 0 1 0 0 | 0 1 1 0 | 1 | 1 0 1 1 | 1 1 0
//        4673            mov     r3, r14
//	0x4673 -> 0 1 0 0 | 0 1 1 0 | 0 | 1 1 1 0 | 0 1 1

hireg
	: REGHI					{ $$ = $1; }
	| SP					{ $$ = $1; }
	| LR					{ $$ = $1; }
	| PC					{ $$ = $1; }
	;

anyreg
	: REG					{ $$ = $1; }
	| hireg					{ $$ = $1; }
	;

format_05
	: hireg ',' anyreg			{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
	| REG ',' hireg				{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
	;

//	add ip,ip,7
//	bc
//	1 0111 100

format_05b
	: REGHI ',' anyreg			{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
	| LR ',' anyreg				{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
	| PC ',' anyreg				{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
	| SP ',' anyreg				{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
	| REG ',' REGHI				{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
	| REG ',' LR				{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
	| REG ',' SP				{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
	| REG ',' PC				{ $$ = BITS($1>>3,1,7)|BITS($3,4,3)|BITS($1,3,0); }
#ifdef COMPAT_GAS
	| REGHI ',' REGHI ',' anyreg		{ if ($1 != $3) serror("bad syntax"); $$ = BITS($1>>3,1,7)|BITS($5,4,3)|BITS($1,3,0); }
	| LR ',' LR ',' anyreg			{ if ($1 != $3) serror("bad syntax"); $$ = BITS($1>>3,1,7)|BITS($5,4,3)|BITS($1,3,0); }
	| PC ',' PC ',' anyreg			{ if ($1 != $3) serror("bad syntax"); $$ = BITS($1>>3,1,7)|BITS($5,4,3)|BITS($1,3,0); }
	| SP ',' SP ',' anyreg			{ if ($1 != $3) serror("bad syntax"); $$ = BITS($1>>3,1,7)|BITS($5,4,3)|BITS($1,3,0); }
	| REG ',' REG ',' hireg			{ if ($1 != $3) serror("bad syntax"); $$ = BITS($1>>3,1,7)|BITS($5,4,3)|BITS($1,3,0); }
	| REG ',' SP ',' anyreg			{ serror("bad syntax"); $$ = 0; }
	| REG ',' PC ',' anyreg			{ serror("bad syntax"); $$ = 0; }
#endif
	;

format_06
	: REG ',' '=' expr			{
							ADDR_T addr = add_literal($4.val);
							if (pass == PASS_3 && (addr&3))
								serror("bad alignment");
							ADDR_T offset = addr - ((DOTVAL + 4) & ~3);
							$$ = BITS($1,3,8)|BITS(offset>>2,8,0);
						}
	;

format_07
	: REG ',' '[' REG ',' REG ']'		{ $$ = BITS($6,3,6)|BITS($4,3,3)|BITS($1,3,0); }
	;

format_08
	: format_07				{ $$ = $1; }
	;

format_09
	: REG ',' '[' REG optimm ']'		{ $$ = BITS($5>>2,5,6)|BITS($4,3,3)|BITS($1,3,0); }
	;

format_09b
	: REG ',' '[' REG optimm ']'		{ $$ = BITS($5,5,6)|BITS($4,3,3)|BITS($1,3,0); }
	;

format_10
	: REG ',' '[' REG optimm ']'		{ $$ = BITS($5>>1,5,6)|BITS($4,3,3)|BITS($1,3,0); }
	;

format_11
	: REG ',' '[' SP optimm ']'		{ $$ = BITS($1,3,8)|BITS($5>>2,8,0); }
	;

format_12_pc
	: REG ',' '[' PC optimm ']'		{ $$ = BITS(0,1,10)|BITS($1,3,8)|BITS($5>>2,8,0); }
	| REG ',' offset32			{ $$ = BITS(0,1,10)|BITS($1,3,8)|BITS($3>>2,8,0); }
	;

format_12
	: REG ',' '[' SP optimm ']'		{ $$ = BITS(1,1,10)|BITS($1,3,8)|BITS($5>>2,8,0); }
	| format_12_pc				{ $$ = $1; }
	;

format_12b
	: REG ',' SP ',' '#' absexp		{ $$ = BITS(1,1,11)|BITS($1,3,8)|BITS($6>>2,8,0); }
	| REG ',' PC ',' '#' absexp		{ $$ = BITS(0,1,11)|BITS($1,3,8)|BITS($6>>2,8,0); }
	;

format_13
	: SP ',' '#' absexp			{ $$ = BITS($4>>2,7,0); }
#ifdef COMPAT_GAS
	| SP ',' SP ',' '#' absexp		{ $$ = BITS($6>>2,7,0); }
#endif
	;

format_14
	: reg					{ if ($1 == 14) $1 = 8; else if ($1 == 15) $1 = 9; $$ = (1<<$1); }
	| reglist				{ $$ = $1; }
	;

format_15
	: REG ',' reglist			{ $$ = BITS($1,3,8)|BITS($3,8,0); }
	| REG '!' ',' reglist			{ $$ = BITS($1,3,8)|BITS($4,8,0); if ((1<<$1)&$4) serror("bad register list"); }
	;

format_16
	: offset				{ $$ = $1>>1; /* if (pass == PASS_2 && ($1&1)) serror("bad branch alignment"); */ }
	;

format_17
	: '#' absexp				{ $$ = $2; /* 8-bit immediate */ }
	;

format_18
	: offset				{ $$ = $1>>1; /* 11-bit offset */ }
	;

format_20
	: REG ',' offset			{ int off = $3 >> 1; fit(fitx(off, 6)); $$ = BITS(off>>5,1,9)|BITS(off,5,3)|BITS($1,3,0); }
	;

offset	: expr					{ $$ = ($1.val - (DOTVAL+4)); }
	;

offset32: expr					{ if (pass == PASS_1 && $1.val&3) serror("bad word alignment"); $$ = ($1.val - ((DOTVAL+4)&~3)); }
	;

optimm
	: /* empty */				{ $$ = 0; }
	| ',' '#' absexp			{ $$ = $3; }
	;

zero
	: '#' absexp				{ if ($2 != 0) serror("must be zero"); }
	;

reglist
	: '{' rlist '}'				{ $$ = $2; }
	;

rlist
	: reg					{ if ($1 == 14) $1 = 8; else if ($1 == 15) $1 = 9; $$ = 1<<$1; }
	| rlist ',' reg				{ if ($3 == 14) $3 = 8; else if ($3 == 15) $3 = 9; $$ = $1|1<<$3; }
	| REG '-' REG				{ for ($$ = 0; $1 <= $3; $1++) { $$ |= (1<<$1); } }
	;

reg
	: REG					{ $$ = $1; }
	| LR					{ $$ = $1; }
	| PC					{ $$ = $1; }
	;
