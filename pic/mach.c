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

#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <strings.h> /* strcasecmp(), strncasecmp() */

#include "as.h"
#include "error.h"
#include "y.tab.h"

static item_t cseg = { 0, S_UND, 0, ".cseg" };

int pic_isa = PIC14;
static int pic_nbanks = 4;
static int config_addr = 0x2007;	/* word address */
static int config_word = 0x3fff;

static const struct {
	const char *name;
	int isa;
	int nbanks;
	int config_address;
	int default_config;
} devices[] = {
	/* PIC12 (12-bit baseline) */
	{ "p10f200", PIC12, 1, 0x0FFF, 0x0FFF },
	{ "p10f202", PIC12, 1, 0x0FFF, 0x0FFF },
	{ "p10f206", PIC12, 1, 0x0FFF, 0x0FFF },
	{ "p12f508", PIC12, 2, 0x0FFF, 0x0FFF },
	{ "p12f509", PIC12, 4, 0x0FFF, 0x0FFF },
	{ "p16f54",  PIC12, 1, 0x0FFF, 0x0FFF },
	{ "p16f57",  PIC12, 4, 0x0FFF, 0x0FFF },

	/* PIC14 (14-bit midrange) */
	{ "p16f84",   PIC14, 2, 0x2007, 0x3FFF },
	{ "p16f84a",  PIC14, 2, 0x2007, 0x3FFF },
	{ "p16f627",  PIC14, 4, 0x2007, 0x3FFF },
	{ "p16f628",  PIC14, 4, 0x2007, 0x3FFF },
	{ "p16f628a", PIC14, 4, 0x2007, 0x3FFF },
	{ "p16f630",  PIC14, 2, 0x2007, 0x3FFF },
	{ "p16f676",  PIC14, 2, 0x2007, 0x3FFF },
	{ "p16f887",  PIC14, 4, 0x2007, 0x3FFF },
	{ "p16f887a", PIC14, 4, 0x2007, 0x3FFF },
};

/* { PIC14 opcode, PIC12 opcode }; -1 = unsupported on that ISA */
static const int pic_opcodes[OP_COUNT][2] = {
	/* byte-oriented */
	[OP_ADDWF]  = { 0x0700, 0x01C0 },
	[OP_ANDWF]  = { 0x0500, 0x0140 },
	[OP_COMF]   = { 0x0900, 0x0240 },
	[OP_DECF]   = { 0x0300, 0x00C0 },
	[OP_DECFSZ] = { 0x0B00, 0x02C0 },
	[OP_INCF]   = { 0x0A00, 0x0280 },
	[OP_INCFSZ] = { 0x0F00, 0x03C0 },
	[OP_IORWF]  = { 0x0400, 0x0100 },
	[OP_MOVF]   = { 0x0800, 0x0200 },
	[OP_RLF]    = { 0x0D00, 0x0340 },
	[OP_RRF]    = { 0x0C00, 0x0300 },
	[OP_SUBWF]  = { 0x0200, 0x0080 },
	[OP_SWAPF]  = { 0x0E00, 0x0380 },
	[OP_XORWF]  = { 0x0600, 0x0180 },
	[OP_ADDWFC] = { 0x3D00, -1 },
	[OP_ASRF]   = { 0x3700, -1 },
	[OP_LSLF]   = { 0x3500, -1 },
	[OP_LSRF]   = { 0x3600, -1 },
	[OP_SUBWFB] = { 0x3B00, -1 },

	/* single-operand */
	[OP_CLRF]   = { 0x0180, 0x0060 },
	[OP_MOVWF]  = { 0x0080, 0x0020 },

	/* bit-oriented */
	[OP_BCF]    = { 0x1000, 0x0400 },
	[OP_BSF]    = { 0x1400, 0x0500 },
	[OP_BTFSC]  = { 0x1800, 0x0600 },
	[OP_BTFSS]  = { 0x1C00, 0x0700 },

	/* literal */
	[OP_ADDLW]  = { 0x3E00, -1 },
	[OP_ANDLW]  = { 0x3900, 0x0E00 },
	[OP_IORLW]  = { 0x3800, 0x0D00 },
	[OP_MOVLW]  = { 0x3000, 0x0C00 },
	[OP_RETLW]  = { 0x3400, 0x0800 },
	[OP_SUBLW]  = { 0x3C00, -1 },
	[OP_XORLW]  = { 0x3A00, 0x0F00 },

	/* control */
	[OP_CLRWDT] = { 0x0064, 0x0004 },
	[OP_RETFIE] = { 0x0009, -1 },
	[OP_RETURN] = { 0x0008, -1 },
	[OP_SLEEP]  = { 0x0063, 0x0003 },
	[OP_NOP]    = { 0x0000, 0x0000 },
	[OP_CLRW]   = { 0x0100, 0x0040 },
	[OP_OPTION] = { 0x0062, 0x0002 },
	[OP_BRW]    = { 0x000B, -1 },
	[OP_CALLW]  = { 0x000A, -1 },
	[OP_RESET]  = { 0x0001, -1 },

	/* jump/call */
	[OP_CALL]   = { 0x2000, 0x0900 },
	[OP_GOTO]   = { 0x2800, 0x0A00 },

	/* tris */
	[OP_TRIS]   = { 0x0060, 0x0000 },
};

