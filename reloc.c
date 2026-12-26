#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "as.h"
#include "error.h"
#include "obj.h"

int nrelo = 0;

int
relo_needed(int s, int typ)
{
	int iscomm;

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
		return;
	}

	if (pass != PASS_3) {
		nrelo++;
		return;
	}

	iscomm = ((s & S_TYPEMASK) == S_COMMON);
	sct = s & S_SCTMASK;

#ifdef OBJECT_FORMAT
	if (obj_is_active()) {
		ADDR_T sym_ref;
		int is_sect;

		if (sct == S_UND || iscomm) {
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
		obj_add_relo(DOTSCT, DOTVAL - sect[DOTSCT].s_base, sym_ref, is_sect, typ, addend);
		return;
	}
#endif
	(void)addend;
	if (sct == S_UND || iscomm)
		relonami = RELO_UNDEF;
}

void
newrelo(int s, int typ)
{
	newrelo_addend(s, typ, 0);
}
