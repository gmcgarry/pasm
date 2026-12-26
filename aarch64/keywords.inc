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

/* Apple Mach-O / GAS compatibility directives */
{ 0,	PSEUDOOP_GLOBAL,	0,	".globl"	},
{ 0,	PSEUDOOP_P2ALIGN,	0,	".p2align"	},
{ 0,	PSEUDOOP_TEXT,		0,	".text"		},
{ 0,	PSEUDOOP_DATASECT,	0,	".data"		},
{ 0,	PSEUDOOP_CONST,		0,	".const"	},
{ 0,	PSEUDOOP_DATA,		2,	".short"	},
{ 0,	PSEUDOOP_DATA,		2,	".hword"	},
{ 0,	PSEUDOOP_SUBSECTIONS,	0,	".subsections_via_symbols" },
{ 0,	PSEUDOOP_BUILDVER,	0,	".build_version" },
{ 0,	PSEUDOOP_PRIVATE_EXTERN,0,	".private_extern" },

/* Apple Mach-O relocation modifiers (@PAGE, @PAGEOFF, @GOTPAGE, @GOTPAGEOFF) */
{ 0,	RELOC_MOD,	MOD_PAGE,	"page"		},
{ 0,	RELOC_MOD,	MOD_PAGEOFF,	"pageoff"	},
{ 0,	RELOC_MOD,	MOD_GOTPAGE,	"gotpage"	},
{ 0,	RELOC_MOD,	MOD_GOTPAGEOFF,	"gotpageoff"	},

/* 64-bit general purpose registers */
{ 0,	XREG,	0  | REG_64,	"x0"	},
{ 0,	XREG,	1  | REG_64,	"x1"	},
{ 0,	XREG,	2  | REG_64,	"x2"	},
{ 0,	XREG,	3  | REG_64,	"x3"	},
{ 0,	XREG,	4  | REG_64,	"x4"	},
{ 0,	XREG,	5  | REG_64,	"x5"	},
{ 0,	XREG,	6  | REG_64,	"x6"	},
{ 0,	XREG,	7  | REG_64,	"x7"	},
{ 0,	XREG,	8  | REG_64,	"x8"	},
{ 0,	XREG,	9  | REG_64,	"x9"	},
{ 0,	XREG,	10 | REG_64,	"x10"	},
{ 0,	XREG,	11 | REG_64,	"x11"	},
{ 0,	XREG,	12 | REG_64,	"x12"	},
{ 0,	XREG,	13 | REG_64,	"x13"	},
{ 0,	XREG,	14 | REG_64,	"x14"	},
{ 0,	XREG,	15 | REG_64,	"x15"	},
{ 0,	XREG,	16 | REG_64,	"x16"	},
{ 0,	XREG,	17 | REG_64,	"x17"	},
{ 0,	XREG,	18 | REG_64,	"x18"	},
{ 0,	XREG,	19 | REG_64,	"x19"	},
{ 0,	XREG,	20 | REG_64,	"x20"	},
{ 0,	XREG,	21 | REG_64,	"x21"	},
{ 0,	XREG,	22 | REG_64,	"x22"	},
{ 0,	XREG,	23 | REG_64,	"x23"	},
{ 0,	XREG,	24 | REG_64,	"x24"	},
{ 0,	XREG,	25 | REG_64,	"x25"	},
{ 0,	XREG,	26 | REG_64,	"x26"	},
{ 0,	XREG,	27 | REG_64,	"x27"	},
{ 0,	XREG,	28 | REG_64,	"x28"	},
{ 0,	XREG,	29 | REG_64,	"x29"	},
{ 0,	XREG,	29 | REG_64,	"fp"	},
{ 0,	XREG,	30 | REG_64,	"x30"	},
{ 0,	XREG,	30 | REG_64,	"lr"	},
{ 0,	XZR,	31 | REG_64 | REG_ZR, "xzr" },
{ 0,	SP,	31 | REG_64 | REG_SP, "sp"  },

/* 32-bit general purpose registers */
{ 0,	WREG,	0,		"w0"	},
{ 0,	WREG,	1,		"w1"	},
{ 0,	WREG,	2,		"w2"	},
{ 0,	WREG,	3,		"w3"	},
{ 0,	WREG,	4,		"w4"	},
{ 0,	WREG,	5,		"w5"	},
{ 0,	WREG,	6,		"w6"	},
{ 0,	WREG,	7,		"w7"	},
{ 0,	WREG,	8,		"w8"	},
{ 0,	WREG,	9,		"w9"	},
{ 0,	WREG,	10,		"w10"	},
{ 0,	WREG,	11,		"w11"	},
{ 0,	WREG,	12,		"w12"	},
{ 0,	WREG,	13,		"w13"	},
{ 0,	WREG,	14,		"w14"	},
{ 0,	WREG,	15,		"w15"	},
{ 0,	WREG,	16,		"w16"	},
{ 0,	WREG,	17,		"w17"	},
{ 0,	WREG,	18,		"w18"	},
{ 0,	WREG,	19,		"w19"	},
{ 0,	WREG,	20,		"w20"	},
{ 0,	WREG,	21,		"w21"	},
{ 0,	WREG,	22,		"w22"	},
{ 0,	WREG,	23,		"w23"	},
{ 0,	WREG,	24,		"w24"	},
{ 0,	WREG,	25,		"w25"	},
{ 0,	WREG,	26,		"w26"	},
{ 0,	WREG,	27,		"w27"	},
{ 0,	WREG,	28,		"w28"	},
{ 0,	WREG,	29,		"w29"	},
{ 0,	WREG,	30,		"w30"	},
{ 0,	WZR,	31 | REG_ZR,	"wzr"	},
{ 0,	WSP,	31 | REG_SP,	"wsp"	},

