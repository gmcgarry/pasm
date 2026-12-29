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

#define MASK(b)		(~((1<<(b))-1))
#define FIT(x,b)	(((x) >= 0) ? (((x) & MASK(b)) == 0) : ((-(x) - 1) & MASK((b) - 1)) == 0)

#define emit3(x)		do { emit1((x) >> 0); emit1((x) >> 8); emit1((x) >> 16); } while (0)
#define encodeRRRN(x,r,s,t)	((x) | ((r) << 12) | ((s) << 8) | ((t) << 4))
#define encodeRRR(x,r,s,t)	((x) | ((r) << 12) | ((s) << 8) | ((t) << 4))

operation
	: PSEUDOOP_LITPOS				{ align(4, 0, 0); }
	| PSEUDOOP_SECTION sectname ',' STRING ',' ELF_SHTYPE      { newsect($2, $<y_word>6, stringbuf); }
	| PSEUDOOP_LITERAL IDENT ',' expr ',' expr	{ literal2($2, $4, $6); }
	| PSEUDOOP_LITERAL IDENT ',' expr		{ literal($2, $4); }
	| insn24					{ emit3($1); }
	| insn16					{ emit2($1); }
	;

insn16	: FORMAT_RRRN					{ $$ = $1; }
	| FORMAT_RRRN_RST	REG ',' REG ',' REG	{ $$ = encodeRRRN($1, $2, $4, $6); }
	| FORMAT_RRRN_I4	imm4			{ $$ = encodeRRRN($1, 0, $2, 0); }
	| FORMAT_RRRN_TS	REG ',' REG		{ $$ = encodeRRRN($1, 0, $4, $2); }			/* _st_ */
	| FORMAT_RRRN_TSIx4	REG ',' REG ',' absexp	{
			if (($6 & 3) != 0 || $6 < 0 || $6 > 60)
				serror("narrow offset must be 4-byte aligned and 0..60");
			$$ = encodeRRRN($1, $6 / 4, $4, $2);
		}
	| FORMAT_RRRN_RSI	REG ',' REG ',' imm_4n1		{ $$ = encodeRRRN($1, $2, $4, $6); }			/* rst_ */
	| FORMAT_RI7		REG ',' imm7_m32	{ $$ = encodeRRRN($1, $4&0xf, $2, ($4>>4)&0x7); }	/* xsx_ */
	| FORMAT_RI6		REG ',' rel6		{ $$ = encodeRRRN($1, $4&0xf, $2, ($4>>4)&0x3); }	/* xsx_ */
	;

