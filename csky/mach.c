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

#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "as.h"
#include "error.h"



static item_t cseg = { 0, S_UND, 0, ".text" };

void
mflag(const char* flag)
{
	(void)flag;
}

#define MAX_POOLS 64
static ADDR_T pool_addrs[MAX_POOLS];
static int pool_idx;
static ADDR_T literals[1024];
static int nliterals;

void
machstart(int passno)
{
	if (passno == PASS_1) {
		item_insert(&cseg, H_GLOBAL+hash(cseg.i_name));
		unresolved++;
	}
	pool_idx = 0;
	nliterals = 0;
	newsect(&cseg, 0, NULL);
}

void
machfinish(int passno)
{
	(void)passno;
	emit_literals();
}

ADDR_T
add_literal(ADDR_T v)
{
	int i;
	ADDR_T base = (pool_idx < MAX_POOLS) ? pool_addrs[pool_idx] : 0;

	for (i = 0; i < nliterals; i++) {
		if (literals[i] == v)
			return base + i * 4;
	}
	literals[nliterals] = v;
	return base + nliterals++ * 4;
}

void
emit_literals(void)
{
	int i = 0;

	if (nliterals == 0)
		return;

	align(4, 0, 0);
	if (pool_idx < MAX_POOLS)
		pool_addrs[pool_idx++] = DOTVAL;
	for (i = 0; i < nliterals; i++)
		emit4(literals[i]);
	nliterals = 0;
}

#ifdef ELF
int
mach_elf_info(struct elf_target_info *info)
{
	info->elf_class = ELFCLASS32;
	info->elf_data = ELFDATA2LSB;
	info->e_machine = EM_CSKY;
	info->e_flags = 0;
	info->use_rela = 1;
	return 1;
}

int
mach_elf_reloc(int reltype, int is_pcrel, int size, int64_t *addend)
{
	(void)reltype;
	(void)addend;
	if (is_pcrel) {
		if (size == 4) return 5; /* R_CKCORE_PCREL32 */
		if (size == 2) return 3; /* R_CKCORE_PCREL_IMM11BY2 */
	} else {
		if (size == 4) return 1; /* R_CKCORE_ADDR32 */
	}
	return -1;
}
#endif