/* Condition codes */
{ 0,	COND,	0x0,	"eq"	},
{ 0,	COND,	0x1,	"ne"	},
{ 0,	COND,	0x2,	"cs"	},
{ 0,	COND,	0x2,	"hs"	},
{ 0,	COND,	0x3,	"cc"	},
{ 0,	COND,	0x3,	"lo"	},
{ 0,	COND,	0x4,	"mi"	},
{ 0,	COND,	0x5,	"pl"	},
{ 0,	COND,	0x6,	"vs"	},
{ 0,	COND,	0x7,	"vc"	},
{ 0,	COND,	0x8,	"hi"	},
{ 0,	COND,	0x9,	"ls"	},
{ 0,	COND,	0xA,	"ge"	},
{ 0,	COND,	0xB,	"lt"	},
{ 0,	COND,	0xC,	"gt"	},
{ 0,	COND,	0xD,	"le"	},
{ 0,	COND,	0xE,	"al"	},
{ 0,	COND,	0xF,	"nv"	},

/* Shift specifiers (also usable as shift mnemonics via SHIFTOP) */
{ 0,	SHIFT,	SH_LSL,	"lsl"	},
{ 0,	SHIFT,	SH_LSR,	"lsr"	},
{ 0,	SHIFT,	SH_ASR,	"asr"	},
{ 0,	SHIFT,	SH_ROR,	"ror"	},

/* Add / Subtract */
{ 0,	ADDSUB,	0,	"add"	},
{ 0,	ADDSUB,	1,	"adds"	},
{ 0,	ADDSUB,	2,	"sub"	},
{ 0,	ADDSUB,	3,	"subs"	},
{ 0,	CMPOP,	0,	"cmp"	},
{ 0,	CMPOP,	1,	"cmn"	},
{ 0,	NEGOP,	2,	"neg"	},
{ 0,	NEGOP,	3,	"negs"	},

/* Logical */
{ 0,	LOGICOP, 0,	"and"	},
{ 0,	LOGICOP, 1,	"bic"	},
{ 0,	LOGICOP, 2,	"orr"	},
{ 0,	LOGICOP, 3,	"orn"	},
{ 0,	LOGICOP, 4,	"eor"	},
{ 0,	LOGICOP, 5,	"eon"	},
{ 0,	LOGICOP, 6,	"ands"	},
{ 0,	LOGICOP, 7,	"bics"	},
{ 0,	TSTOP,	 6,	"tst"	},
{ 0,	MVNOP,	 3,	"mvn"	},

/* Move */
{ 0,	MOVOP,	 0,	"mov"	},
{ 0,	MOVWIDE, 0,	"movn"	},
{ 0,	MOVWIDE, 2,	"movz"	},
{ 0,	MOVWIDE, 3,	"movk"	},

/* Variable shifts & sign/zero extend */
{ 0,	SHIFTVOP, SH_LSL, "lslv" },
{ 0,	SHIFTVOP, SH_LSR, "lsrv" },
{ 0,	SHIFTVOP, SH_ASR, "asrv" },
{ 0,	SHIFTVOP, SH_ROR, "rorv" },

{ 0,	EXTENDOP, 0,	"sxtb"	},
{ 0,	EXTENDOP, 1,	"sxth"	},
{ 0,	EXTENDOP, 2,	"sxtw"	},
{ 0,	EXTENDOP, 3,	"uxtb"	},
{ 0,	EXTENDOP, 4,	"uxth"	},

/* Multiply & Divide */
{ 0,	MULOP,	0,	"mul"	},
{ 0,	MULOP,	1,	"mneg"	},
{ 0,	MADDOP,	0,	"madd"	},
{ 0,	MADDOP,	1,	"msub"	},
{ 0,	DIVOP,	0,	"udiv"	},
{ 0,	DIVOP,	1,	"sdiv"	},

/* Conditional select & set */
{ 0,	CSELOP,	0,	"csel"	},
{ 0,	CSELOP,	1,	"csinc"	},
{ 0,	CSELOP,	2,	"csinv"	},
{ 0,	CSELOP,	3,	"csneg"	},
{ 0,	CSETOP,	0,	"cset"	},
{ 0,	CSETOP,	1,	"csetm"	},

