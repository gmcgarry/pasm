# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Implement a minimal relocatable ELF32/ELF64 (`ET_REL`) backend (building on or replacing `elf.c`) supporting `.text`, `.data`, `.rodata`, `.bss`, `.symtab`, `.strtab`, `.shstrtab`, and `.rela.*`/`.rel.*`, verified end-to-end with `pasm-i386 -F elf` + `readelf`/`objdump`/host `ld`.
- Add 64-bit relocation support (`RELO8` in `as.h` / `reloc.c`) for 64-bit targets (e.g., x86-64 `.quad sym` and `movabsq $sym, %rax`).
- Add GAS/GCC directive compatibility gated behind ELF/target macros (`COMPAT_ELF` or per-target where appropriate): `.globl`, `.string`, standalone `.text`/`.data`/`.bss`/`.rodata`, `.section name,"flags",@type`, `.type`, `.size`, `.file`, and `.ident`.

### Mach-O Output Format
- Evaluate whether to add a minimal relocatable Mach-O (`MH_OBJECT`) output backend for Apple Silicon (`aarch64` / `x86_64`) alongside ELF, or rely on ELF + converter/linker workflows; define required load commands (`LC_SEGMENT_64`, `LC_SYMTAB`, `LC_BUILD_VERSION`) and Apple relocation types (`ARM64_RELOC_PAGE21`, `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_BRANCH26`, etc.).
- Guard all Mach-O-specific logic and directives behind `#ifdef COMPAT_MACHO` (including Apple Mach-O directives/relocations in `aarch64/` and any core Mach-O hooks).

### Code Quality & Compiler Strictness
- Enable `-Wwrite-strings` and `-Wcast-qual` after converting remaining non-const `char *` string-literal APIs (`aoutpath`, `output_format`, `modulename`, `newmodule()`, `parse()` in `main.c`/`pseudo.c`/`file.c`) to `const char *`.
- Audit narrowing conversions (`-Wconversion` / `-Wsign-conversion`) from `VALUE_T` (`long`/`int64_t`) to `int`/`short`/`ADDR_T` across core and target backends.
- Consider adding an optional `WERROR=1` (`-Werror`) build mode in `Makefile` for CI to prevent warning regressions.

---

## Per-Target Outstanding Work

### `aarch64`
- Add NEON / Advanced SIMD vector registers (`v0`–`v31`) and vector instructions if needed for vectorised compiler output.

### `avr`
- Add proper AVR 22-bit relocation type (`R_AVR_CALL`) in `avr/mach.c` once ELF relocation types are supported (currently uses `RELO4` placeholder).
