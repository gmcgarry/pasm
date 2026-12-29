/*
 * Copyright (c) 1987, 1990, 1993, 2005 Vrije Universiteit, Amsterdam, The Netherlands.
 * All rights reserved.
 * 
 * Redistribution and use of the Amsterdam Compiler Kit in source and
 * binary forms, with or without modification, are permitted provided
 * that the following conditions are met:
 * 
 *    * Redistributions of source code must retain the above copyright
 *      notice, this list of conditions and the following disclaimer.
 * 
 *    * Redistributions in binary form must reproduce the above
 *      copyright notice, this list of conditions and the following
 *      disclaimer in the documentation and/or other materials provided
 *      with the distribution.
 * 
 *    * Neither the name of Vrije Universiteit nor the names of the
 *      software authors or contributors may be used to endorse or
 *      promote products derived from this software without specific
 *      prior written permission.
 * 
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS, AUTHORS, AND
 * CONTRIBUTORS ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL VRIJE UNIVERSITEIT OR ANY AUTHORS OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "as.h"
#include "error.h"
#include "obj.h"

sect_t sect[SECTMAX];
int nsect = 1;		/* skip S_UND */

static void new_common(item_t *, ADDR_T);


void
newequate(item_t *ip, int typ)
{
	typ &= ~S_EXTERN;
	if ((typ & S_TYPEMASK) == S_COMMON)
		typ = S_UND;
	else if ((typ & S_VAR) && (typ & S_SCTMASK) != S_ABS)
		typ = S_UND;
#ifdef THREE_PASS
	else if (pass == PASS_1 && typ == S_UND)
		typ = S_VAR;
	else if (pass == PASS_2 && (ip->i_type & S_SCTMASK) == S_UND)
		ip->i_type |= typ;
#endif /* THREE_PASS */
#ifdef RELOCATION
	if ((typ & S_SCTMASK) == S_UND)
		serror("illegal equate");
#endif
	if (pass == PASS_3)
		assert((ip->i_type & S_SCTMASK) == (typ & S_SCTMASK));
	newident(ip, typ);
}

void
newident(item_t *ip, int typ)
{
	int flag;
#ifdef GENLAB
	static char genlab[] = GENLAB;
#endif /* GENLAB */

	DPRINTF(("newident(%s,type=0x%x)\n", ip->i_name, typ));

	if (pass == PASS_1) {
		/* DPRINTF(("declare %s: %o\n", ip->i_name, typ)); */
		if (ip->i_type & ~(S_EXTERN | S_WEAK | S_USED))
			serror("%s multiple declared", ip->i_name);
		else
			--unresolved;
		ip->i_type |= typ;
	}
	if (!PASS_SYMB)
		return;
#ifdef THREE_PASS
	if (ip->i_type & S_EXTERN)
		flag = SYM_EXT;
	else
		flag = SYM_LOC;
#else
	flag = SYM_EXT|SYM_LOC;	/* S_EXTERN not stable in PASS_1 */
#endif /* THREE_PASS */
#ifdef GENLAB
	if (!(flag & SYM_EXT) && strncmp(ip->i_name, genlab, sizeof(genlab)-1) == 0)
		flag = SYM_LAB;
#endif /* GENLAB */
	if (sflag & flag)
		newsymb(ip->i_name, ip->i_type & (S_EXTERN|S_WEAK|S_TYPEMASK|S_SCTMASK), load(ip));

	DPRINTF(("done with newident()\n"));
}

void
newlabel(item_t *ip)
{
	DPRINTF(("newlabel: (%s) lineno=%ld, pass=%d, section=%d, DOTVAL=%ld\n", ip->i_name, lineno, pass, DOTSCT, DOTVAL));

	if (DOTSCT == S_UND)
		nosect();
	ip->i_type &= ~S_SCTMASK;
	ip->i_type |= DOTSCT;
	if (store(ip, (VALUE_T) DOTVAL) == 0)
		return;
}