#ifndef __TABLE_SIZE
#define __TABLE_SIZE(x)	(sizeof(x)/sizeof((x)[0]))
#endif

static int
pic_filebits(void)
{
	return (pic_isa == PIC12) ? 5 : 7;
}

static int
pic_filemask(void)
{
	return (1 << pic_filebits()) - 1;
}

static int
lookup_opcode(int op)
{
	int col = (pic_isa == PIC12) ? 1 : 0;
	int opc;

	assert(op >= 0 && op < OP_COUNT);
	opc = pic_opcodes[op][col];
	if (opc < 0) {
		serror("instruction not supported on %s",
		       pic_isa == PIC12 ? "PIC12" : "PIC14");
		return 0;
	}
	return opc;
}

void
setdevice(const char *name)
{
	int i;

	for (i = 0; i < (int)__TABLE_SIZE(devices); i++) {
		if (strcasecmp(name, devices[i].name) == 0) {
			pic_isa = devices[i].isa;
			pic_nbanks = devices[i].nbanks;
			config_addr = devices[i].config_address;
			config_word = devices[i].default_config;
			return;
		}
	}
	fatal("unrecognised device \"%s\"", name);
}

void
setconfig(int word)
{
	config_word = word;
	printf("config => 0x%04x\n", config_word);
}

void
banksel(int regno)
{
	if (pic_isa == PIC12) {
		/* Baseline PIC12 bank selection via FSR<5> and FSR<6> (FSR = 0x04) */
		if (regno & 0x20)
			emit2(0x05A4);	/* bsf FSR, 5 */
		else
			emit2(0x04A4);	/* bcf FSR, 5 */

		if (regno & 0x40)
			emit2(0x05C4);	/* bsf FSR, 6 */
		else
			emit2(0x04C4);	/* bcf FSR, 6 */
		return;
	}

	/* Midrange PIC14 bank selection: RP0 = STATUS<5>, RP1 = STATUS<6> */
	if (regno & 0x080)
		emit2(0x1683);	/* bsf STATUS, 5: 01 01 101 0000011 */
	else
		emit2(0x1283);	/* bcf STATUS, 5: 01 00 101 0000011 */

	if (pic_nbanks > 2) {
		if (regno & 0x100)
			emit2(0x1703);	/* bsf STATUS, 6: 01 01 110 0000011 */
		else
			emit2(0x1303);	/* bcf STATUS, 6: 01 00 110 0000011 */
	}
}

void
pagesel(int addr)
{
	if (pic_isa == PIC12) {
		/* Baseline PIC12 page selection: PA0 = STATUS<5>, PA1 = STATUS<6> */
		if (addr & 0x200)
			emit2(0x05A3);	/* bsf STATUS, 5 */
		else
			emit2(0x04A3);	/* bcf STATUS, 5 */
		if (addr & 0x400)
			emit2(0x05C3);	/* bsf STATUS, 6 */
		else
			emit2(0x04C3);	/* bcf STATUS, 6 */
		return;
	}

	/* Midrange PIC14 page selection: PCLATH<3> (0x800), PCLATH<4> (0x1000) */
	if (addr & 0x800)
		emit2(0x158A);	/* bsf PCLATH, 3 */
	else
		emit2(0x118A);	/* bcf PCLATH, 3 */
	if (addr & 0x1000)
		emit2(0x160A);	/* bsf PCLATH, 4 */
	else
		emit2(0x120A);	/* bcf PCLATH, 4 */
}

