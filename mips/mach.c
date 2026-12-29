#include "as.h"


void
mflag(const char* flag)
{
	(void)flag;
}

void
machstart(int passno)
{
	(void)passno;
}

void
machfinish(int passno)
{
	(void)passno;
}

#ifdef ELF
int
mach_elf_info(struct elf_target_info *info)
{
	info->elf_class = ELFCLASS32;
	info->elf_data = ELFDATA2LSB;
	info->e_machine = EM_MIPS;
	info->e_flags = 0;
	info->use_rela = 0;
	return 1;
}

int
mach_elf_reloc(int reltype, int is_pcrel, int size, int64_t *addend)
{
	(void)addend;
	if (is_pcrel) {
		if (size == 4) return 248; /* R_MIPS_PC32 */
		if (size == 2) return R_MIPS_PC16;
	} else {
		if (size == 4 && (reltype & RELPLT))
			return R_MIPS_26;
		if (size == 4) return R_MIPS_32;
	}
	return -1;
}
#endif
