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

#include "as.h"
#include "error.h"



#define fit7(x)		fitx(x+64, 7)
#define fit12(x)	fitx(x+2048, 12)

static item_t cseg = { 0, S_UND, 0, ".text" };

void
mflag(const char* flag)
{
	(void)flag;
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
}

void
setdevice(const char *name)
{
	(void)name;
}

void
branch(int opc, expr_t exp)
{
	int distw = (int)((exp.val - (DOTVAL + 2)) / 2);
	int same_sect = ((exp.typ & S_SCTMASK) == DOTSCT);
	int sm1, sm2, s1, s2;

	/* k	1111 00kk kkkk k001 */

	if (pass == PASS_2 && distw > 0 && !(exp.typ & S_DOT))
		distw -= sect[DOTSCT].s_gain / 2;
	sm1 = same_sect && fit7(distw);
	sm2 = same_sect && fit12(distw - 1);
	s1 = small(sm1, 4);
	s2 = small(sm2, 2);
	if (s1) {
		emit2(opc | ((distw & 0x7f) << 3));
	} else if (s2) {
		emit2((opc ^ 0x400) | (0x1 << 3));
		emit2(0xc000 | ((distw - 1) & 0x0fff)); /* RJMP */
	} else {
		int waddr = (int)(exp.val >> 1);
		emit2((opc ^ 0x400) | (0x02 << 3));
		newrelo(exp.typ, RELO4 | RELPLT);
		emit2(0x940c | ((waddr >> 13) & 0x1f0) | ((waddr >> 16) & 0x01));
		emit2(waddr & 0xffff);
	}
}

void
jump(int opc, expr_t exp)
{
	int distw = (int)((exp.val - (DOTVAL + 2)) / 2);
	int same_sect = ((exp.typ & S_SCTMASK) == DOTSCT);
	int sm;

	/* k	1100 kkkk kkkk kkkk */
	/* k	1101 kkkk kkkk kkkk */

	if (pass == PASS_2 && distw > 0 && !(exp.typ & S_DOT))
		distw -= sect[DOTSCT].s_gain / 2;
	sm = same_sect && fit12(distw);
	if (small(sm, 2)) {
		if (opc == 0xc000 || opc == 0x940c) /* RJMP/JMP */
			opc = 0xc000;
		else if (opc == 0xd000 || opc == 0x940e) /* RCALL/CALL */
			opc = 0xd000;
		emit2(opc | (distw & 0x0fff));
	} else {
		int waddr = (int)(exp.val >> 1);
		if (opc == 0xc000 || opc == 0x940c) /* RJMP/JMP */
			opc = 0x940c;
		else if (opc == 0xd000 || opc == 0x940e) /* RCALL/CALL */
			opc = 0x940e;
		newrelo(exp.typ, RELO4 | RELPLT);
		emit2(opc | ((waddr >> 13) & 0x1f0) | ((waddr >> 16) & 0x01));
		emit2(waddr & 0xffff);
	}
}

#ifdef ELF
int
mach_elf_info(struct elf_target_info *info)
{
	info->elf_class = ELFCLASS32;
	info->elf_data = ELFDATA2LSB;
	info->e_machine = EM_AVR;
	info->e_flags = 0;
	info->use_rela = 1;
	return 1;
}

int
mach_elf_reloc(int reltype, int is_pcrel, int size, int64_t *addend)
{
	(void)addend;
	if (is_pcrel) {
		if (size == 2) return 3; /* R_AVR_13_PCREL */
		if (size == 1) return 2; /* R_AVR_7_PCREL */
	} else {
		if (size == 4 && (reltype & RELPLT))
			return 18; /* R_AVR_CALL */
		if (size == 4) return 1; /* R_AVR_32 */
		if (size == 2) return 4; /* R_AVR_16 */
	}
	return -1;
}
#endif
