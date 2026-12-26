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

enum pic_op {
	/* byte-oriented */
	OP_ADDWF = 0,
	OP_ANDWF,
	OP_COMF,
	OP_DECF,
	OP_DECFSZ,
	OP_INCF,
	OP_INCFSZ,
	OP_IORWF,
	OP_MOVF,
	OP_RLF,
	OP_RRF,
	OP_SUBWF,
	OP_SWAPF,
	OP_XORWF,
	OP_ADDWFC,
	OP_ASRF,
	OP_LSLF,
	OP_LSRF,
	OP_SUBWFB,

	/* single-operand */
	OP_CLRF,
	OP_MOVWF,

	/* bit-oriented */
	OP_BCF,
	OP_BSF,
	OP_BTFSC,
	OP_BTFSS,

	/* literal */
	OP_ADDLW,
	OP_ANDLW,
	OP_IORLW,
	OP_MOVLW,
	OP_RETLW,
	OP_SUBLW,
	OP_XORLW,

	/* control */
	OP_CLRWDT,
	OP_RETFIE,
	OP_RETURN,
	OP_SLEEP,
	OP_NOP,
	OP_CLRW,
	OP_OPTION,
	OP_BRW,
	OP_CALLW,
	OP_RESET,

	/* jump/call */
	OP_CALL,
	OP_GOTO,

	/* tris */
	OP_TRIS,

	OP_COUNT
};

extern int pic_isa;

void setdevice(const char *id);
void setconfig(int word);
void banksel(int regno);
void pagesel(int addr);

void emit_noop(int op);
void emit_byteop(int op, int f, int d);
void emit_oneop(int op, int f);
void emit_bitop(int op, int f, int b);
void emit_litop(int op, int k8);
void emit_jmpop(int op, expr_t exp);
void emit_tris(int k3);
void emit_dt(int val);
