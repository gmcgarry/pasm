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

%token <y_word> XREG WREG XZR WZR SP WSP SREG DREG QREG VREG SYSREG_TOK
%token <y_word> COND SHIFT

%token <y_word> ADDSUB CMPOP NEGOP
%token <y_word> LOGICOP TSTOP MVNOP
%token <y_word> MOVOP MOVWIDE
%token <y_word> SHIFTOP SHIFTVOP EXTENDOP
%token <y_word> MULOP MADDOP MULLOP DIVOP
%token <y_word> CSELOP CSETOP UNARYOP
%token <y_word> BRANCH BCOND CBZOP TBZOP BROP RET
%token <y_word> ADROP
%token <y_word> LDSTOP LDUROP LDPSTP
%token <y_word> MRSOP MSROP
%token <y_word> FPBINOP FPUNOP FMOVOP FCMPOP DUPOP
%token <y_word> SYSIMM IMPL

/* Apple Mach-O / GAS directives */
%token PSEUDOOP_P2ALIGN
%token PSEUDOOP_TEXT PSEUDOOP_DATASECT PSEUDOOP_CONST
%token PSEUDOOP_SUBSECTIONS PSEUDOOP_BUILDVER PSEUDOOP_PRIVATE_EXTERN
%token <y_word> RELOC_MOD

%type <y_word> gpr gpr_sp reg64_sp fpreg fpreg_q cond
%type <y_word> opt_lsl12 opt_lsl_wide
%type <y_expr> imm_expr
