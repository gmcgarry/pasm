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
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * Shared in-memory object-file container and serializer helpers
 * for structured object backends (ELF, future Mach-O, etc.).
 */

#include "as.h"

#ifdef OBJECT_FORMAT

#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "obj.h"

static struct obj cur_obj;
static const struct obj_format *active_fmt = NULL;

static const struct obj_format obj_formtab[] = {
#ifdef ELF
	{ "elf", elf_uses_rela, elf_write },
#endif
	{ NULL, NULL, NULL }
};

static const struct obj_format *
find_obj_format(const char *fmt)
{
	size_t i;

	if (!fmt)
		return NULL;
	for (i = 0; obj_formtab[i].name != NULL; i++) {
		if (strcmp(obj_formtab[i].name, fmt) == 0)
			return &obj_formtab[i];
	}
	return NULL;
}

int
obj_format_exists(const char *fmt)
{
	return find_obj_format(fmt) != NULL;
}

int
obj_is_active(void)
{
	return active_fmt != NULL;
}

int
obj_uses_rela(void)
{
	if (!active_fmt || !active_fmt->uses_rela)
		return 0;
	return active_fmt->uses_rela();
}

static void
obj_free_all(void)
{
	int i;

	for (i = 0; i < SECTMAX; i++) {
		free(cur_obj.sects[i].data);
		free(cur_obj.sects[i].relos);
	}
	free(cur_obj.syms);
	memset(&cur_obj, 0, sizeof(cur_obj));
}

void
obj_start(const char *fmt)
{
	obj_free_all();
	active_fmt = find_obj_format(fmt);
	if (!active_fmt)
		fatal("unknown object format \"%s\"", fmt ? fmt : "");
}

void
obj_emit1(int sectno, int byte)
{
	struct obj_sect *os;

	if (sectno <= 0 || sectno >= SECTMAX)
		fatal("invalid section %d", sectno);
	os = &cur_obj.sects[sectno];
	if (os->len >= os->cap) {
		size_t ncap = os->cap ? os->cap * 2 : 256;
		uint8_t *nbuf = (uint8_t *)realloc(os->data, ncap);
		if (!nbuf)
			fatal("out of memory");
		os->data = nbuf;
		os->cap = ncap;
	}
	os->data[os->len++] = (uint8_t)(byte & 0xff);
}

void
obj_add_relo(int sectno, ADDR_T offset, ADDR_T sym_ref, const char *sym_name, int is_sect, int reltype, int64_t addend)
{
	struct obj_sect *os;
	struct obj_relo *r;

	if (sectno <= 0 || sectno >= SECTMAX)
		fatal("invalid relocation section %d", sectno);
	os = &cur_obj.sects[sectno];
	if (os->nrelos >= os->relo_cap) {
		size_t ncap = os->relo_cap ? os->relo_cap * 2 : 32;
		struct obj_relo *nbuf = (struct obj_relo *)realloc(os->relos, ncap * sizeof(*nbuf));
		if (!nbuf)
			fatal("out of memory");
		os->relos = nbuf;
		os->relo_cap = ncap;
	}
	r = &os->relos[os->nrelos++];
	r->offset = offset;
	r->sym_ref = sym_ref;
	r->sym_name = sym_name;
	r->is_sect = is_sect;
	r->reltype = reltype;
	r->addend = addend;
}

void
obj_add_sym(int handle, const char *name, int type, VALUE_T valu, VALUE_T size)
{
	struct obj_sym *sym;

	if (cur_obj.nsyms >= cur_obj.sym_cap) {
		size_t ncap = cur_obj.sym_cap ? cur_obj.sym_cap * 2 : 64;
		struct obj_sym *nbuf = (struct obj_sym *)realloc(cur_obj.syms, ncap * sizeof(*nbuf));
		if (!nbuf)
			fatal("out of memory");
		cur_obj.syms = nbuf;
		cur_obj.sym_cap = ncap;
	}
	sym = &cur_obj.syms[cur_obj.nsyms++];
	sym->handle = handle;
	sym->name = name;
	sym->type = type;
	sym->valu = valu;
	sym->size = size;
}

void
obj_set_sym_size(const char *name, VALUE_T size)
{
	size_t i;

	if (!name)
		return;
	for (i = cur_obj.nsyms; i > 0; i--) {
		struct obj_sym *sym = &cur_obj.syms[i - 1];
		if (sym->name && strcmp(sym->name, name) == 0 &&
		    (sym->type & S_TYPEMASK) != S_SECTION) {
			sym->size = size;
			return;
		}
	}
}

void
obj_finish(const char *path)
{
	const struct obj_format *fmt = active_fmt;

	active_fmt = NULL;
	if (fmt && nerrors == 0) {
		if (fmt->write_file(path, &cur_obj) != 0)
			fatal("failed writing %s output to %s", fmt->name, path);
	}
	obj_free_all();
}

/* ---------- Shared string table ---------- */

void
obj_strtab_init(struct obj_strtab *st)
{
	st->cap = 256;
	st->buf = (char *)malloc(st->cap);
	if (!st->buf)
		fatal("out of memory");
	st->buf[0] = '\0';
	st->len = 1;
}

uint32_t
obj_strtab_add(struct obj_strtab *st, const char *s)
{
	size_t n;
	uint32_t off;

	if (!s || *s == '\0')
		return 0;
	n = strlen(s) + 1;
	if (st->len + n > st->cap) {
		size_t ncap = st->cap ? st->cap * 2 : 256;
		char *nbuf;
		while (ncap < st->len + n)
			ncap *= 2;
		nbuf = (char *)realloc(st->buf, ncap);
		if (!nbuf)
			fatal("out of memory");
		st->buf = nbuf;
		st->cap = ncap;
	}
	off = (uint32_t)st->len;
	memcpy(st->buf + st->len, s, n);
	st->len += n;
	return off;
}

