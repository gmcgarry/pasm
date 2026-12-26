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

#define COMPAT_APPLE		/* Apple Silicon / Mach-O assembler syntax */
#define COMPAT_GAS
#define COMPAT_ELF
#define ELF
#define ELFM		"%"

#define LISTING
#define THREE_PASS

#define IGNORECASE_KEYWORDS
#define MACH_LEX

#define ADDR_T		int64_t
#define word_t		uint32_t

#define ALIGNWORD	4
#define ALIGNSECT	4
#define WORDSIZE	4
#define VALWIDTH	16

/* Apple assembler uses ';' and '//' for comments */
#define ASC_COMMENT	';'
#define ISALPHA(c)	(isalpha(c) || (c) == '_' || (c) == '.' || (c) == '%')
#define ISALNUM(c)	(isalnum(c) || (c) == '_' || (c) == '.')

#define OUTPUT_FORMAT	"bin"
