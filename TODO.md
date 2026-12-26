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
- Enable `-Wconversion` / `-Wsign-conversion` (~80 warnings in core + more per target and in generated `parser.c`): narrow `short` globals (`pass`, `peekc`, `DOTSCT`, `hashindex`, `nerrors`, ...) and `char` buffer stores (`scanner.c`, `misc.c`, `file.c`) to consistent types, and make `VALUE_T`→`int`/`ADDR_T` truncations explicit.
- Backends compare `unsigned` against `short` (`word_t` defaults to `short`) in generated `parser.c`; consider an unsigned `word_t` per target.
- Replace `extern` declarations embedded in `grammar.inc` actions with prototypes in each `mach.h` (they trigger `-Wredundant-decls` as targets grow).
- Keyword items share the symbol hash with user symbols: `.text`/`.data` returned by `item_search()` are keyword items, so a backend looking up a section by name must skip `H_KEY` (fixed locally in `aarch64`; add a core `item_search_sym()` helper and reuse it in other backends).
- Run `WERROR=1` builds with both GCC and Clang in CI (currently a manual step).
- `fatal()`/`serror()` call `stop()` and `exit()` on the first error; consider continuing to the end of the pass to report multiple errors.

---

## Per-Target Outstanding Work

### `aarch64`
- Add NEON element/lane forms (`v0.s[1]`, `ld1`/`st1`, `ins`/`umov`, `movi`, `addv`, `fmla`, widening/narrowing ops) and scalar FP conversions/fused ops (`fcvt*`, `scvtf`, `ucvtf`, `fmadd`).
- Add register-offset extends (`uxtw`/`sxtw`/`sxtx`), `ldpsw`, exclusive/atomic ops (`ldxr`/`stxr`/`ldar`/`stlr`/`cas`), and bitfield ops (`ubfx`/`sbfx`/`bfi`/`bfxil`).
### `avr`
- Add proper AVR 22-bit relocation type (`R_AVR_CALL`) in `avr/mach.c` once ELF relocation types are supported (currently uses `RELO4` placeholder).
