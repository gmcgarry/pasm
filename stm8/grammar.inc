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

#define fitb(x)		fitx(x, 8)
#define fitw(x)		fitx(x+32768, 16)

#define check(x)	do { if (deviceid < x) serror("invalid instruction or addressing mode for device"); } while (0)
#define stm8()		check(DEVICE_STM8)
#define st7()		check(DEVICE_ST7)
#define mc6805()	check(DEVICE_MC6805)

expr	: '{' expr '}'		{ $$  = $2; }
	;

bitexp
	: '#' absexp		{ fit((unsigned)$2 <= 7); $$ = $2 & 07; }
	;

operation
	: optlabel instr
	| PSEUDOOP_DEVICE	{ deviceid = $1; }
	| PSEUDOOP_SEGMENT STRING
				{
					item_t *ip = item_search_sym(stringbuf);
					DPRINTF(("looking up identifier \"%s\"\n", stringbuf));
					DPRINTF(("%s ip=%p\n", stringbuf, ip));
					if (ip == 0) {
						ip = item_alloc(S_UND);
						ip->i_name = remember(stringbuf);
						DPRINTF(("adding ident %s %p\n", ip->i_name, ip));
						unresolved++;
						item_insert(ip, H_LOCAL + (hashindex % H_SIZE));
					}
					newsect(ip, 0, NULL);
				}
	;

optlabel
	: /* empty */
	| IDENT					{ newident($1, DOTSCT); newlabel($1); }
	;

instr
	: IMPL					{ if ($1 & 0xff00) emit2($1); else emit1($1); }
	| BRANCH expr				{ expr_t expr = {0,0}; branch($1,$2,expr); }
	| BBRANCH expr ',' bitexp ',' expr	{ branch($1+($4 << 1), $6, $2); }
	| BIT expr ',' bitexp			{
							if (deviceid == DEVICE_STM8) {
								emit2($1 + ($4 << 1));
								newrelo($2.typ, RELO2);
								emit2($2.val);
							} else {
								emit1(($1 & 0xFF) + ($4 << 1));
								newrelo($2.typ, RELO1);
								emit1($2.val);
							}
						}
#if 0
	// cpl, neg, call, clr, dec, inc, rlc, rrc, srl, sll, sra, sla, swap, tnz
	| RMW A							0x43			- not for call/jp			- register
	| RMW expr8						0x33	mem8		- not for call/jp			- direct
	| RMW expr16					0x72 	0x53	ms	ls						- direct
	| RMW '(' X ')'						0x73			(use prefix 0x90 for Y)			- indexed
	| RMW '(' expr8 ',' X ')'				0x63	mem8		(use prefix 0x90 for Y)			- indexed
	| RMW '(' expr16 ',' X ')'			0x72	0x43	ms	ls	(swap prefix 0x72 with 0x90 for Y)	- indexed

	| RMW '(' expr8 ',' SP ')'				0x03	mem8		- not for call/jp/neg			- sp indexed
	| RMW '[' expr8 WIDTH ']'			0x92	0x33	mem8							- indirect
	| RMW '[' expr16 WIDTH ']'			0x72	0x33	ms	ls						- indirect
	| RMW '(' '[' expr8 WIDTH']' ',' X ')'	0x92	0x63	xx							- indirect indexed 
	| RMW '(' '[' expr16 WIDTH ']' ',' X ')'	0x72	0x63	ms	ls						- indirect indexed
	| RMW '(' '[' expr8 WIDTH']' ',' Y ')'	0x91	0x63	xx							- indirect inedexed

	// adc, add, sbc, sub, and, or, xor, bcp, cp, ld
	| RM A ',' '#' expr8					0xa9	xx		- not for reverse direction of LD
	| RM A ',' expr8					0xb9	xx
	| RM A ',' expr16					0xc9	ms	ls
	| RM A ',' '(' X ')'					0xf9			(use prefix 0x90 for Y)
	| RM A ',' '(' expr8 ',' X ')'				0xe9	xx		(use prefix 0x90 for Y)
	| RM A ',' '(' expr16 ',' X ')'				0xd9	ms	ls	(use prefix 0x90 for Y)

	| RM A ',' '(' expr8 ',' SP ')'				0x19	xx
	| RM A ',' '[' expr8 WIDTH ']'				0x92	0xc9	xx
	| RM A ',' '[' expr16 WIDTH ']'				0x72	0xc9	ms	ls
	| RM A ',' '(' '[' expr8 WIDTH ']' ',' X ')'		0x92	0xd9	xx
	| RM A ',' '(' '[' expr16 WIDTH ']' ',' X ')'		0x72	0xd9	ms	ls
	| RM A ',' '(' '[' expr8 WIDTH ']' ',' Y ')'		0x91	0xd9	xx

	| SUB SP ',' '#' expr8					0x52	xx
	| ADD SP ',' '#' expr8					0x5b	xx

	// addw, subw
	| RM X ',' '#' expr16					0x1c	ms	ls
	| RM X ',' expr16				0x72	0xbb	ms	ls
	| RM X ',' '(' expr8 ',' SP ')'			0x72	0xfb	xx
	| RM Y ',' '#' expr16				0x72	0xa9	ms	ls
	| RM Y ',' expr16				0x72	0xb9	ms	ls
	| RM Y ',' '(' expr8 ',' SP ')'			0x72	0xf9	xx
	| RM SP ',' '#' expr8					0x5b	xx

	// ldw/cpw has everything!
	| CPW X ',' immediate					0xa3	ms	ls	(use prefix 0x90 for Y)
	| CPW X ',' direct8					0xb3	xx		(use prefix 0x90 for Y)
	| CPW X ',' direct16					0xc3	ms	ls	(use prefix 0x90 for Y)
	| CPW X ',' '(' Y ')'				0x90	0xf3			(remove prefix 0x90 for X)
	| CPW X ',' '(' expr8 ',' Y ')'			0x90	0xe3	xx		(remove prefix 0x90 for X)
	| CPW X ',' '(' expr16 ',' Y ')'		0x90	0xd3	ms	ls	(remove prefix 0x90 for X)
	| CPW X ',' '(' expr8 ',' SP ')'			0x13	xx		- not present for dst=Y
	| CPW X ',' '[' expr8 WIDTH ']'			0x92	0xc3	xx		(replace 0x92 with 0x91 for Y)
	| CPW X ',' '[' expr16 WIDTH ']'		0x72	0xc3	ms	ls	(replace 0x92 for 0x72 for Y)
	| CPW X ',' '(' '[' expr8 WIDTH ']' ',' Y ')'	0x91	0xd3	xx		(replace 0x91 for 0x92 for Y)
	| CPW Y ',' '(' '[' expr16 WIDTH ']' ',' X ')'	0x72	0xd3	ms	ls

	// div, mul, rlwa, rrwa
	| RM X, A		0x62
	| RM Y, A	0x90	0x62

	// divw, exgw
	| RM X, Y		0x65
	| RM X, Y		0x51

	// exg
	| RM A, XL		0x41
	| RM A, YL		0x61
	| RM A, expr16		0x31	ms	ls

	// relative jumps
	| JRxx expr		0x20	mem8