static long
parse_sect_flags(const char *flags)
{
	long ef = 0;

	while (*flags) {
		switch (*flags++) {
		case 'a': ef |= SHF_ALLOC; break;
		case 'w': ef |= SHF_WRITE; break;
		case 'x': ef |= SHF_EXECINSTR; break;
		case 'M': break; /* omit SHF_MERGE since local relocs target STT_SECTION */
		case 'S': ef |= SHF_STRINGS; break;
		default: break;
		}
	}
	return ef;
}

static void
default_sect_attrs(const char *name, int *typep, long *flagsp, int has_flags)
{
	if (*typep == 0) {
		if (strcmp(name, ".bss") == 0 || strncmp(name, ".bss.", 5) == 0)
			*typep = SHT_NOBITS;
		else
			*typep = SHT_PROGBITS;
	}
	if (!has_flags && *flagsp == 0) {
		if (strcmp(name, ".text") == 0 || strncmp(name, ".text.", 6) == 0)
			*flagsp = SHF_ALLOC | SHF_EXECINSTR;
		else if (strcmp(name, ".data") == 0 || strncmp(name, ".data.", 6) == 0 ||
			 strcmp(name, ".bss") == 0 || strncmp(name, ".bss.", 5) == 0)
			*flagsp = SHF_ALLOC | SHF_WRITE;
		else if (strcmp(name, ".rodata") == 0 || strncmp(name, ".rodata.", 8) == 0)
			*flagsp = SHF_ALLOC;
		else if (strncmp(name, ".comment", 8) == 0 || strncmp(name, ".note", 5) == 0)
			*flagsp = 0;
		else
			*flagsp = SHF_ALLOC;
	}
}

void
newsect(item_t *ip, int type, const char* flags)
{
	int sectno;
	sect_t *sp = NULL;

	DPRINTF(("newsect(%s,)\n", ip->i_name));

	sectno = ip->i_type & S_SCTMASK;
	if (sectno == S_UND) {
		/* new section */
		long eflags = flags ? parse_sect_flags(flags) : 0;

		assert(pass == PASS_1);
		--unresolved;
		sectno = nsect++;
		if (nsect > SECTMAX)
			fatal("too many sections");
		default_sect_attrs(ip->i_name, &type, &eflags, flags != NULL);
		sp = &sect[sectno];
		sp->s_type = type;
		sp->s_eflags = eflags;
		sp->s_flag = 0;
		sp->s_item = ip;
		sp->s_align = ALIGNSECT;
		sp->s_zero = 0;
		ip->i_type = S_SECTION | sectno;
		ip->i_valu = 0;
	} else {
		sp = &sect[sectno];
		if (sp->s_item != ip)
			sp = NULL;
	}
	if (sp == NULL)
		serror("section multiple declared");
	else
		switchsect(sectno);
}

void
newbase(ADDR_T base)
{
	sect_t *sp = &sect[DOTSCT];

	if (DOTSCT == S_UND)
		nosect();
	if (sp->s_flag & BASED)
		serror("already based");
	if (sp->s_flag & SOUGHT)
		serror("cannot rebase section after a seek");
	sp->s_base = base;
	sp->s_flag |= BASED;
	DOTVAL += base;
}

/*
 * local commons:
 *   -	maximum length of .comm is recorded in i_valu during PASS_1
 *   -	address of .comm is recorded in i_valu in later passes:
 *	assigned at end of PASS_1, corrected for s_gain at end of PASS_2
 *   -	maximum length of .comm is recorded in i_valu during PASS_1
 *   -	i_valu is used for relocation info during PASS_3
 */
