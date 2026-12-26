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

/*
 * delay inclusion of machine dependent stuff
 */

#define	_include	#include

%{

#include "machdef.h"

#if defined(ELF) || defined(MACHO)
#define OBJECT_FORMAT
#endif

_include <assert.h>
_include <stdio.h>
_include <string.h>

_include "as.h"
_include "error.h"
_include "obj.h"

static item_t	*last_it;

%}

/* ========== Machine independent Yacc definitions ========== */

%union {
	word_t y_word;
	VALUE_T y_valu;
	expr_t y_expr;
	item_t *y_item;
};

%token END
%token STRING
%token <y_item> IDENT
%token <y_item> FBSYM
%token <y_valu> CODE1
%token <y_valu> CODE2
%token <y_valu> CODE4
%token NUMBER0		/* keep NUMBER[0-4] in this order */
%token NUMBER1
%token NUMBER2
%token NUMBER3
%token NUMBER4
%token <y_valu> NUMBER8
%token NUMBERF
%token DOT
%token PSEUDOOP_EXTERN
%token PSEUDOOP_WEAK
%token <y_word> PSEUDOOP_DATA
%token PSEUDOOP_DATA8
#ifdef USE_FLOAT
%token <y_word> PSEUDOOP_DATAF
#endif
%token <y_word> PSEUDOOP_ASCII
%token PSEUDOOP_MODULE
%token PSEUDOOP_SECTION
%token <y_word> PSEUDOOP_STDSECT
%token PSEUDOOP_AREA
%token PSEUDOOP_CA65_SEG
%token PSEUDOOP_PROC
%token PSEUDOOP_ENDPROC
%token PSEUDOOP_RES
%token PSEUDOOP_END
%token PSEUDOOP_RADIX
%token <y_word> PSEUDOOP_GLOBAL
%token PSEUDOOP_TYPE
%token PSEUDOOP_SIZE
%token PSEUDOOP_IDENT
%token PSEUDOOP_COMMON
%token PSEUDOOP_BASE
%token PSEUDOOP_ORG
%token PSEUDOOP_EQU
%token PSEUDOOP_MESSAGE
%token <y_word> PSEUDOOP_ALIGN
%token PSEUDOOP_ASSERT
%token <y_word> PSEUDOOP_ZERO
%token <y_word> PSEUDOOP_FILL
%token PSEUDOOP_SPACE
%token PSEUDOOP_SEEK
%token PSEUDOOP_CFI_IGNORE
%token PSEUDOOP_FILE
%token <y_word> PSEUDOOP_LINE
%token <y_word> PSEUDOOP_LIST
%token <y_word> ELF_SHTYPE
%token <y_word> ELF_SYMTYPE
%token <y_word> PLT

%left OP_OO
%left OP_AA
%left '|'
%left '^'
%left '&'
%left OP_EQ OP_NE
%left '<' '>' OP_LE OP_GE
%left OP_LL OP_RR
%left '+' '-'
%left '*' '/' '%'
%nonassoc '~'

%type <y_valu> absexp optabs optsize
#ifdef COMPAT_ELF
%type <y_valu> optelfshtype
#endif
%type <y_expr> expr sexpr
%type <y_item> id_fb sectident

/* ========== Machine dependent Yacc definitions ========== */

#include	"tokens.inc"

%%

/* ========== Machine independent rules ========== */

#ifdef LISTING
#define	LISTLINE(n)	if (listflag) listline(n); else if (listtemp) { listflag = listtemp; listeoln = 1; }
#else
#define	LISTLINE(n)	/* empty */
#endif /* LISTING */

#define	RELODONE	/* { assert(relonami == RELO_UNDEF); } while (0) */

