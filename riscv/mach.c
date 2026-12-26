#include <strings.h>

#include "as.h"
#include "error.h"

int rv64 = 0;

void
mflag(const char* flag)
{
	if (strcasecmp(flag, "64") == 0 || strcasecmp(flag, "rv64") == 0)
		rv64 = 1;
	else if (strcasecmp(flag, "32") == 0 || strcasecmp(flag, "rv32") == 0)
		rv64 = 0;
	else
		fatal("unrecognised option \"-m%s\" (use -m32 or -m64)", flag);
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

void
check_rv64(void)
{
	if (!rv64)
		serror("RV64 instruction requires -m64 or .rv64");
}

void
emit_li(int rd, int64_t val)
{
	if (!rv64 || (val >= -2147483648LL && val <= 2147483647LL)) {
		int32_t v32 = (int32_t)val;
		int32_t hi = (int32_t)((uint32_t)(v32 + 0x800) & 0xFFFFF000U);
		emit4(0x37 | RD(rd) | hi);
		emit4(0x13 | RD(rd) | RS1(rd) | IMM12I(v32 & 0xFFF));
		return;
	}

	/* 64-bit immediate synthesis: split into signed 12-bit chunks + upper bits */
	{
		int64_t lo12 = ((val & 0xFFF) ^ 0x800) - 0x800;
		int64_t rem1 = (val - lo12) >> 12;
		int64_t mid12 = ((rem1 & 0xFFF) ^ 0x800) - 0x800;
		int64_t rem2 = (rem1 - mid12) >> 12;
		int64_t hi12 = ((rem2 & 0xFFF) ^ 0x800) - 0x800;
		int64_t top28 = (rem2 - hi12) >> 12;

		if (top28 == 0) {
			emit4(0x13 | RD(rd) | RS1(0) | IMM12I(hi12 & 0xFFF));
		} else {
			if (top28 >= -2048 && top28 <= 2047) {
				emit4(0x13 | RD(rd) | RS1(0) | IMM12I(top28 & 0xFFF));
			} else {
				int32_t t32 = (int32_t)top28;
				int32_t thi = (int32_t)((uint32_t)(t32 + 0x800) & 0xFFFFF000U);
				emit4(0x37 | RD(rd) | thi);
				emit4(0x1B | RD(rd) | RS1(rd) | IMM12I(t32 & 0xFFF)); /* addiw */
			}
			emit4(0x13 | FUNC3(1) | RD(rd) | RS1(rd) | (12 << 20)); /* slli rd, rd, 12 */
			if (hi12 != 0)
				emit4(0x13 | RD(rd) | RS1(rd) | IMM12I(hi12 & 0xFFF));
		}
		emit4(0x13 | FUNC3(1) | RD(rd) | RS1(rd) | (12 << 20)); /* slli rd, rd, 12 */
		if (mid12 != 0)
			emit4(0x13 | RD(rd) | RS1(rd) | IMM12I(mid12 & 0xFFF));
		emit4(0x13 | FUNC3(1) | RD(rd) | RS1(rd) | (12 << 20)); /* slli rd, rd, 12 */
		if (lo12 != 0)
			emit4(0x13 | RD(rd) | RS1(rd) | IMM12I(lo12 & 0xFFF));
	}
}

#ifdef ELF
int
mach_elf_info(struct elf_target_info *info)
{
	info->elf_class = rv64 ? ELFCLASS64 : ELFCLASS32;
	info->elf_data = ELFDATA2LSB;
	info->e_machine = EM_RISCV;
	info->e_flags = 0;
	info->use_rela = 1;
	return 1;
}

int
mach_elf_reloc(int reltype, int is_pcrel, int size, int64_t *addend)
{
	int tag = reltype & RV_RELO_MASK;

	(void)addend;
	if (tag == RV_RELO_BRANCH) return R_RISCV_BRANCH;
	if (tag == RV_RELO_JAL)    return R_RISCV_JAL;
	if (is_pcrel) {
		if (size == 4) return R_RISCV_32_PCREL;
	} else {
		if (size == 8) return R_RISCV_64;
		if (size == 4) return R_RISCV_32;
	}
	return -1;
}
#endif
