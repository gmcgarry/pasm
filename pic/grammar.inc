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

operation
	: label
	| label instr
	| instr
	| PSEUDOOP_DEVICE IDENT			{ setdevice($2->i_name); newident($2, S_ABS); }
	| PSEUDOOP_PIC_ORG absexp		{ DOTVAL = 2 * $2; }
	| PSEUDOOP_CONFIG absexp		{ setconfig($2); }
#ifdef COMPAT_MPASM
	| PSEUDOOP_MAXRAM NUMBER8
	| PSEUDOOP_BADRAM rglist
#endif
	| PSEUDOOP_BANKSEL expr			{ banksel($2.val); }
	| PSEUDOOP_PAGESEL expr			{ pagesel($2.val); }
	| PSEUDOOP_DT dtlist
	;

#ifdef COMPAT_MPASM
rglist:	rglist ',' rg
	| rg
	;

rg	: NUMBER8 '-' NUMBER8
	| NUMBER8
	;
#endif

dtlist: expr					{ emit_dt($1.val); }
	| dtlist ',' expr			{ emit_dt($3.val); }
	| STRING				{ int i; for (i = 0; i < stringlen; i++) emit_dt(stringbuf[i]); }
	| dtlist ',' STRING			{ int i; for (i = 0; i < stringlen; i++) emit_dt(stringbuf[i]); }
	;

label	: IDENT					{ newident($1, DOTSCT); newlabel($1); }
	;

instr	: NOOP					{ emit_noop($1); }
	| BYTEOP f optdir			{ emit_byteop($1, $2, $3); }
	| ONEOP f				{ emit_oneop($1, $2); }
	| BITOP f ',' b				{ emit_bitop($1, $2, $4); }
	| LITOP k8				{ emit_litop($1, $2); }
	| JMPOP expr				{ emit_jmpop($1, $2); }
	| TRIS k3				{ emit_tris($2); }
	;

optdir	: /* empty */				{ $$ = 1; if (pass == PASS_1) warning("using default destination of 1 (file)"); }
	| ',' d					{ $$ = $2; }
	;

d	: expr					{ $$ = $1.val ? 1 : 0; }
	| D					{ $$ = $1; }
	;

b	: expr					{ $$ = $1.val & 0x07; }
	;

f	: expr					{ $$ = $1.val; }
	| PSEUDOOP_BANKMASK '(' expr ')'	{ $$ = $3.val; }
	;

k8	: expr					{ int v = $1.val; if ($1.typ != S_ABS) v >>= 1; $$ = v; fit(fitx($$,8)||fitx($$+128,8)); }
	| SHIFTFUNC expr			{ int v = $2.val; if ($2.typ != S_ABS) v >>= 1; $$ = (v >> $1) & 0xff; fit(fitx($$,8)||fitx($$+128,8)); }
	;

k3	: absexp				{ $$ = $1; fit(fitx($1,3)); }
	;

expr	: '$' expr %prec '~'			{ $$.typ = S_ABS; $$.val = $2.val; }
	;