program	: /* empty */
	| program END				{ YYACCEPT; }
	| program IDENT ':'			{ newident($2, DOTSCT); newlabel($2); RELODONE; }
	| program NUMBER8 ':'			{ if ($2 < 0 || $2 > 9) { serror("bad f/b label"); $2 = 0; } newlabel(fb_shift((int)$2)); RELODONE; }
	| program CODE1				{ emit1((int)$2); LISTLINE(0); }
	| program CODE2				{ emit2((int)$2); LISTLINE(0); }
	| program CODE4				{ emit4((long)$2); LISTLINE(0); }
	| program operation ';'
	| program operation '\n'		{ lineno++; LISTLINE(1); RELODONE; }
	| program '#' NUMBER8 STRING '\n'	{ lineno = $3; modulename = remember(stringbuf); LISTLINE(1); RELODONE; }
	| program error '\n'			{ serror("syntax error"); yyerrok; lineno++; LISTLINE(1); RELODONE; }
	;
#undef LISTLINE
#undef RELODONE

operation: /* empty */
#ifdef LISTING
	| PSEUDOOP_LIST				{ if ($1) listtemp = listmode; else if ((dflag & 01000) == 0) listtemp = 0; }
#endif
	| PSEUDOOP_MESSAGE STRING		{ puts(stringbuf); }
	| PSEUDOOP_SECTION sectident		{ newsect($2, 0, NULL); }
#ifdef COMPAT_GAS
	| PSEUDOOP_STDSECT			{
							static const char *const stdsects[] = {
								".text", ".data", ".bss", ".rodata"
							};
							switch_named_sect(stdsects[$1], 0, NULL);
						}
	| PSEUDOOP_SECTION PSEUDOOP_STDSECT	{
							static const char *const stdsects[] = {
								".text", ".data", ".bss", ".rodata"
							};
							switch_named_sect(stdsects[$2], 0, NULL);
						}
#ifdef COMPAT_ELF
	| PSEUDOOP_SECTION PSEUDOOP_STDSECT ',' STRING optelfshtype {
							static const char *const stdsects[] = {
								".text", ".data", ".bss", ".rodata"
							};
							switch_named_sect(stdsects[$2], $<y_word>5, stringbuf);
						}
#endif
#endif
#ifdef COMPAT_SDCC
	| PSEUDOOP_MODULE IDENT			{
							if ((sflag & SYM_LIN) && PASS_SYMB)
								newsymb($2->i_name, (S_ABS | S_FILE), (ADDR_T)DOTVAL);
							if (($2->i_type & S_SCTMASK) == S_UND) {
								$2->i_type = S_ABS;
								unresolved--;
							}
						}
	| PSEUDOOP_AREA IDENT sdcc_optflags	{ newsect($2, 0, NULL); }
#endif
#ifdef COMPAT_CA65
	| PSEUDOOP_CA65_SEG STRING		{ switch_named_sect(stringbuf, 0, NULL); }
	| PSEUDOOP_PROC IDENT			{ newident($2, DOTSCT); newlabel($2); }
	| PSEUDOOP_ENDPROC			{ }
	| PSEUDOOP_RES absexp			{ int i; for (i = 0; i < $2; i++) emitx(0, 1); }
	| PSEUDOOP_RES absexp ',' absexp	{ int i; for (i = 0; i < $2; i++) emitx($4, 1); }
#endif
#ifdef COMPAT_ELF
	| PSEUDOOP_SECTION sectident ',' STRING optelfshtype	{ newsect($2, $<y_word>5, stringbuf); }
	| PSEUDOOP_SECTION sectident ',' STRING ',' ELF_SHTYPE ',' absexp
		{
			newsect($2, $<y_word>6, stringbuf);
			sect[DOTSCT].s_entsize = (long)$8;
		}
