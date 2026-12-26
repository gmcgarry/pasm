#include <assert.h>
#include <stddef.h>

#include "as.h"
#include "error.h"
#include "obj.h"

int nsymb = 1;

void
newsymb_sized(const char *name, int type, VALUE_T valu, VALUE_T size)
{
	int handle;

	if (name && *name == '\0')
		name = NULL;
	assert(PASS_SYMB);
	handle = nsymb++;
	if (pass != PASS_3)
		return;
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
