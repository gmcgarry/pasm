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

#include <string.h>

#include "as.h"
#include "error.h"



/* XXXGJM still cannot use sections with the same names as keywords */
static item_t literals = { 0, S_UND, 0, ".literals" };
static item_t litbase = { 0, S_UND, 0, ".litbase" };
int use_litbase = 0;

void
mflag(const char* flag)
{
	if (strcmp(flag, "large") == 0)
		use_litbase = 1;
}

void
machstart(int passno)
{
	if (use_litbase) {
		if (passno == PASS_1) {
                	item_insert(&literals, H_GLOBAL+hash(literals.i_name));
                	item_insert(&litbase, H_GLOBAL+hash(litbase.i_name));
			unresolved += 2;
		}
        	newsect(&literals, SHT_PROGBITS, "ax");
	}
}

void
machfinish(int passno)
{
	(void)passno;
}

void
literal(item_t *ident, expr_t e)
{
	int sct = DOTSCT;
	if (use_litbase)
		newsect(&literals, SHT_PROGBITS, "ax");
	align(4, 0, 0);
	newident(ident, DOTSCT);
	newlabel(ident);
	if (PASS_RELO)
		newrelo(e.typ, RELO4);
	emit4(e.val);
	switchsect(sct);
}

void
literal2(item_t *ident, expr_t e1, expr_t e2)
{
	int sct = DOTSCT;
	if (use_litbase)
		newsect(&literals, SHT_PROGBITS, "ax");
	align(4, 0, 0);
	newident(ident, DOTSCT);
	newlabel(ident);
	if (PASS_RELO)
		newrelo(e1.typ, RELO4);
	emit4(e1.val);
	if (PASS_RELO)
		newrelo(e2.typ, RELO4);
	emit4(e2.val);
	switchsect(sct);
}

int
b4const(ADDR_T imm4)
{
	if (imm4 == -1)
		return 0;
	if (imm4 >= 1 && imm4 <= 8)
		return (int)(imm4);
	if (imm4 == 10)
		return 9;
	if (imm4 == 12)
		return 10;
	if (imm4 == 16)
		return 11;
	if (imm4 == 32)
		return 12;
	if (imm4 == 64)
		return 13;
	if (imm4 == 128)
		return 14;
	if (imm4 == 256)
		return 15;
	serror("invalid constant operand");
	return 0;
}

int
b4constu(ADDR_T imm4)
{
	if (imm4 == 0x08000)
		return 0;
	if (imm4 == 0x10000)
		return 1;
	if (imm4 >= 2 && imm4 <= 8)
		return (int)imm4;
	if (imm4 == 10)
		return 9;
	if (imm4 == 12)
		return 10;
	if (imm4 == 16)
		return 11;
	if (imm4 == 32)
		return 12;
	if (imm4 == 64)
		return 13;
	if (imm4 == 128)
		return 14;
	if (imm4 == 256)
		return 15;
	serror("invalid constant operand");
	return 0;
}

#ifdef ELF
int
mach_elf_info(struct elf_target_info *info)
{
	info->elf_class = ELFCLASS32;
	info->elf_data = ELFDATA2LSB;
	info->e_machine = EM_XTENSA;
	info->e_flags = 0;
	info->use_rela = 1;
	return 1;
}

int
mach_elf_reloc(int reltype, int is_pcrel, int size, int64_t *addend)
{
	(void)addend;
	if (is_pcrel) {
		if (size == 4)
			return (reltype & 0x10000) ? 20 : 14; /* R_XTENSA_SLOT0_OP / R_XTENSA_32_PCREL */
	} else {
		if (size == 4) return 1; /* R_XTENSA_32 */
	}
	return -1;
}
#endif