#endif
	| PSEUDOOP_END				{ }
	| PSEUDOOP_RADIX NUMBER8		{ extern int default_radix; default_radix = $2; }
	| PSEUDOOP_GLOBAL IDENT			{ if ($1) $2->i_type |= S_EXTERN; else $2->i_type &= ~S_EXTERN; }
	| PSEUDOOP_WEAK IDENT			{ $2->i_type |= S_WEAK | S_EXTERN; }
	| PSEUDOOP_SIZE IDENT ',' expr		{
#ifdef OBJECT_FORMAT
							if (pass == PASS_3 && obj_is_active())
								obj_set_sym_size($2->i_name, $4.val);
#endif
						}
#ifdef COMPAT_ELF
	| PSEUDOOP_TYPE IDENT ',' ELF_SYMTYPE	{ if (PASS_SYMB) $2->i_type |= $4; }
#endif
	| PSEUDOOP_IDENT STRING			{ }
	| PSEUDOOP_COMMON IDENT ',' absexp optsize 	{ newcomm($2, $4, $5); }
	| PSEUDOOP_BASE absexp			{ if (pass == PASS_1) newbase($2); }
	| PSEUDOOP_ORG absexp			{
							if (DOTSCT == S_UND)
								nosect();
							if (pass == PASS_2 && $2 < DOTVAL)
								serror("cannot move location counter backwards");
#if 0
							/* 'base' specifies the memory address for output address 0 in the section */
							/* it's used to specify the memory location for ROMs */
							/* we don't want to overide base in .org directive */
							if ((sect[DOTSCT].s_flag & BASED) == 0) {
								newbase($2);
							} else
#endif
							{
								if (pass == PASS_1)
									sect[DOTSCT].s_flag |= SOUGHT;
#ifdef OBJECT_FORMAT
								if (obj_is_active() && $2 > DOTVAL)
									sect[DOTSCT].s_zero += $2 - DOTVAL;
#endif
								DOTVAL = $2;
							}
#ifdef THREE_PASS
							sect[DOTSCT].s_gain = 0;
#endif
						}
#if 0
	| PSEUDOOP_LINE optabs			{
							if ((sflag & SYM_LIN) && PASS_SYMB) {
								if ($2)
									hllino = (short)$2;
								else
									hllino++;
								/* XXXGJM: these go in the dwarf section, not the symtab, like in coff file */
								newsymb((char *)0, (DOTSCT | S_LIN), (ADDR_T)DOTVAL);
							}
						}
#endif
	| PSEUDOOP_FILE STRING			{ if ((sflag & SYM_LIN) && PASS_SYMB) newsymb(remember(stringbuf), (S_ABS | S_FILE), (ADDR_T)DOTVAL); }
	| IDENT '=' expr
						{
#ifdef LISTING
							if (listflag & 1)
								listcolm += printx(VALWIDTH, $3.val);
#endif
							newequate($1, $3.typ);
							store($1, $3.val);
						}
	| PSEUDOOP_EQU IDENT '=' expr
						{
#ifdef LISTING
							if (listflag & 1)
								listcolm += printx(VALWIDTH, $4.val);
#endif
							newequate($2, $4.typ);
							store($2, $4.val);
						}
	| PSEUDOOP_EQU IDENT ',' expr
						{
#ifdef LISTING
							if (listflag & 1)
								listcolm += printx(VALWIDTH, $4.val);
#endif
							newequate($2, $4.typ);
							store($2, $4.val);
						}
	| PSEUDOOP_EXTERN externlist
	| PSEUDOOP_ALIGN optabs
						{
							if ($1)
								align($2, 0, 0);
							else
								align(1<<$2, 0, 0);
						}
	| PSEUDOOP_ALIGN absexp ',' optabs optsize
						{
							if ($1)
								align($2, $4, $5);
							else
								align(1<<$2, $4, $5);
						}
	| PSEUDOOP_SPACE absexp
						{
							if (DOTSCT == S_UND)
								nosect();
							DOTVAL += $2;
							sect[DOTSCT].s_zero += $2;
						}
	| PSEUDOOP_SEEK absexp
						{
							if (DOTSCT == S_UND)
								nosect();
							if (pass == PASS_2 && $2 < DOTVAL)
								serror("cannot move location counter backwards");
							if (pass == PASS_1)
								sect[DOTSCT].s_flag |= SOUGHT;
							sect[DOTSCT].s_zero += $2 - DOTVAL;
							DOTVAL = $2;
						}
	| PSEUDOOP_DATA datalist
	| PSEUDOOP_DATA8 data8list
