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

#ifndef OBJ_H
#define OBJ_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef OBJECT_FORMAT

struct obj_relo {
	ADDR_T		 offset;	/* byte offset within section */
	ADDR_T		 sym_ref;	/* sym handle (!is_sect) or sectno (is_sect) */
	const char	*sym_name;	/* optional named symbol target (e.g. STB_WEAK) */
	int		 is_sect;	/* 1 = section symbol, 0 = symbol handle */
	int		 reltype;	/* RELO1/2/4/8 | RELPC | RELBR | RELWR */
	int64_t		 addend;	/* explicit addend (RELA / Mach-O) */
};

struct obj_sym {
	int		 handle;	/* 1-based Pass-2/3 nsymb handle */
	const char	*name;		/* symbol name (NULL if unnamed) */
	int		 type;		/* S_SCTMASK | S_TYPEMASK | S_EXTERN | S_WEAK */
	VALUE_T		 valu;		/* offset, absolute value, or common size */
	VALUE_T		 size;		/* symbol size (.size) */
};

struct obj_sect {
	uint8_t		*data;
	size_t		 len;
	size_t		 cap;
	struct obj_relo	*relos;
	size_t		 nrelos;
	size_t		 relo_cap;
};

struct obj {
	struct obj_sect	 sects[SECTMAX];
	struct obj_sym	*syms;
	size_t		 nsyms;
	size_t		 sym_cap;
};

/* Growable NUL-terminated string table (reused for .strtab, .shstrtab, Mach-O) */
struct obj_strtab {
	char	*buf;
	size_t	 len;
	size_t	 cap;
};

/* Partitioned symbol table: [0..nlocal-1] local, [nlocal..nlocal+nextdef-1] ext def, rest undef */
struct obj_symorder {
	size_t	*order;		/* indices into obj->syms */
	size_t	 count;
	size_t	 nlocal;	/* count of local symbols (ELF sh_info after null) */
	size_t	 nextdef;	/* count of defined external/weak symbols */
	size_t	 nundef;	/* count of undefined external symbols */
	int	*handle_map;	/* handle -> final 1-based symtab index */
	int	 max_handle;
	int	 sect_map[SECTMAX]; /* sectno -> final 1-based symtab index */
};

struct obj_format {
	const char *name;
	int (*uses_rela)(void);
	int (*write_file)(const char *path, const struct obj *obj);
};

/* Lifecycle & Pass-3 collection */
int	 obj_format_exists(const char *fmt);
int	 obj_is_active(void);
int	 obj_uses_rela(void);
void	 obj_start(const char *fmt);
void	 obj_emit1(int sectno, int byte);
void	 obj_add_relo(int sectno, ADDR_T offset, ADDR_T sym_ref, const char *sym_name, int is_sect, int reltype, int64_t addend);
void	 obj_add_sym(int handle, const char *name, int type, VALUE_T valu, VALUE_T size);
void	 obj_set_sym_size(const char *name, VALUE_T size);
void	 obj_finish(const char *path);

/* Shared serializer utilities */
void	 obj_strtab_init(struct obj_strtab *st);
uint32_t obj_strtab_add(struct obj_strtab *st, const char *s);
void	 obj_strtab_free(struct obj_strtab *st);

void	 obj_partition_syms(const struct obj *obj, struct obj_symorder *so);
void	 obj_symorder_free(struct obj_symorder *so);

uint64_t obj_align_up(uint64_t val, uint64_t align);
void	 obj_put16(FILE *fp, uint16_t v, int is_be);
void	 obj_put32(FILE *fp, uint32_t v, int is_be);
void	 obj_put64(FILE *fp, uint64_t v, int is_be);
void	 obj_write_bytes(FILE *fp, const void *buf, size_t n);
void	 obj_write_zeros(FILE *fp, size_t n);

#ifdef ELF
int	 elf_uses_rela(void);
int	 elf_write(const char *path, const struct obj *obj);
#endif

#endif /* OBJECT_FORMAT */

#endif /* OBJ_H */
