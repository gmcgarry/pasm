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
 * Minimal relocatable ELF32 / ELF64 (ET_REL) writer.
 * Compiled only on targets that define ELF in <arch>/machdef.h.
 */

#include "as.h"

#ifdef ELF

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "obj.h"

extern int nsect;

int
elf_uses_rela(void)
{
	struct elf_target_info info;

	memset(&info, 0, sizeof(info));
	if (!mach_elf_info(&info))
		return 0;
	return info.use_rela;
}

static void
write_ehdr(FILE *fp, const struct elf_target_info *info, int is64, int is_be,
	   uint64_t shoff, uint16_t shnum, uint16_t shstrndx)
{
	uint8_t ident[EI_NIDENT];

	memset(ident, 0, sizeof(ident));
	ident[EI_MAG0] = ELFMAG0;
	ident[EI_MAG1] = ELFMAG1;
	ident[EI_MAG2] = ELFMAG2;
	ident[EI_MAG3] = ELFMAG3;
	ident[EI_CLASS] = (uint8_t)info->elf_class;
	ident[EI_DATA] = (uint8_t)info->elf_data;
	ident[EI_VERSION] = EV_CURRENT;
	ident[EI_OSABI] = ELFOSABI_NONE;

	obj_write_bytes(fp, ident, sizeof(ident));
	obj_put16(fp, ET_REL, is_be);
	obj_put16(fp, (uint16_t)info->e_machine, is_be);
	obj_put32(fp, EV_CURRENT, is_be);
	if (is64) {
		obj_put64(fp, 0, is_be);		/* e_entry */
		obj_put64(fp, 0, is_be);		/* e_phoff */
		obj_put64(fp, shoff, is_be);		/* e_shoff */
	} else {
		obj_put32(fp, 0, is_be);		/* e_entry */
		obj_put32(fp, 0, is_be);		/* e_phoff */
		obj_put32(fp, (uint32_t)shoff, is_be);	/* e_shoff */
	}
	obj_put32(fp, (uint32_t)info->e_flags, is_be);
	obj_put16(fp, is64 ? 64 : 52, is_be);		/* e_ehsize */
	obj_put16(fp, 0, is_be);			/* e_phentsize */
	obj_put16(fp, 0, is_be);			/* e_phnum */
	obj_put16(fp, is64 ? 64 : 40, is_be);		/* e_shentsize */
	obj_put16(fp, shnum, is_be);
	obj_put16(fp, shstrndx, is_be);
}

static void
write_shdr(FILE *fp, int is64, int is_be, uint32_t name, uint32_t type,
	   uint64_t flags, uint64_t addr, uint64_t offset, uint64_t size,
	   uint32_t link, uint32_t info, uint64_t addralign, uint64_t entsize)
{
	obj_put32(fp, name, is_be);
	obj_put32(fp, type, is_be);
	if (is64) {
		obj_put64(fp, flags, is_be);
		obj_put64(fp, addr, is_be);
		obj_put64(fp, offset, is_be);
		obj_put64(fp, size, is_be);
		obj_put32(fp, link, is_be);
		obj_put32(fp, info, is_be);
		obj_put64(fp, addralign, is_be);
		obj_put64(fp, entsize, is_be);
	} else {
		obj_put32(fp, (uint32_t)flags, is_be);
		obj_put32(fp, (uint32_t)addr, is_be);
		obj_put32(fp, (uint32_t)offset, is_be);
		obj_put32(fp, (uint32_t)size, is_be);
		obj_put32(fp, link, is_be);
		obj_put32(fp, info, is_be);
		obj_put32(fp, (uint32_t)addralign, is_be);
		obj_put32(fp, (uint32_t)entsize, is_be);
	}
}