insn24	: FORMAT_RRR					{ $$ = encodeRRR($1, 0, 0, 0); }			/*_______ */
	| FORMAT_RRR_S		REG			{ $$ = encodeRRR($1, 0, $2, 0); }			/* -__s__ */
	| FORMAT_RRR_RSS	REG ',' REG		{ $$ = encodeRRR($1, $2, $4, $4); }			/* __rss_ */
	| FORMAT_RRR_RS		REG ',' REG		{ $$ = encodeRRR($1, $2, $4, 0); }			/* __rs__ */
	| FORMAT_RRR_RS		REG ',' FREG		{ $$ = encodeRRR($1, $2, $4, 0); }			/* rfr */
	| FORMAT_RRR_RS		FREG ',' REG		{ $$ = encodeRRR($1, $2, $4, 0); }			/* wfr */
	| FORMAT_RRR_RT		REG ',' REG		{ $$ = encodeRRR($1, $2, 0, $4); }			/* __r_t_ */
	| FORMAT_RRR_RST	REG ',' REG ',' REG	{ $$ = encodeRRR($1, $2, $4, $6); }			/* __rst_ */
	| FORMAT_RSR		REG ',' SREG 		{ $$ = encodeRRR($1, ($4>>4)&0xf, $4&0xf, $2); }	/* sr in 15:8, t in 7:4 */
	| FORMAT_RSR		REG ',' uimm8		{ $$ = encodeRRR($1, ($4>>4)&0xf, $4&0xf, $2); }
	| FORMAT_RUR		REG ',' uimm8		{ $$ = encodeRRR($1, $2, ($4>>4)&0xf, $4&0xf); }	/* rur */
	| FORMAT_WUR		REG ',' uimm8		{ $$ = encodeRRR($1, ($4>>4)&0xf, $4&0xf, $2); }	/* wur */
	| FORMAT_RRR_I4		imm4			{ $$ = encodeRRR($1, 0, $2, 0); }			/* waiti */
	| FORMAT_RRR_L		imm4			{ $$ = encodeRRR($1, 0, $2, 0); }			/* rfi */
	| FORMAT_RRR_TI4	REG ',' imm4		{ $$ = encodeRRR($1, 0, $4, $2); }			/* rsil */
	| FORMAT_RRR_ST		imm4 ',' imm4		{ $$ = encodeRRR($1, 0, $2, $4); }			/* break */
	| FORMAT_RRR_RSIp7	REG ',' REG ',' absexp	{
			if ($6 < 7 || $6 > 22)
				serror("sext/clamps immediate out of range (7..22)");
			$$ = encodeRRR($1, $2, $4, ($6 - 7) & 0xf);
		}
	| FORMAT_RRR_F2I	REG ',' FREG ',' imm4	{ $$ = encodeRRR($1, $2, $4, $6); }			/* trunc.s..ceil.s */
	| FORMAT_RRR_I2F	FREG ',' REG ',' imm4	{ $$ = encodeRRR($1, $2, $4, $6); }			/* float.s/ufloat.s */
	| FORMAT_RRI4_TSRx4	REG ',' REG ',' absexp	{
			if (($6 & 3) != 0 || $6 < -64 || $6 > -4)
				serror("l32e/s32e offset must be 4-byte aligned and -64..-4");
			$$ = encodeRRR($1, ($6 / 4) & 0xf, $4, $2);
		}
	| FORMAT_RRI8_SIx4	REG ',' imm8_x4		{ $$ = encodeRRR($1, 0, $2, 0) | (($4 & 0xff) << 16); }	/* dhi/dhwb/ihi/ipf */
	| FORMAT_RRI4_SIx16	REG ',' absexp		{
			if (($4 & 15) != 0 || $4 < 0 || $4 > 240)
				serror("cache offset must be 16-byte aligned and 0..240");
			$$ = encodeRRR($1, 0, $2, 0) | ((($4 / 16) & 0xf) << 20);
		}
	| FORMAT_RRR_A		imm5			{ $$ = encodeRRR($1, ($2>>4)&1, $2&0xf, 0); }		/* ssai */
	| FORMAT_RRR_TS		BREG ',' BREG		{ $$ = encodeRRR($1, 0, $4, $2); }			/* all4/all8/any4/any8 */
	| FORMAT_RRR_TS		REG ',' REG		{ $$ = encodeRRR($1, 0, $4, $2); }			/* movsp */
	| FORMAT_RRR_Tm4	absexp			{
			if ($2 < -8 || $2 > 7)
				serror("rotw immediate out of range (-8..7)");
			$$ = encodeRRR($1, 0, 0, $2 & 0xf);
		}
	| FORMAT_RRI8_SI	BREG ',' rel8		{ $$ = encodeRRR($1, 0, $2, 0) | ($4 << 16); }		/* bf/bt */
	| FORMAT_RRI8_SI	REG ',' rel8		{ $$ = encodeRRR($1, 0, $2, 0) | ($4 << 16); }		/* loopgtz/loopnez */
	| FORMAT_RRR_MS		REG ',' REG		{ $$ = encodeRRR($1, 0, $4, $2); }			/* lddec/ldinc */
	| FORMAT_RRR_TSI	FREG ',' REG ',' imm8_x4 { $$ = encodeRRR($1, 0, $4, $2) | ($6 << 16); }	/* ssi/ssiu */
	| FORMAT_RRI8_TI	REG ',' imm12		{ $$ = encodeRRR($1, 0, ($4>>8)&0xf, $2) | (($4&0xff)<< 16); }		/* ii_xt_ */
	/* this rule is only used for branches */
	| FORMAT_BRI12_SI	REG ',' expr		{
				int rel = $4.val - (DOTVAL + 4);
				if (pass == PASS_3 && (rel < -2048 || rel > 2047))
					serror("12-bit branch target out of range");
				$$ = encodeRRR($1, rel & 0xf, $2, 0) | (((rel >> 4) & 0xff) << 16);
			 }	/* iixs__ */

	/* this rule is only used by slli */
	| FORMAT_RRR_RSI5	REG ',' REG ',' imm5_p	{ $$ = encodeRRR($1, $2, $4, $6&0xf) | (($6&0x10) << 16); }	/* i_rsi_ */

	/* this rule is only used by srli */
	| FORMAT_RRR_RTI4	REG ',' REG ',' imm4	{ $$ = encodeRRR($1, $2, $6, $4); }			/* __rot_ */

	/* this rule is only used for srai */
	| FORMAT_RRR_RTI5	REG ',' REG ',' imm5	{ $$ = encodeRRR($1, $2, $6&0xf, $4) | (($6&0x10) << 16); }	/* i_rit_ */

	/* this rule is only used for l32r */
	| FORMAT_RII6_TI	REG ',' expr		{
			int rel;
			if (use_litbase) {
				item_t *ip = item_search_sym(".litbase");
				rel = ($4.val - ip->i_valu) >> 2;
			} else {
				rel = ($4.val - ((DOTVAL + 3) & ~3)) >> 2;
			}
			$$ = encodeRRR($1, 0, 0, $2) | ((rel&0x00ff) << 8) | ((rel&0xff00) << 8);
		 }	/* iiiit_ */
		
	| FORMAT_RRR_SI		REG ',' rel8		{ $$ = encodeRRR($1, 0, $2, 0) | (($4 & 0xff) << 16); }	/* ii_s__ */
	| FORMAT_RRI8_TSIx2	REG ',' REG ',' imm8_x2	{ $$ = encodeRRR($1, 0, $4, $2) | (($6 & 0xff) << 16); }	/* ii_st_ */

	| FORMAT_RRI8_TSIx4	REG ',' REG ',' imm8_x4	{ $$ = encodeRRR($1, 0, $4, $2) | (($6 & 0xff) << 16); }	/* ii2xt2 */
	| FORMAT_RRI8_TSI	REG ',' REG ',' imm8	{ $$ = encodeRRR($1, 0, $4, $2) | (($6 & 0xff) << 16); }	/* ii_st_ */
	| FORMAT_RRI8_TSIU	REG ',' REG ',' uimm8	{ $$ = encodeRRR($1, 0, $4, $2) | (($6 & 0xff) << 16); }	/* ii_st_ */
	| FORMAT_BRI8_RSI	REG ',' b4const ',' rel8	{ $$ = encodeRRR($1, $4, $2, 0) | ($6 << 16); }	/* iirs__ */
	| FORMAT_BRI8_RSIU	REG ',' b4constu ',' rel8	{ $$ = encodeRRR($1, $4, $2, 0) | ($6 << 16); }	/* iirs__ */

	| FORMAT_RRI8_STI	REG ',' REG ',' rel8	{ $$ = encodeRRR($1, 0, $2, $4) | ($6 << 16); }		/* ii_st_ */
	| FORMAT_RRR_STmm	REG ',' REG ',' imm5 ',' imm_4p1	{ $$ = encodeRRR($1, $2, $6&0xf, $4) | (($6&0x10)<<12) | ($8<<20); }	/* o_rst_ */

	| FORMAT_RRI8_ST5I	REG ',' imm5 ',' rel8	{ $$ = encodeRRR($1, $4>>4, $2, $4&0xf) | ($6 << 16); }	/* ii(E,F)st7 */

	| FORMAT_BRI12		REG ',' imm12_x8	{ $$ = encodeRRR($1, $4&0xf, $2, 0) | ((($4 >> 4) & 0xff) << 16); }	/* iixs__ */
	| FORMAT_RRI8_TSIx256	REG ',' REG ',' imm8_x256	{ $$ = encodeRRR($1, 0, $4, $2) | ($6 << 16); }	/* ii_st_ */
	| CALLXOP		REG			{ $$ = encodeRRR($1, 0, $2, 0);	}			/* ___s__ */
	| RET						{ $$ = $1; }

	| CALLOP		expr			{
#ifdef OBJECT_FORMAT
		if (obj_is_active() && relo_needed($2.typ, 0x10000 | RELO4 | RELPC)) {
			newrelo_addend($2.typ, 0x10000 | RELO4 | RELPC, (int64_t)$2.val);
			$$ = $1;
		} else
#endif
		{
			long rel = $2.val - ((DOTVAL & ~3L) + 4);
			if (pass == PASS_3 && (($2.val & 3) != 0 || rel < -(1L << 19) || rel >= (1L << 19)))
				serror("call target out of range or misaligned");
			$$ = $1 | (int)(((rel >> 2) & 0x3ffff) << 6);
		}
							}

	| JUMPOP		expr			{
#ifdef OBJECT_FORMAT
		if (obj_is_active() && relo_needed($2.typ, 0x10000 | RELO4 | RELPC)) {
			newrelo_addend($2.typ, 0x10000 | RELO4 | RELPC, (int64_t)$2.val);
			$$ = $1;
		} else
#endif
		{
			long rel = $2.val - (DOTVAL + 4);
			if (pass == PASS_3 && (rel < -(1L << 17) || rel >= (1L << 17)))
				serror("jump target out of range");
			$$ = $1 | (int)((rel & 0x3ffff) << 6);
			newrelo($2.typ, RELO4 | RELPC);
		}
							}	/* iiii__ */
	;