void
emit_noop(int op)
{
	emit2(lookup_opcode(op));
}

void
emit_byteop(int op, int f, int d)
{
	int bits = pic_filebits();
	int mask = pic_filemask();
	emit2(lookup_opcode(op) | ((d ? 1 : 0) << bits) | (f & mask));
}

void
emit_oneop(int op, int f)
{
	emit2(lookup_opcode(op) | (f & pic_filemask()));
}

void
emit_bitop(int op, int f, int b)
{
	int bits = pic_filebits();
	int mask = pic_filemask();
	emit2(lookup_opcode(op) | ((b & 0x07) << bits) | (f & mask));
}

void
emit_litop(int op, int k8)
{
	emit2(lookup_opcode(op) | (k8 & 0xFF));
}

void
emit_jmpop(int op, expr_t exp)
{
	int offbits;
	int off = (int)(((exp.typ & S_SCTMASK) == S_ABS) ? exp.val : (exp.val >> 1));

	if (pic_isa == PIC12)
		offbits = (op == OP_CALL) ? 8 : 9;
	else
		offbits = 11;

	fit(fitx(off, offbits));
	emit2(lookup_opcode(op) | (off & ((1 << offbits) - 1)));
}

void
emit_tris(int k3)
{
	emit2(lookup_opcode(OP_TRIS) | (k3 & 0x07));
}

void
emit_dt(int val)
{
	fit(fitx(val, 8));
	emit2(lookup_opcode(OP_RETLW) | (val & 0xFF));
}

#ifdef MACH_LEX
int
mach_lex(int c)
{
#ifdef COMPAT_MPASM
	if (c == 'b' || c == 'B' || c == 'd' || c == 'D' ||
	    c == 'h' || c == 'H' || c == 'o' || c == 'O') {
		int nc = nextchar();
		if (nc == '\'') {
			int radix = (c == 'b' || c == 'B') ? 2 :
			            (c == 'o' || c == 'O') ? 8 :
			            (c == 'd' || c == 'D') ? 10 : 16;
			VALUE_T v = 0;
			for (;;) {
				int ch = nextchar();
				if (ch == '\'' || ch == '\n' || ch == '\0') {
					if (ch != '\'') {
						peekc = ch;
						serror("non-terminated radix constant");
					}
					break;
				}
				if (isupper(ch))
					ch = tolower(ch);
				if (ch >= '0' && ch <= '9')
					ch -= '0';
				else if (ch >= 'a' && ch <= 'f')
					ch = ch - 'a' + 10;
				else
					ch = radix;
				if ((unsigned)ch >= (unsigned)radix)
					serror("invalid digit in radix %d constant", radix);
				v = v * radix + ch;
			}
			yylval.y_valu = v;
			return NUMBER8;
		}
		peekc = nc;
	}
#endif
	return 0;
}
#endif

void
mflag(const char *flag)
{
	if (strncasecmp(flag, "cpu=", 4) == 0) {
		setdevice(&flag[4]);
	} else if (strncasecmp(flag, "isa=", 4) == 0) {
		if (strcasecmp(&flag[4], "pic12") == 0) {
			pic_isa = PIC12;
			config_addr = 0x0FFF;
			config_word = 0x0FFF;
		} else if (strcasecmp(&flag[4], "pic14") == 0) {
			pic_isa = PIC14;
			config_addr = 0x2007;
			config_word = 0x3FFF;
		} else {
			fatal("unrecognised PIC ISA \"%s\"", &flag[4]);
		}
	}
}

void
machstart(int passno)
{
	if (passno == PASS_1) {
		item_insert(&cseg, H_GLOBAL+hash(cseg.i_name));
		unresolved++;
	}
	newsect(&cseg, 0, NULL);
}

void
machfinish(int passno)
{
	(void)passno;
	/* write config at absolute 2 * config_addr regardless of s_base */
	sect[DOTSCT].s_base = 0;
	DOTVAL = (ADDR_T)(2 * config_addr);
	emit2(config_word);
}
