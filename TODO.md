# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Enable `#define ELF`, `COMPAT_GAS` / `COMPAT_ELF`, and `mach_elf_info()` / `mach_elf_reloc()` hooks on remaining ELF-capable targets (`riscv`, `arm`, `thumb`, `68k`, `mips`, `aarch64`, `msp430`, `avr`, `xtensa`, `csky`).
- Add `movabsq $sym, %rax` (`RELO8` / `R_X86_64_64`) support in `i386/mach.c` if full 64-bit absolute code-model immediates are needed.
- Optionally emit an empty `.note.GNU-stack` (`SHT_PROGBITS`, flags `0`) section in `elf.c` (when not explicitly defined) to silence modern GNU `ld` executable-stack warnings.
- Preserve `.comm name, size, align` alignment (`optsize` in `grammar.y`) on `SHN_COMMON` symbols (`st_value`) instead of defaulting to `ALIGNSECT`.
- Target the symbol itself (rather than `STT_SECTION`) for relocations referencing `STB_WEAK` (or `STB_GLOBAL`) symbols so weak symbol overrides across object files work with `ld`.

### Core Simplifications & Cleanups
- Add standard `#ifndef` include guards to `as.h`, `error.h`, and `emitter.h`.
- Remove obsolete `strtab` linked list / `new_string()` in `symtab.c` and unused `nstrtab` / `nshstrtab` / `nrelo` globals now superseded by `obj.c`.
- Extract a shared `REL`/`RELA` relocation-emission helper in `obj.c`/`out.c` (deduplicating the pattern shared by `grammar.y:emit_data_expr()` and `i386/mach.c:emit_i386_reloc()`) before wiring up additional ELF targets.

### Mach-O Output Format
- Evaluate whether to add a minimal relocatable Mach-O (`MH_OBJECT`) output backend for Apple Silicon (`aarch64` / `x86_64`) alongside ELF, or rely on ELF + converter/linker workflows; define required load commands (`LC_SEGMENT_64`, `LC_SYMTAB`, `LC_BUILD_VERSION`) and Apple relocation types (`ARM64_RELOC_PAGE21`, `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_BRANCH26`, etc.).
- Guard all Mach-O-specific logic and directives behind `#ifdef COMPAT_MACHO` (including Apple Mach-O directives/relocations in `aarch64/` and any core Mach-O hooks).

---

## Per-Target Outstanding Work

### `aarch64`
- Add NEON element/lane forms (`v0.s[1]`, `ld1`/`st1`, `ins`/`umov`, `movi`, `addv`, `fmla`, widening/narrowing ops) and LSE `cas` if needed.

### `avr`
- Add proper AVR 22-bit relocation type (`R_AVR_CALL`) in `avr/mach.c` once ELF relocation types are supported (currently uses `RELO4` placeholder).

### `xtensa`
- Optionally enable remaining cache/MMU (`dhi`/`dhwb`/`idtlb`/etc.) and `l32e`/`s32e` instructions under `#if 0` in `xtensa/keywords.inc`.