/* Unary bit manipulation */
{ 0,	UNARYOP, 0,	"rbit"	},
{ 0,	UNARYOP, 1,	"rev16"	},
{ 0,	UNARYOP, 2,	"rev32"	},
{ 0,	UNARYOP, 3,	"rev"	},
{ 0,	UNARYOP, 4,	"clz"	},
{ 0,	UNARYOP, 5,	"cls"	},

/* Branches */
{ 0,	BRANCH,	0,	"b"	},
{ 0,	BRANCH,	1,	"bl"	},
{ 0,	BCOND,	0x0,	"b.eq"	},
{ 0,	BCOND,	0x1,	"b.ne"	},
{ 0,	BCOND,	0x2,	"b.cs"	},
{ 0,	BCOND,	0x2,	"b.hs"	},
{ 0,	BCOND,	0x3,	"b.cc"	},
{ 0,	BCOND,	0x3,	"b.lo"	},
{ 0,	BCOND,	0x4,	"b.mi"	},
{ 0,	BCOND,	0x5,	"b.pl"	},
{ 0,	BCOND,	0x6,	"b.vs"	},
{ 0,	BCOND,	0x7,	"b.vc"	},
{ 0,	BCOND,	0x8,	"b.hi"	},
{ 0,	BCOND,	0x9,	"b.ls"	},
{ 0,	BCOND,	0xA,	"b.ge"	},
{ 0,	BCOND,	0xB,	"b.lt"	},
{ 0,	BCOND,	0xC,	"b.gt"	},
{ 0,	BCOND,	0xD,	"b.le"	},
{ 0,	BCOND,	0xE,	"b.al"	},
{ 0,	BCOND,	0xF,	"b.nv"	},
{ 0,	CBZOP,	0,	"cbz"	},
{ 0,	CBZOP,	1,	"cbnz"	},
{ 0,	TBZOP,	0,	"tbz"	},
{ 0,	TBZOP,	1,	"tbnz"	},
{ 0,	BROP,	0,	"br"	},
{ 0,	BROP,	1,	"blr"	},
{ 0,	RET,	0,	"ret"	},

/* PC-relative address */
{ 0,	ADROP,	0,	"adr"	},
{ 0,	ADROP,	1,	"adrp"	},

/* Loads & Stores */
{ 0,	LDSTOP,	LDST_LOAD | 0,				"ldr"	},
{ 0,	LDSTOP,	LDST_STORE | 0,				"str"	},
{ 0,	LDSTOP,	LDST_LOAD | 1,				"ldrb"	},
{ 0,	LDSTOP,	LDST_STORE | 1,				"strb"	},
{ 0,	LDSTOP,	LDST_LOAD | 2,				"ldrh"	},
{ 0,	LDSTOP,	LDST_STORE | 2,				"strh"	},
{ 0,	LDSTOP,	LDST_LOAD | LDST_SIGNED | 1,		"ldrsb"	},
{ 0,	LDSTOP,	LDST_LOAD | LDST_SIGNED | 2,		"ldrsh"	},
{ 0,	LDSTOP,	LDST_LOAD | LDST_SIGNED | LDST_SW,	"ldrsw"	},

{ 0,	LDUROP,	LDST_LOAD | 0,				"ldur"	},
{ 0,	LDUROP,	LDST_STORE | 0,				"stur"	},
{ 0,	LDUROP,	LDST_LOAD | 1,				"ldurb"	},
{ 0,	LDUROP,	LDST_STORE | 1,				"sturb"	},
{ 0,	LDUROP,	LDST_LOAD | 2,				"ldurh"	},
{ 0,	LDUROP,	LDST_STORE | 2,				"sturh"	},
{ 0,	LDUROP,	LDST_LOAD | LDST_SIGNED | 1,		"ldursb"},
{ 0,	LDUROP,	LDST_LOAD | LDST_SIGNED | 2,		"ldursh"},
{ 0,	LDUROP,	LDST_LOAD | LDST_SIGNED | LDST_SW,	"ldursw"},

{ 0,	LDPSTP,	1,	"ldp"	},
{ 0,	LDPSTP,	0,	"stp"	},

/* System & Hints */
{ 0,	SYSIMM,	0xD4000001,	"svc"	},
{ 0,	SYSIMM,	0xD4000002,	"hvc"	},
{ 0,	SYSIMM,	0xD4000003,	"smc"	},
{ 0,	SYSIMM,	0xD4200000,	"brk"	},
{ 0,	SYSIMM,	0xD4400000,	"hlt"	},

{ 0,	IMPL,	0xD503201F,	"nop"	},
{ 0,	IMPL,	0xD503203F,	"yield"	},
{ 0,	IMPL,	0xD503205F,	"wfe"	},
{ 0,	IMPL,	0xD503207F,	"wfi"	},
{ 0,	IMPL,	0xD503209F,	"sev"	},
{ 0,	IMPL,	0xD50320BF,	"sevl"	},
{ 0,	IMPL,	0xD5033FDF,	"isb"	},
{ 0,	IMPL,	0xD5033F9F,	"dsb"	},
{ 0,	IMPL,	0xD5033FBF,	"dmb"	},