#ifdef USE_FLOAT
	| PSEUDOOP_DATAF dataflist
#endif
	| PSEUDOOP_ZERO absexp			{ int i; for (i = 0; i < $2; i++) emitx(0x00,$1); }
	| PSEUDOOP_FILL absexp ',' absexp	{ int i; for (i = 0; i < $2; i++) emitx($4,$1); }
	| PSEUDOOP_FILL absexp ',' absexp ',' absexp	{ int i; for (i = 0; i < $2; i++) emitx($6,$4); }
	| PSEUDOOP_ASCII STRING			{ emitstr($1); }
	| PSEUDOOP_CFI_IGNORE optabs		{ }
	| PSEUDOOP_CFI_IGNORE absexp ',' absexp { }
	;

externlist
	: IDENT					{ $1->i_type |= S_EXTERN; }
	| externlist ',' IDENT			{ $3->i_type |= S_EXTERN; }
	;

sectident
	: IDENT					{ $$ = $1; }
	| sectident '-' IDENT			{
							char buf[NAMEMAX];
							snprintf(buf, sizeof(buf), "%s-%s", $1->i_name, $3->i_name);
							ignore_ident($1);
							ignore_ident($3);
							$$ = find_sect_sym(buf);
						}
	;

#ifdef COMPAT_SDCC
sdcc_optflags
	: /* empty */
	| '(' sdcc_flags ')'			{ }
	;

sdcc_flags
	: IDENT					{
							if (($1->i_type & S_SCTMASK) == S_UND) {
								$1->i_type = S_ABS;
								unresolved--;
							}
						}
	| sdcc_flags ',' IDENT			{
							if (($3->i_type & S_SCTMASK) == S_UND) {
								$3->i_type = S_ABS;
								unresolved--;
							}
						}
	;
#endif

datalist: expr					{ emit_reloc_val($1, (int)$<y_word>0 | MACHREL_BWR, (int)$<y_word>0, 0); }
	| datalist ',' expr			{ emit_reloc_val($3, (int)$<y_word>0 | MACHREL_BWR, (int)$<y_word>0, 0); }
	| STRING				{ int i; for (i = 0; i < stringlen; i++) emit1(stringbuf[i]); }
	| datalist ',' STRING			{ int i; for (i = 0; i < stringlen; i++) emit1(stringbuf[i]); }
	;

data8list
	: expr					{ emit_reloc_val($1, RELO8 | MACHREL_BWR, QUADSIZE, 0); }
	| data8list ',' expr			{ emit_reloc_val($3, RELO8 | MACHREL_BWR, QUADSIZE, 0); }
	;

#ifdef USE_FLOAT
numberf
	: NUMBERF				{ emitf((int)$<y_word>-1, 0); }
	| '-' NUMBERF				{ emitf((int)$<y_word>-1, 1); }
	;

dataflist
	: numberf
	| dataflist ',' numberf
	;
#endif

expr	: error					{ serror("expr syntax err"); $$.val = 0; $$.typ = S_UND; }
	| sexpr					{ $$ = $1; }
	| '(' expr ')'				{ $$ = $2; }
	;