imm4	: expr				{ $$ = $1.val; if (!FIT($$,4)) serror("invalid 4-bit value"); }
	;

imm_4n1 : expr				{ int imm = $1.val;  if (imm < -1 || imm > 15 || imm == 0) serror("bad immediate value"); $$ = (imm > 0 ? imm : 0); }
	;

imm_4p1 : absexp			{ $$ = $1-1; if (!FIT($$,4)) serror("mask too large"); }
	;

b4const: absexp				{ $$ = b4const($1); }
	;

b4constu: absexp			{ $$ = b4constu($1); }
	;

imm5	: absexp			{ $$ = $1; if (!FIT($$,5)) serror("immediate too large"); };
	;

imm5_p	: absexp			{ $$ = 32 - $1; if (!FIT($$,5) || $$ == 0) serror("too large for 5-bit immediate"); };
	;


imm7_m32: expr				{ $$ = $1.val; if ($$ > 95 || $$ < -32) serror("out of range for constant"); }
	;

imm8	: expr				{ $$ = $1.val; if (pass == PASS_3 && ($$ < -128 || $$ > 127)) serror("8-bit signed immediate out of range"); }
	;

uimm8	: expr				{ $$ = $1.val; if (pass == PASS_3 && ($$ < 0 || $$ > 255)) serror("8-bit unsigned immediate out of range"); }
	;

