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
- Add a core `ignore_ident(item_t *)` helper in `pseudo.c` (currently local to `aarch64/mach.c`) and reuse it for non-symbol identifier arguments like `PSEUDOOP_DEVICE IDENT` in `avr`/`z8`/`pic` (fixes `test/avr1..5.s` failing with `undefined symbol atmega328p`).
- Deduplicate `\param`/`\@`/`\#`/`\()` substitution in `macro.c:substitute_body()` (currently repeated inside and outside `in_quote`) into a single helper.
- Share target number-literal parsing (`BINPREFIX`, Intel `h`/`b` suffixes) between `scanner.c` and `macro.c:eval_primary()` so `.if` accepts the same numeric formats as instructions.

---

## Per-Target Outstanding Work

### `aarch64`
- Add NEON element/lane forms (`v0.s[1]`, `ld1`/`st1`, `ins`/`umov`, `movi`, `addv`, `fmla`, widening/narrowing ops) and scalar FP conversions/fused ops (`fcvt*`, `scvtf`, `ucvtf`, `fmadd`).
- Add register-offset extends (`uxtw`/`sxtw`/`sxtx`), `ldpsw`, exclusive/atomic ops (`ldxr`/`stxr`/`ldar`/`stlr`/`cas`), and bitfield ops (`ubfx`/`sbfx`/`bfi`/`bfxil`).

### `avr`
- Add proper AVR 22-bit relocation type (`R_AVR_CALL`) in `avr/mach.c` once ELF relocation types are supported (currently uses `RELO4` placeholder).

### `csky`
- Remove duplicate `"r8"` keyword entry in `csky/keywords.inc` (triggers `duplicate keyword "r8"` warning at runtime).

### `xtensa`
- Optionally enable remaining cache/MMU (`dhi`/`dhwb`/`idtlb`/etc.) and `l32e`/`s32e` instructions under `#if 0` in `xtensa/keywords.inc`, and implement `.literal_position` (`PSEUDOOP_LITPOS`).
