#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "as.h"
#include "error.h"
#include "obj.h"

int
relo_needed(int s, int typ)
{
	int iscomm;

	if (relosymname != NULL || (s & S_WEAK))
		return 1;
	s &= ~(S_DOT | S_EXTERN | S_WEAK | S_USED);
	iscomm = ((s & S_TYPEMASK) == S_COMMON);
	s &= ~S_TYPEMASK;
	if ((typ & RELPC) == 0 && ((s & ~S_VAR) == S_ABS))
		return 0;
	if ((typ & RELPC) != 0 && (s & S_SCTMASK) == DOTSCT && !iscomm)
		return 0;
	return 1;
}

void
newrelo_addend(int s, int typ, int64_t addend)
{
	int iscomm;
	int sct;

	if (!PASS_RELO)
		return;

	if (!relo_needed(s, typ)) {
		if (pass == PASS_3 && (s & S_SCTMASK) == S_UND)
			relonami = RELO_UNDEF;
		if (pass == PASS_3)
			relosymname = NULL;
		return;
	}

	if (pass != PASS_3)
		return;

	iscomm = ((s & S_TYPEMASK) == S_COMMON);
	sct = s & S_SCTMASK;

#ifdef OBJECT_FORMAT
	if (obj_is_active()) {
		ADDR_T sym_ref = 0;
		const char *sname = relosymname;
		int is_sect = 0;

		relosymname = NULL;
		if (sname != NULL) {
			sym_ref = 0;
			is_sect = 0;
		} else if (sct == S_UND || iscomm) {
			assert(relonami != RELO_UNDEF);
			sym_ref = relonami;
			relonami = RELO_UNDEF;
			is_sect = 0;
		} else if (sct == S_ABS) {
			sym_ref = 0;
			is_sect = 0;
		} else {
			sym_ref = (ADDR_T)sct;
			is_sect = 1;
		}
		obj_add_relo(DOTSCT, DOTVAL - sect[DOTSCT].s_base, sym_ref, sname, is_sect, typ, addend);
		return;
	}
#endif
	(void)addend;
	relosymname = NULL;
	if (sct == S_UND || iscomm)
		relonami = RELO_UNDEF;
}

void
newrelo(int s, int typ)
{
	newrelo_addend(s, typ, 0);
}

void
emit_reloc_val(expr_t exp, int rflags, int size, int pcrel_adj)
{
#ifdef OBJECT_FORMAT
	if (relo_pcsub_line != 0) {
		/*
		 * "sym - local_label" in data: the value is
		 * S + A - B == S + (A - B + P_off) - P, a PC-relative
		 * relocation whose addend includes the offset of the field.
		 */
		int pcsub = (relo_pcsub_line == lineno) && (rflags & RELSIZE_MASK) >= 4 &&
		    !(rflags & RELPC) && obj_is_active();

		relo_pcsub_line = 0;
		if (pcsub) {
			rflags |= RELPC;
			pcrel_adj = -(int)(DOTVAL - sect[DOTSCT].s_base) - size;
		}
	}
	if (obj_is_active() && relo_needed(exp.typ, rflags)) {
		int64_t addend;

		if (rflags & RELPC)
			addend = (int64_t)exp.val - (int64_t)(size + pcrel_adj);
		else
			addend = (int64_t)exp.val;
		if (obj_uses_rela()) {
			newrelo_addend(exp.typ, rflags, addend);
			exp.val = 0;
		} else {
			newrelo_addend(exp.typ, rflags, 0);
			exp.val = (VALUE_T)addend;
		}
		if (size == QUADSIZE)
			emit8(exp.val);
		else
			emitx((ADDR_T)exp.val, size);
		return;
	}
#endif
	if (rflags & RELPC)
		exp.val -= (DOTVAL + size + pcrel_adj);
	if (PASS_RELO)
		newrelo(exp.typ, rflags);
	if (size == QUADSIZE)
		emit8(exp.val);
	else
		emitx((ADDR_T)exp.val, size);
}
