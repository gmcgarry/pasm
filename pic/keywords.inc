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

{ 0,	PSEUDOOP_DEVICE,	0,	".device" },
{ 0,	PSEUDOOP_DT,		0,	".dt" },
{ 0,	PSEUDOOP_CONFIG,	0,	".config" },

{ 0,	SHIFTFUNC,		0,	"low" },
{ 0,	SHIFTFUNC,		8,	"high" },
{ 0,	SHIFTFUNC,		0,	"lo8" },
{ 0,	SHIFTFUNC,		8,	"hi8" },

{ 0,	PSEUDOOP_BANKSEL,	0,	"BANKSEL" },
{ 0,	PSEUDOOP_BANKMASK,	0,	"BANKMASK" },
{ 0,	PSEUDOOP_PAGESEL,	0,	"PAGESEL" },

/* mpasm compatibility */
#ifdef COMPAT_MPASM
{ 0,	PSEUDOOP_CONFIG,	0,	"CONFIG" },
{ 0,	PSEUDOOP_PIC_ORG,	0,	"ORG" },
{ 0,	PSEUDOOP_END,		0,	"END" },
{ 0,	PSEUDOOP_SPACE,		1,	"DS" },
{ 0,	PSEUDOOP_DT,		0,	"DT" },
{ 0,	'=',			0,	"EQU" },
{ 0,	PSEUDOOP_INCLUDE,	0,	"INCLUDE" },
{ 0,	PSEUDOOP_DEVICE,	0,	"PROCESSOR" },
{ 0,	PSEUDOOP_GLOBAL,	0,	"GLOBAL" },
{ 0,	PSEUDOOP_LIST,	  	0,	"NOLIST" },
{ 0,	PSEUDOOP_LIST,	  	1,	"LIST" },
{ 0,	DOT,	  		0,	"$" },
{ 0,	PSEUDOOP_MAXRAM,	0,	"__MAXRAM" },
{ 0,	PSEUDOOP_BADRAM,	0,	"__BADRAM" },
{ 0,	PSEUDOOP_CONFIG,	0,	"__CONFIG" },
#endif

/* register direction (0 = W, 1 = F; shifted by FILEBITS at emit time) */
{ 0,	D,			0,		"W" },
{ 0,	D,			1,		"F" },

/* byte-oriented */
{ 0,	BYTEOP,			OP_ADDWF,	"ADDWF" },
{ 0,	BYTEOP,			OP_ANDWF,	"ANDWF" },
{ 0,	BYTEOP,			OP_COMF,	"COMF" },
{ 0,	BYTEOP,			OP_DECF,	"DECF" },
{ 0,	BYTEOP,			OP_DECFSZ,	"DECFSZ" },
{ 0,	BYTEOP,			OP_INCF,	"INCF" },
{ 0,	BYTEOP,			OP_INCFSZ,	"INCFSZ" },
{ 0,	BYTEOP,			OP_IORWF,	"IORWF" },
{ 0,	BYTEOP,			OP_MOVF,	"MOVF" },
{ 0,	BYTEOP,			OP_RLF,		"RLF" },
{ 0,	BYTEOP,			OP_RRF,		"RRF" },
{ 0,	BYTEOP,			OP_SUBWF,	"SUBWF" },
{ 0,	BYTEOP,			OP_SWAPF,	"SWAPF" },
{ 0,	BYTEOP,			OP_XORWF,	"XORWF" },

/* enhanced PIC14 byte-oriented */
{ 0,	BYTEOP,			OP_ADDWFC,	"ADDWFC" },
{ 0,	BYTEOP,			OP_ASRF,	"ASRF" },
{ 0,	BYTEOP,			OP_LSLF,	"LSLF" },
{ 0,	BYTEOP,			OP_LSRF,	"LSRF" },
{ 0,	BYTEOP,			OP_SUBWFB,	"SUBWFB" },

/* single-operand */
{ 0,	ONEOP,			OP_CLRF,	"CLRF" },
{ 0,	ONEOP,			OP_MOVWF,	"MOVWF" },

/* bit-oriented */
{ 0,	BITOP,			OP_BCF,		"BCF" },
{ 0,	BITOP,			OP_BSF,		"BSF" },
{ 0,	BITOP,			OP_BTFSC,	"BTFSC" },
{ 0,	BITOP,			OP_BTFSS,	"BTFSS" },

/* literal operations */
{ 0,	LITOP,			OP_ADDLW,	"ADDLW" },
{ 0,	LITOP,			OP_ANDLW,	"ANDLW" },
{ 0,	LITOP,			OP_IORLW,	"IORLW" },
{ 0,	LITOP,			OP_MOVLW,	"MOVLW" },
{ 0,	LITOP,			OP_RETLW,	"RETLW" },
{ 0,	LITOP,			OP_SUBLW,	"SUBLW" },
{ 0,	LITOP,			OP_XORLW,	"XORLW" },

/* control operations */
{ 0,	NOOP,			OP_CLRWDT,	"CLRWDT" },
{ 0,	NOOP,			OP_RETFIE,	"RETFIE" },
{ 0,	NOOP,			OP_RETURN,	"RETURN" },
{ 0,	NOOP,			OP_SLEEP,	"SLEEP" },
{ 0,	NOOP,			OP_NOP,		"NOP" },
{ 0,	NOOP,			OP_CLRW,	"CLRW" },
{ 0,	NOOP,			OP_OPTION,	"OPTION" },
{ 0,	NOOP,			OP_BRW,		"BRW" },
{ 0,	NOOP,			OP_CALLW,	"CALLW" },
{ 0,	NOOP,			OP_RESET,	"RESET" },

/* jump/call */
{ 0,	JMPOP,			OP_CALL,	"CALL" },
{ 0,	JMPOP,			OP_GOTO,	"GOTO" },

/* tris */
{ 0,	TRIS,			OP_TRIS,	"TRIS" },