#endif

	| JUMP op1			{ emit_jump($1, &op_1); }
	| FARJUMP op1			{ emit_farjump($1, &op_1); }
	| TWOREG op1 ',' op2		{ emit_tworeg($1, &op_1, &op_2); }
	| LDF op1 ',' op2		{ emit_ldf(&op_1, &op_2); }
	| MOV op1 ',' op2		{ emit_mov(&op_1, &op_2); }
	| LDW op1 ',' op2		{ emit_ldw($1, &op_1, &op_2); }
	| CPW op1 ',' op2		{ emit_cpw($1, &op_1, &op_2); }
	| RMW op1			{ emit_rmw($1, &op_1); }
	| RM op1 ',' op2		{ emit_rm($1, &op_1, &op_2); }
	| PUSH op1			{ emit_push(&op_1); }
	| POP op1			{ emit_pop(&op_1); }

	// clrw, cplw, decw, incw, negw, pushw, popw, rlcw, rrcw, sllw, srlw, swapw, tnzw
	| OPW reg16			{ if ($2 == Y) emit1(0x90); emit1($1); }
	;

op1
	: operand			{ op_1 = cur_op; }
	;

op2
	: operand			{ op_2 = cur_op; }
	;

operand
	: '#' expr			{ cur_op.mode = MODE_IMM; cur_op.reg = 0; cur_op.wide = 0; cur_op.has_offset = 0; cur_op.exp = $2; }
	| A				{ cur_op.mode = MODE_REG; cur_op.reg = A; cur_op.wide = 0; cur_op.has_offset = 0; }
	| X				{ cur_op.mode = MODE_REG; cur_op.reg = X; cur_op.wide = 0; cur_op.has_offset = 0; }
	| Y				{ cur_op.mode = MODE_REG; cur_op.reg = Y; cur_op.wide = 0; cur_op.has_offset = 0; }
	| XH				{ cur_op.mode = MODE_REG; cur_op.reg = XH; cur_op.wide = 0; cur_op.has_offset = 0; }
	| XL				{ cur_op.mode = MODE_REG; cur_op.reg = XL; cur_op.wide = 0; cur_op.has_offset = 0; }
	| YH				{ cur_op.mode = MODE_REG; cur_op.reg = YH; cur_op.wide = 0; cur_op.has_offset = 0; }
	| YL				{ cur_op.mode = MODE_REG; cur_op.reg = YL; cur_op.wide = 0; cur_op.has_offset = 0; }
	| SP				{ cur_op.mode = MODE_REG; cur_op.reg = SP; cur_op.wide = 0; cur_op.has_offset = 0; }
	| CC				{ cur_op.mode = MODE_REG; cur_op.reg = CC; cur_op.wide = 0; cur_op.has_offset = 0; }
	| expr				{ cur_op.mode = MODE_DIRECT; cur_op.reg = 0; cur_op.wide = 0; cur_op.has_offset = 0; cur_op.exp = $1; }
	| '[' expr optw ']'		{ cur_op.mode = MODE_INDIRECT; cur_op.reg = 0; cur_op.wide = $3; cur_op.has_offset = 0; cur_op.exp = $2; }
	| '(' reg16 ')'			{ cur_op.mode = MODE_INDEXED; cur_op.reg = $2; cur_op.wide = 0; cur_op.has_offset = 0; }
	| '(' expr ',' reg16 ')'	{ cur_op.mode = MODE_INDEXED; cur_op.reg = $4; cur_op.wide = 0; cur_op.has_offset = 1; cur_op.exp = $2; }
	| '(' expr ',' SP ')'		{ cur_op.mode = MODE_SP_INDEXED; cur_op.reg = SP; cur_op.wide = 0; cur_op.has_offset = 1; cur_op.exp = $2; }
	| '(' '[' expr optw ']' ',' reg16 ')'
					{ cur_op.mode = MODE_INDIRECT_INDEXED; cur_op.reg = $7; cur_op.wide = $4; cur_op.has_offset = 0; cur_op.exp = $3; }
	;

reg16
	: X		{ $$ = $1; }
	| Y		{ $$ = $1; }
	;

optw
	: /* empty */	{ $$ = 0; }
	| WIDE		{ $$ = 1; }
	;