static void
write_sym(FILE *fp, int is64, int is_be, uint32_t name, uint8_t info,
	  uint8_t other, uint16_t shndx, uint64_t value, uint64_t size)
{
	if (is64) {
		obj_put32(fp, name, is_be);
		obj_write_bytes(fp, &info, 1);
		obj_write_bytes(fp, &other, 1);
		obj_put16(fp, shndx, is_be);
		obj_put64(fp, value, is_be);
		obj_put64(fp, size, is_be);
	} else {
		obj_put32(fp, name, is_be);
		obj_put32(fp, (uint32_t)value, is_be);
		obj_put32(fp, (uint32_t)size, is_be);
		obj_write_bytes(fp, &info, 1);
		obj_write_bytes(fp, &other, 1);
		obj_put16(fp, shndx, is_be);
	}
}

static void
write_relo(FILE *fp, int is64, int is_be, int use_rela,
	   uint64_t offset, uint32_t symidx, uint32_t rtype, int64_t addend)
{
	if (is64) {
		uint64_t rinfo = ELF64_R_INFO((uint64_t)symidx, (uint64_t)rtype);
		obj_put64(fp, offset, is_be);
		obj_put64(fp, rinfo, is_be);
		if (use_rela)
			obj_put64(fp, (uint64_t)addend, is_be);
	} else {
		uint32_t rinfo = ELF32_R_INFO(symidx, rtype);
		obj_put32(fp, (uint32_t)offset, is_be);
		obj_put32(fp, rinfo, is_be);
		if (use_rela)
			obj_put32(fp, (uint32_t)(int32_t)addend, is_be);
	}
}

struct elf_shinfo {
	uint32_t sh_name;
	uint32_t sh_type;
	uint64_t sh_flags;
	uint64_t sh_offset;
	uint64_t sh_size;
	uint32_t sh_link;
	uint32_t sh_info;
	uint64_t sh_addralign;
	uint64_t sh_entsize;
};