imm8_x2	: absexp			{ if ($1 & 1) serror("offset must be 2-byte aligned"); $$ = $1 / 2; if ($$ < 0 || $$ > 255) serror("offset out of range (0..510)"); }
	;

imm8_x4	: absexp			{ if ($1 & 3) serror("offset must be 4-byte aligned"); $$ = $1 / 4; if (!FIT($$,8)) serror("too large for 8-bit immediate"); }
	;

imm8_x256 : absexp			{ if (($1 & 0xff) != 0 || $1 < -32768 || $1 > 32512) serror("addmi immediate out of range"); $$ = ($1 >> 8) & 0xff; }
	;

imm12	: expr				{ if (pass == PASS_3 && ($1.val < -2048 || $1.val > 2047)) serror("12-bit immediate out of range"); $$ = $1.val & 0xfff; }
	;

imm12_x8: absexp			{ if (($1 & 7) != 0 || $1 < 0 || $1 > 32760) serror("entry frame size out of range"); $$ = $1 / 8; }
	;

rel6	: expr				{
						$$ = $1.val - (DOTVAL + 4);
						if (pass == PASS_3 && ($$ < 0 || $$ > 63))
							serror("narrow branch target out of range (0..63)");
					}
	;

rel8	: expr				{
						$$ = $1.val - (DOTVAL + 4);
						if (pass == PASS_2 && !FIT($$, 8)) {
							serror("branch target out of range");
						}
					}
	;

sectname: STRING			{
						char *p = stringbuf;
						while (*p && *p != ' ')
							p++;
						if (*p)
							*p = '\0';
						$$ = find_sect_sym(stringbuf);
					}
	;