void
obj_strtab_free(struct obj_strtab *st)
{
	free(st->buf);
	st->buf = NULL;
	st->len = 0;
	st->cap = 0;
}

/* ---------- Shared symbol partitioning ---------- */

static int
sym_bucket(const struct obj_sym *s)
{
	int stype = s->type & S_TYPEMASK;
	int sct = s->type & S_SCTMASK;

	/* 0: STT_FILE, 1: STT_SECTION, 2: other local, 3: ext def/common, 4: ext undef */
	if (stype == S_FILE)
		return 0;
	if (stype == S_SECTION)
		return 1;
	if ((s->type & (S_EXTERN | S_WEAK)) == 0)
		return 2;
	if (sct == S_UND && stype != S_COMMON)
		return 4;
	return 3;
}

void
obj_partition_syms(const struct obj *obj, struct obj_symorder *so)
{
	size_t i, pos = 0;
	int b, maxh = 0;

	memset(so, 0, sizeof(*so));
	if (obj->nsyms == 0)
		return;

	so->order = (size_t *)malloc(obj->nsyms * sizeof(*so->order));
	if (!so->order)
		fatal("out of memory");

	for (i = 0; i < obj->nsyms; i++) {
		if (obj->syms[i].handle > maxh)
			maxh = obj->syms[i].handle;
	}
	so->max_handle = maxh;
	so->handle_map = (int *)calloc((size_t)(maxh + 1), sizeof(int));
	if (!so->handle_map)
		fatal("out of memory");

	for (b = 0; b <= 4; b++) {
		for (i = 0; i < obj->nsyms; i++) {
			if (sym_bucket(&obj->syms[i]) != b)
				continue;
			so->order[pos] = i;
			/* 1-based index (index 0 is reserved for null symbol in ELF) */
			if (obj->syms[i].handle > 0 && obj->syms[i].handle <= maxh)
				so->handle_map[obj->syms[i].handle] = (int)(pos + 1);
			if ((obj->syms[i].type & S_TYPEMASK) == S_SECTION) {
				int sct = obj->syms[i].type & S_SCTMASK;
				if (sct > 0 && sct < SECTMAX)
					so->sect_map[sct] = (int)(pos + 1);
			}
			pos++;
			if (b <= 2)
				so->nlocal++;
			else if (b == 3)
				so->nextdef++;
			else
				so->nundef++;
		}
	}
	so->count = pos;
}

void
obj_symorder_free(struct obj_symorder *so)
{
	free(so->order);
	free(so->handle_map);
	memset(so, 0, sizeof(*so));
}

/* ---------- Shared binary writers ---------- */

uint64_t
obj_align_up(uint64_t val, uint64_t align)
{
	if (align <= 1)
		return val;
	return (val + align - 1) & ~(align - 1);
}

void
obj_write_bytes(FILE *fp, const void *buf, size_t n)
{
	if (n == 0)
		return;
	if (fwrite(buf, 1, n, fp) != n)
		fatal("write error");
}

void
obj_write_zeros(FILE *fp, size_t n)
{
	static const uint8_t zeros[64];

	while (n > 0) {
		size_t chunk = n > sizeof(zeros) ? sizeof(zeros) : n;
		obj_write_bytes(fp, zeros, chunk);
		n -= chunk;
	}
}

void
obj_put16(FILE *fp, uint16_t v, int is_be)
{
	uint8_t b[2];

	if (is_be) {
		b[0] = (uint8_t)(v >> 8);
		b[1] = (uint8_t)v;
	} else {
		b[0] = (uint8_t)v;
		b[1] = (uint8_t)(v >> 8);
	}
	obj_write_bytes(fp, b, 2);
}

void
obj_put32(FILE *fp, uint32_t v, int is_be)
{
	uint8_t b[4];

	if (is_be) {
		b[0] = (uint8_t)(v >> 24);
		b[1] = (uint8_t)(v >> 16);
		b[2] = (uint8_t)(v >> 8);
		b[3] = (uint8_t)v;
	} else {
		b[0] = (uint8_t)v;
		b[1] = (uint8_t)(v >> 8);
		b[2] = (uint8_t)(v >> 16);
		b[3] = (uint8_t)(v >> 24);
	}
	obj_write_bytes(fp, b, 4);
}

void
obj_put64(FILE *fp, uint64_t v, int is_be)
{
	uint8_t b[8];

	if (is_be) {
		b[0] = (uint8_t)(v >> 56);
		b[1] = (uint8_t)(v >> 48);
		b[2] = (uint8_t)(v >> 40);
		b[3] = (uint8_t)(v >> 32);
		b[4] = (uint8_t)(v >> 24);
		b[5] = (uint8_t)(v >> 16);
		b[6] = (uint8_t)(v >> 8);
		b[7] = (uint8_t)v;
	} else {
		b[0] = (uint8_t)v;
		b[1] = (uint8_t)(v >> 8);
		b[2] = (uint8_t)(v >> 16);
		b[3] = (uint8_t)(v >> 24);
		b[4] = (uint8_t)(v >> 32);
		b[5] = (uint8_t)(v >> 40);
		b[6] = (uint8_t)(v >> 48);
		b[7] = (uint8_t)(v >> 56);
	}
	obj_write_bytes(fp, b, 8);
}

#else

/* Keep translation unit non-empty for ISO C when OBJECT_FORMAT is disabled */
typedef int obj_unused_t;

#endif /* OBJECT_FORMAT */
