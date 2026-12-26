# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Implement a minimal relocatable ELF32/ELF64 (`ET_REL`) backend (building on or replacing `elf.c`) supporting `.text`, `.data`, `.rodata`, `.bss`, `.symtab`, `.strtab`, `.shstrtab`, and `.rela.*`/`.rel.*`, verified end-to-end with `pasm-i386 -F elf` + `readelf`/`objdump`/host `ld`.
- Add 64-bit relocation support (`RELO8` in `as.h` / `reloc.c`) for 64-bit targets (e.g., x86-64 `.quad sym` and `movabsq $sym, %rax`).
- Add GAS/GCC directive compatibility gated behind ELF/target macros (`COMPAT_ELF` or per-target where appropriate): `.globl`, `.string`, standalone `.text`/`.data`/`.bss`/`.rodata`, `.section name,"flags",@type`, `.type`, `.size`, `.file`, and `.ident`.

### Mach-O Output Format
- Evaluate whether to add a minimal relocatable Mach-O (`MH_OBJECT`) output backend for Apple Silicon (`aarch64` / `x86_64`) alongside ELF, or rely on ELF + converter/linker workflows; define required load commands (`LC_SEGMENT_64`, `LC_SYMTAB`, `LC_BUILD_VERSION`) and Apple relocation types (`ARM64_RELOC_PAGE21`, `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_BRANCH26`, etc.).
- Guard all Mach-O-specific logic and directives behind `#ifdef COMPAT_MACHO` (including Apple Mach-O directives/relocations in `aarch64/` and any core Mach-O hooks).

### Compiler Compatibility (`COMPAT_*`)
- **GCC / Clang (`COMPAT_GAS` / `COMPAT_ELF`)**: tracked under Minimal ELF Backend above (standalone `.text`/`.data`/`.bss`/`.rodata`, `.section name,"flags",@type`, `.globl`, `.type`, `.size`, `.file`, `.ident` across `i386`/x86-64, `aarch64`, `arm`, `thumb`, `riscv`, `mips`, `msp430`, `avr`, `68k`, `xtensa`, `csky`).
- **SDCC (`COMPAT_SDCC`)**: extend existing `COMPAT_SDCC` support (`8051`, `stm8`, `8080`) with `sdas` directives (`.area`, `.globl`, `.db`/`.dw`, `.ds`, `.module`) to assemble SDCC C-compiler output.
- **cc65 (`COMPAT_CA65`)**: optional `6502` subset (`.segment`, `.proc`/`.endproc`, `.import`/`.export`, `.res`) to assemble cc65 C-compiler output.

### Core Simplifications & Cleanups
- Move `switch_named_sect()` into `pseudo.c` and reuse it across `aarch64`, `avr`, `msp430`, `stm8`, and `xtensa` (replaces 5 identical `item_search_sym()`/`item_alloc()`/`newsect()` blocks and prepares for GAS `.text`/`.data`/`.bss`).
- Have `scanner.c:innumber()` delegate integer radix parsing to `parse_num_literal()` to remove ~45 lines of duplicated prefix/suffix logic.
- Flag `duplicate keyword` stderr warnings as failures in `tests/run_isa.py` so duplicate entries in `<arch>/keywords.inc` are caught automatically across all 21 targets.
- Update `pasm.1` man page to document `-D<sym>[=<val>]`, `-E`, and conditional/repeat/macro directives.

---

## Per-Target Outstanding Work

### `aarch64`
- Add NEON element/lane forms (`v0.s[1]`, `ld1`/`st1`, `ins`/`umov`, `movi`, `addv`, `fmla`, widening/narrowing ops) and LSE `cas` if needed.

### `avr`
- Add proper AVR 22-bit relocation type (`R_AVR_CALL`) in `avr/mach.c` once ELF relocation types are supported (currently uses `RELO4` placeholder).

### `xtensa`
- Optionally enable remaining cache/MMU (`dhi`/`dhwb`/`idtlb`/etc.) and `l32e`/`s32e` instructions under `#if 0` in `xtensa/keywords.inc`.