int
elf_write(const char *path, const struct obj *obj)
{
	struct elf_target_info info;
	struct obj_symorder so;
	struct obj_strtab strtab, shstrtab;
	struct elf_shinfo shdrs[SECTMAX * 2 + 8];
	int rela_sect_for[SECTMAX];
	int num_user, nsh = 1;
	int symtab_shndx, strtab_shndx, shstrtab_shndx;
	int is64, is_be, use_rela;
	uint64_t word_align, rel_entsize, sym_entsize, off, shoff;
	uint32_t *sym_name_offs = NULL;
	FILE *fp;
	int i;
	size_t k;

	memset(&info, 0, sizeof(info));
	if (!mach_elf_info(&info))
		fatal("ELF output not supported for this target");

	is64 = (info.elf_class == ELFCLASS64);
	is_be = (info.elf_data == ELFDATA2MSB);
	use_rela = info.use_rela;
	word_align = is64 ? 8 : 4;
	rel_entsize = is64 ? (use_rela ? 24 : 16) : (use_rela ? 12 : 8);
	sym_entsize = is64 ? 24 : 16;

	/* Handle bare assembly without explicit .text/.sect */
	num_user = nsect - 1;
	if (num_user == 0 && (sect[1].s_size > 0 || obj->sects[1].len > 0))
		num_user = 1;

	obj_strtab_init(&strtab);
	obj_strtab_init(&shstrtab);
	obj_partition_syms(obj, &so);

	/* Pre-populate .strtab for all symbols in final sorted order */
	if (so.count > 0) {
		sym_name_offs = (uint32_t *)calloc(so.count, sizeof(uint32_t));
		if (!sym_name_offs)
			fatal("out of memory");
		for (k = 0; k < so.count; k++) {
			const struct obj_sym *s = &obj->syms[so.order[k]];
			if ((s->type & S_TYPEMASK) == S_SECTION)
				sym_name_offs[k] = 0;
			else
				sym_name_offs[k] = obj_strtab_add(&strtab, s->name);
		}
	}

	memset(shdrs, 0, sizeof(shdrs));
	memset(rela_sect_for, 0, sizeof(rela_sect_for));

	/* 1. User sections [1 .. num_user] */
	{
		int has_gnu_stack = 0;

		for (i = 1; i <= num_user; i++) {
			const sect_t *sp = &sect[i];
			const char *sname = sp->s_item ? sp->s_item->i_name : ".text";
			uint32_t stype = sp->s_type ? (uint32_t)sp->s_type : SHT_PROGBITS;
			uint64_t sflags = sp->s_item ? (uint64_t)sp->s_eflags : (SHF_ALLOC | SHF_EXECINSTR);
			uint64_t salign = sp->s_align > 0 ? (uint64_t)sp->s_align : 1;
			uint64_t ssize = (uint64_t)sp->s_size + (uint64_t)sp->s_comm;

			if (strcmp(sname, ".note.GNU-stack") == 0)
				has_gnu_stack = 1;
			if (obj->sects[i].len > ssize)
				ssize = (uint64_t)obj->sects[i].len;

			shdrs[nsh].sh_name = obj_strtab_add(&shstrtab, sname);
			shdrs[nsh].sh_type = stype;
			shdrs[nsh].sh_flags = sflags;
			shdrs[nsh].sh_size = ssize;
			shdrs[nsh].sh_addralign = salign;
			shdrs[nsh].sh_entsize = (uint64_t)sp->s_entsize;
			nsh++;
		}
		if (!has_gnu_stack) {
			shdrs[nsh].sh_name = obj_strtab_add(&shstrtab, ".note.GNU-stack");
			shdrs[nsh].sh_type = SHT_PROGBITS;
			shdrs[nsh].sh_flags = 0;
			shdrs[nsh].sh_size = 0;
			shdrs[nsh].sh_addralign = 1;
			nsh++;
		}
	}

	/* 2. Per-section relocation tables */
	for (i = 1; i <= num_user; i++) {
		char rname[NAMEMAX + 8];
		const char *sname;

		if (obj->sects[i].nrelos == 0)
			continue;
		sname = sect[i].s_item ? sect[i].s_item->i_name : ".text";
		snprintf(rname, sizeof(rname), "%s%s", use_rela ? ".rela" : ".rel", sname);
		rela_sect_for[i] = nsh;
		shdrs[nsh].sh_name = obj_strtab_add(&shstrtab, rname);
		shdrs[nsh].sh_type = use_rela ? SHT_RELA : SHT_REL;
		shdrs[nsh].sh_flags = SHF_INFO_LINK;
		shdrs[nsh].sh_size = (uint64_t)obj->sects[i].nrelos * rel_entsize;
		shdrs[nsh].sh_info = (uint32_t)i;
		shdrs[nsh].sh_addralign = word_align;
		shdrs[nsh].sh_entsize = rel_entsize;
		nsh++;
	}

	/* 3. .symtab, .strtab, .shstrtab */
	symtab_shndx = nsh++;
	strtab_shndx = nsh++;
	shstrtab_shndx = nsh++;

	shdrs[symtab_shndx].sh_name = obj_strtab_add(&shstrtab, ".symtab");
	shdrs[symtab_shndx].sh_type = SHT_SYMTAB;
	shdrs[symtab_shndx].sh_size = (uint64_t)(so.count + 1) * sym_entsize;
	shdrs[symtab_shndx].sh_link = (uint32_t)strtab_shndx;
	shdrs[symtab_shndx].sh_info = (uint32_t)(so.nlocal + 1);
	shdrs[symtab_shndx].sh_addralign = word_align;
	shdrs[symtab_shndx].sh_entsize = sym_entsize;

	shdrs[strtab_shndx].sh_name = obj_strtab_add(&shstrtab, ".strtab");
	shdrs[strtab_shndx].sh_type = SHT_STRTAB;
	shdrs[strtab_shndx].sh_size = (uint64_t)strtab.len;
	shdrs[strtab_shndx].sh_addralign = 1;

	shdrs[shstrtab_shndx].sh_name = obj_strtab_add(&shstrtab, ".shstrtab");
	shdrs[shstrtab_shndx].sh_type = SHT_STRTAB;
	shdrs[shstrtab_shndx].sh_size = (uint64_t)shstrtab.len;
	shdrs[shstrtab_shndx].sh_addralign = 1;

	/* Patch sh_link on relocation sections now that symtab_shndx is known */
	for (i = 1; i <= num_user; i++) {
		if (rela_sect_for[i] > 0)
			shdrs[rela_sect_for[i]].sh_link = (uint32_t)symtab_shndx;
	}

	/* 4. Compute file offsets */
	off = is64 ? 64 : 52;
	for (i = 1; i < nsh; i++) {
		if (shdrs[i].sh_type == SHT_NOBITS) {
			shdrs[i].sh_offset = off;
			continue;
		}
		off = obj_align_up(off, shdrs[i].sh_addralign);
		shdrs[i].sh_offset = off;
		off += shdrs[i].sh_size;
	}
	shoff = obj_align_up(off, word_align);

	/* 5. Write file sequentially */
	fp = fopen(path, "wb");
	if (!fp) {
		free(sym_name_offs);
		obj_symorder_free(&so);
		obj_strtab_free(&strtab);
		obj_strtab_free(&shstrtab);
		return -1;
	}

	write_ehdr(fp, &info, is64, is_be, shoff, (uint16_t)nsh, (uint16_t)shstrtab_shndx);
	off = is64 ? 64 : 52;

	/* User section contents */
	for (i = 1; i <= num_user; i++) {
		if (shdrs[i].sh_type == SHT_NOBITS)
			continue;
		if (shdrs[i].sh_offset > off) {
			obj_write_zeros(fp, (size_t)(shdrs[i].sh_offset - off));
			off = shdrs[i].sh_offset;
		}
		if (obj->sects[i].len > 0)
			obj_write_bytes(fp, obj->sects[i].data, obj->sects[i].len);
		if (shdrs[i].sh_size > (uint64_t)obj->sects[i].len)
			obj_write_zeros(fp, (size_t)(shdrs[i].sh_size - (uint64_t)obj->sects[i].len));
		off += shdrs[i].sh_size;
	}

	/* Relocation sections */
	for (i = 1; i <= num_user; i++) {
		int rsh = rela_sect_for[i];
		if (rsh == 0)
			continue;
		if (shdrs[rsh].sh_offset > off) {
			obj_write_zeros(fp, (size_t)(shdrs[rsh].sh_offset - off));
			off = shdrs[rsh].sh_offset;
		}
		for (k = 0; k < obj->sects[i].nrelos; k++) {
			const struct obj_relo *r = &obj->sects[i].relos[k];
			int64_t addend = r->addend;
			uint32_t symidx = 0;
			int rtype;

			if (r->sym_name != NULL) {
				size_t j;
				for (j = 0; j < so.count; j++) {
					const struct obj_sym *s = &obj->syms[so.order[j]];
					if (s->name && strcmp(s->name, r->sym_name) == 0 &&
					    (s->type & S_TYPEMASK) != S_SECTION) {
						symidx = (uint32_t)(j + 1);
						break;
					}
				}
			} else if (r->is_sect) {
				if (r->sym_ref > 0 && r->sym_ref < SECTMAX)
					symidx = (uint32_t)so.sect_map[r->sym_ref];
			} else if (r->sym_ref > 0 && (int)r->sym_ref <= so.max_handle) {
				symidx = (uint32_t)so.handle_map[r->sym_ref];
			}

			rtype = mach_elf_reloc(r->reltype,
					       (r->reltype & RELPC) != 0,
					       r->reltype & RELSIZE_MASK,
					       &addend);
			if (rtype < 0)
				serror("unsupported ELF relocation type 0x%x", r->reltype);
			else
				write_relo(fp, is64, is_be, use_rela,
					   (uint64_t)r->offset, symidx, (uint32_t)rtype, addend);
		}
		off += shdrs[rsh].sh_size;
	}

	/* .symtab */
	if (shdrs[symtab_shndx].sh_offset > off) {
		obj_write_zeros(fp, (size_t)(shdrs[symtab_shndx].sh_offset - off));
		off = shdrs[symtab_shndx].sh_offset;
	}
	/* Null symbol (index 0) */
	write_sym(fp, is64, is_be, 0, 0, 0, SHN_UNDEF, 0, 0);
	for (k = 0; k < so.count; k++) {
		const struct obj_sym *s = &obj->syms[so.order[k]];
		int stype = s->type & S_TYPEMASK;
		int sct = s->type & S_SCTMASK;
		uint8_t bind, etype;
		uint16_t shndx;
		uint64_t sval = (uint64_t)s->valu;
		uint64_t ssz = (uint64_t)s->size;

		if (s->type & S_WEAK)
			bind = STB_WEAK;
		else if (s->type & S_EXTERN)
			bind = STB_GLOBAL;
		else
			bind = STB_LOCAL;

		switch (stype) {
		case S_SECTION: etype = STT_SECTION; break;
		case S_FILE:    etype = STT_FILE; break;
		case S_FUNC:    etype = STT_FUNC; break;
		case S_OBJECT:  etype = STT_OBJECT; break;
		default:        etype = STT_NOTYPE; break;
		}

		if (stype == S_COMMON) {
			shndx = SHN_COMMON;
			sval = s->valu ? (uint64_t)s->valu : ALIGNSECT;
			ssz = (uint64_t)s->size;
		} else if (stype == S_FILE || sct == S_ABS) {
			shndx = SHN_ABS;
		} else if (sct == S_UND) {
			shndx = SHN_UNDEF;
		} else {
			shndx = (uint16_t)sct;
		}

		write_sym(fp, is64, is_be, sym_name_offs[k],
			  (uint8_t)ELF64_ST_INFO(bind, etype), 0, shndx, sval, ssz);
	}
	off += shdrs[symtab_shndx].sh_size;

	/* .strtab */
	if (shdrs[strtab_shndx].sh_offset > off) {
		obj_write_zeros(fp, (size_t)(shdrs[strtab_shndx].sh_offset - off));
		off = shdrs[strtab_shndx].sh_offset;
	}
	obj_write_bytes(fp, strtab.buf, strtab.len);
	off += shdrs[strtab_shndx].sh_size;

	/* .shstrtab */
	if (shdrs[shstrtab_shndx].sh_offset > off) {
		obj_write_zeros(fp, (size_t)(shdrs[shstrtab_shndx].sh_offset - off));
		off = shdrs[shstrtab_shndx].sh_offset;
	}
	obj_write_bytes(fp, shstrtab.buf, shstrtab.len);
	off += shdrs[shstrtab_shndx].sh_size;

	/* Section header table */
	if (shoff > off)
		obj_write_zeros(fp, (size_t)(shoff - off));
	for (i = 0; i < nsh; i++) {
		write_shdr(fp, is64, is_be,
			   shdrs[i].sh_name, shdrs[i].sh_type, shdrs[i].sh_flags,
			   0, shdrs[i].sh_offset, shdrs[i].sh_size,
			   shdrs[i].sh_link, shdrs[i].sh_info,
			   shdrs[i].sh_addralign, shdrs[i].sh_entsize);
	}

	if (fclose(fp) != 0)
		fatal("write error closing %s", path);

	free(sym_name_offs);
	obj_symorder_free(&so);
	obj_strtab_free(&strtab);
	obj_strtab_free(&shstrtab);
	return 0;
}

#else

/* Keep translation unit non-empty for ISO C when ELF is disabled */
typedef int elf_unused_t;

#endif /* ELF */