void
newcomm(item_t *ip, ADDR_T val, ADDR_T calign)
{
	if (pass == PASS_1) {
		int target_sect = DOTSCT;
#ifdef OBJECT_FORMAT
		extern const char *output_format;
		if (obj_format_exists(output_format)) {
			int prev = DOTSCT;
			switch_named_sect(".bss", SHT_NOBITS, "aw");
			target_sect = DOTSCT;
			switchsect(prev);
		}
#endif
		if (target_sect == S_UND)
			nosect();
		if (val == 0)
			serror("bad size");
		DPRINTF(("declare %s in section %d\n", ip->i_name, target_sect));
		if ((ip->i_type & ~(S_EXTERN | S_WEAK | S_USED)) == S_UND) {
			--unresolved;
			ip->i_type = S_COMMON|target_sect|(ip->i_type&(S_EXTERN|S_WEAK|S_USED));
			ip->i_valu = val;
			new_common(ip, calign);
		} else if ((ip->i_type & ~S_USED) == (S_COMMON|target_sect|(ip->i_type&(S_EXTERN|S_WEAK)))) {
			if (ip->i_valu < val)
				ip->i_valu = val;
		} else
			serror("%s multiple declared", ip->i_name);
	}
}

void
switchsect(int sectno)
{
	sect_t *sp;

	DPRINTF(("switchsect(section %d)\n", sectno));

	if (DOTSCT != S_UND) {
		sp = &sect[DOTSCT];
		sp->s_size = DOTVAL - sp->s_base;
		DPRINTF(("switchsect(): closing section %d at %ld (pass=%d)\n", DOTSCT, sp->s_size, pass));
	}
	if (sectno == S_UND) {
		DOTSCT = S_UND;
		return;
	}
	sp = &sect[sectno];
	DOTVAL = sp->s_size + sp->s_base;
	DOTSCT = sectno;
	DPRINTF(("switchsect(): starting section %d at %ld (size=%ld,base=%ld,pass=%d)\n", DOTSCT, DOTVAL, sp->s_size, sp->s_base, pass));
}

void
align(int bytes, int padding, int maxpadding)
{
	int gap;
	sect_t *sp;
	int i;

	if (DOTSCT == S_UND)
		nosect();
	sp = &sect[DOTSCT];
	if (bytes == 0)
		bytes = ALIGNWORD;
	if (sp->s_align % (ADDR_T)bytes) {
		if ((ADDR_T)bytes % sp->s_align)
			serror("illegal alignment");
		else
			sp->s_align = (ADDR_T)bytes;
	}
	if (pass == PASS_1) {
		/*
		 * be pessimistic: biggest gap possible
		 */
		gap = bytes - 1;
	} else {
		/*
		 * calculate gap correctly;
		 * will be the same in PASS_2 and PASS_3
		 */
		if ((gap = (int)(DOTVAL % (ADDR_T)bytes)) != 0)
			gap = bytes - gap;
#ifdef THREE_PASS
		if (PASS_RELO) {
			/*
			 * keep track of gain with respect to PASS_1
			 */
			if (maxpadding && gap > maxpadding)
				gap = 0;
			sect[DOTSCT].s_gain += (ADDR_T)((bytes - 1) - gap);
		}
#endif
	}
	if (padding) {
		for (i = 0; i < gap; i++)
			emit1(padding);
	} else {
		DOTVAL += (ADDR_T)gap;
		sp->s_zero += (ADDR_T)gap;
	}
}


static void
new_common(item_t *ip, ADDR_T calign)
{
	common_t *cp;
	static int nleft = 0;
	static common_t *next;

	if (--nleft < 0) {
		next = (common_t *) malloc(MEMINCR);
		if (next == 0) {
			fatal("out of memory");
		}
		nleft += (int)(MEMINCR / sizeof (common_t));
	}
	cp = next++;
	cp->c_next = commons;
	cp->c_it = ip;
	cp->c_align = calign > 0 ? calign : ALIGNSECT;
	commons = cp;
}

item_t *
find_sect_sym(const char *name)
{
	item_t *ip = item_search_sym(name);
	if (!ip) {
		ip = item_alloc(S_UND);
		ip->i_name = remember(name);
		unresolved++;
		item_insert(ip, H_LOCAL + (hashindex % H_SIZE));
	}
	return ip;
}

void
switch_named_sect(const char *name, int type, const char *flags)
{
	newsect(find_sect_sym(name), type, flags);
}

void
ignore_ident(item_t *ip)
{
	if (pass == PASS_1 && (ip->i_type & S_SCTMASK) == S_UND) {
		ip->i_type = S_ABS;
		unresolved--;
	}
}
