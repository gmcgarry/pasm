#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "as.h"
#include "error.h"
#include "obj.h"

int nsymb = 1;
int nstrtab = 0;
int nshstrtab = 0;

struct strtab {
	struct strtab *next;
	char buf[MEMINCR];
	int nleft;
};
typedef struct strtab strtab_t;

strtab_t _strtab = { NULL, { 0 }, MEMINCR };
strtab_t *strtab = &_strtab;
static char *p = _strtab.buf;

long
new_string(const char *s)
{
	long r = 0;

	if (s) {
		size_t len = strlen(s) + 1;
		if (len > MEMINCR)
			fatal("string too long for string table");
		r = nstrtab;
		if (pass == PASS_3) {
			if ((int)len > strtab->nleft) {
				strtab_t *n = (strtab_t *)malloc(sizeof(strtab_t));
				if (n == NULL)
					fatal("out of memory");
				n->nleft = MEMINCR;
				n->next = strtab;
				strtab = n;
				p = strtab->buf;
			}
			memcpy(p, s, len);
			p += len;
			strtab->nleft -= (int)len;
		}
		nstrtab += (int)len;
	}

	return r;
}

void
newsymb_sized(const char *name, int type, VALUE_T valu, VALUE_T size)
{
	int handle;

	if (name && *name == '\0')
		name = NULL;
	assert(PASS_SYMB);
	handle = nsymb++;
	if (pass != PASS_3) {
		new_string(name);
		return;
	}
#ifdef OBJECT_FORMAT
	if (obj_is_active()) {
		obj_add_sym(handle, name, type, valu, size);
		return;
	}
#endif
	(void)handle;
	(void)type;
	(void)valu;
	(void)size;
}

void
newsymb(const char *name, int type, VALUE_T valu)
{
	newsymb_sized(name, type, valu, 0);
}
