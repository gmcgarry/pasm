# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Enable `#define ELF`, `COMPAT_GAS` / `COMPAT_ELF`, and `mach_elf_info()` / `mach_elf_reloc()` hooks on remaining ELF-capable targets (`riscv`, `arm`, `thumb`, `68k`, `mips`, `msp430`, `avr`, `xtensa`, `csky`).
- Add `movabsq $sym, %rax` (`RELO8` / `R_X86_64_64`) and `sym@GOTPCREL(%rip)` (`R_X86_64_GOTPCREL`) support in `i386/mach.c` for full 64-bit / PIE code-model compatibility.
- Add PIC/PIE GOT relocation modifiers on `aarch64` (`:got:sym` -> `R_AARCH64_ADR_GOT_PAGE`, `:got_lo12:sym` -> `R_AARCH64_LD64_GOT_LO12_NC`) for linking PIE Linux binaries without `-no-pie`.
- Review `.word` width (`WORDSIZE = 2` vs. 4) on 32/64-bit RISC GAS targets (`aarch64`, `arm`, `riscv`, `mips`) where GNU `as` treats `.word` as 32-bit and `.hword`/`.short` as 16-bit.
- Optionally emit an empty `.note.GNU-stack` (`SHT_PROGBITS`, flags `0`) section in `elf.c` (when not explicitly defined) to silence modern GNU `ld` executable-stack warnings.
- Preserve `.comm name, size, align` alignment (`optsize` in `grammar.y`) on `SHN_COMMON` symbols (`st_value`) instead of defaulting to `ALIGNSECT`.
- Target the symbol itself (rather than `STT_SECTION`) for relocations referencing `STB_WEAK` (or `STB_GLOBAL`) symbols so weak symbol overrides across object files work with `ld`.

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
- Prune unused `%token` declarations and `#if 0 imm8_x8` from `xtensa/tokens.inc`.