sexpr	: NUMBER8				{ $$.val = $1; $$.typ = S_ABS; }
	| id_fb					{ $1->i_type |= S_USED; $$.val = load($1); last_it = $1; $$.typ = $1->i_type & S_SCTMASK; }
	| expr OP_OO expr			{ $$.val = ($1.val || $3.val); $$.typ = combine($1.typ, $3.typ, 0); }
	| expr OP_AA expr			{ $$.val = ($1.val && $3.val); $$.typ = combine($1.typ, $3.typ, 0); }
	| expr '|' expr				{ $$.val = ($1.val | $3.val); $$.typ = combine($1.typ, $3.typ, 0); }
	| expr '^' expr				{ $$.val = ($1.val ^ $3.val); $$.typ = combine($1.typ, $3.typ, 0); }
	| expr '&' expr				{ $$.val = ($1.val & $3.val); $$.typ = combine($1.typ, $3.typ, '&'); }
	| expr OP_EQ expr			{ $$.val = ($1.val == $3.val); $$.typ = combine($1.typ, $3.typ, '>'); }
	| expr OP_NE expr			{ $$.val = ($1.val != $3.val); $$.typ = combine($1.typ, $3.typ, '>'); }
	| expr '<' expr				{ $$.val = ($1.val < $3.val); $$.typ = combine($1.typ, $3.typ, '>'); }
	| expr '>' expr				{ $$.val = ($1.val > $3.val); $$.typ = combine($1.typ, $3.typ, '>'); }
	| expr OP_LE expr			{ $$.val = ($1.val <= $3.val); $$.typ = combine($1.typ, $3.typ, '>'); }
	| expr OP_GE expr			{ $$.val = ($1.val >= $3.val); $$.typ = combine($1.typ, $3.typ, '>'); }
	| expr OP_RR expr			{ $$.val = ($1.val >> $3.val); $$.typ = combine($1.typ, $3.typ, '/'); }
	| expr OP_LL expr			{ $$.val = ($1.val << $3.val); $$.typ = combine($1.typ, $3.typ, '*'); }
	| expr '+' expr				{ $$.val = ($1.val + $3.val); $$.typ = combine($1.typ, $3.typ, '+'); }
	| expr '-' expr				{ $$.val = ($1.val - $3.val); $$.typ = combine($1.typ, $3.typ, '-'); }
	| expr '*' expr				{ $$.val = ($1.val * $3.val); $$.typ = combine($1.typ, $3.typ, '*'); }
	| expr '/' expr				{ if ($3.val == 0) { if (pass == PASS_3) serror("divide by zero"); $$.val = 0; } else $$.val = ($1.val / $3.val); $$.typ = combine($1.typ, $3.typ, '/'); }
	| expr '%' expr				{ if ($3.val == 0) { if (pass == PASS_3) serror("divide by zero"); $$.val = 0; } else $$.val = ($1.val % $3.val); $$.typ = combine($1.typ, $3.typ, '/'); }
	| '+' expr %prec '*'			{ $$.val = $2.val; $$.typ = combine(S_ABS, $2.typ, 0); }
	| '-' expr %prec '*'			{ $$.val = -$2.val; $$.typ = combine(S_ABS, $2.typ, 0); }
	| '~' expr				{ $$.val = ~$2.val; $$.typ = combine(S_ABS, $2.typ, 0); }
	| DOT					{ $$.val = DOTVAL; $$.typ = DOTSCT | S_DOT; }
#ifdef ASC_DOT
	| ASC_DOT				{ $$.val = DOTVAL; $$.typ = DOTSCT | S_DOT; }
#endif
	;

id_fb	: IDENT
	| FBSYM
	;

absexp	: expr					{ if (($1.typ & S_SCTMASK) != S_ABS) serror("must be absolute"); $$ = $1.val; }
	;

optabs	: /* empty */				{ $$ = 0; }
	| absexp				{ $$ = $1; }
	;

optsize : /* empty */				{ $$ = 1; }
	| ',' absexp				{ $$ = $2; }
	;

#ifdef COMPAT_ELF
optelfshtype
	: /* empty */				{ $$ = 0; }
	| ',' ELF_SHTYPE     			{ $$ = $2; }
	;
#endif

/* ========== Machine dependent rules ========== */

#include	"grammar.inc"

%%
