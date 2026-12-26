# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Enable `#define ELF`, `COMPAT_GAS` / `COMPAT_ELF`, and `mach_elf_info()` / `mach_elf_reloc()` hooks on remaining ELF-capable targets (`riscv`, `arm`, `thumb`, `68k`, `mips`, `msp430`, `avr`, `xtensa`, `csky`).
- Add `movabsq $sym, %rax` (`RELO8` / `R_X86_64_64`), `sym@PLT`, and `sym@GOTPCREL(%rip)` (`R_X86_64_GOTPCREL`) support in `i386/mach.c` so `gcc` PIE/PIC output assembles without `-fno-pie`.
- Fix `PSEUDOOP_SECTION` in `grammar.y` to accept hyphenated section names (e.g., `.section .note.GNU-stack,"",@progbits`) without allowing `'-'` in general expressions.
- Fix `PSEUDOOP_FILE STRING` in `grammar.y` to pass `remember(stringbuf)` to `newsymb()` so later `STRING` tokens (like `.ident`) don't overwrite the `STT_FILE` symbol name.
- Change `PSEUDOOP_IDENT datalist` in `grammar.y` to `PSEUDOOP_IDENT STRING { }` so `.ident` does not emit string bytes into the current section (`.text`).
- Switch `i386/machdef.h` from `IGNORECASE` to `IGNORECASE_KEYWORDS` so ELF C symbols (`myFunc`, `.LC0`) and section names (`.note.GNU-stack`) preserve case while keeping mnemonics/registers case-insensitive.
- Add `gcc -B` drop-in assembler compatibility on ELF targets: tolerate/map GNU `as` driver flags (`--64`, `--32`, `-Qy`, `-mx86-used-note=*`, `--noexecstack`) or provide a wrapper, and test compiling real C programs via `gcc -B`.
- Evaluate basic DWARF directive support (`.loc`, `.uleb128`, `.sleb128`) if assembling `gcc -g` output is desired.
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

### `i386`
- Add `endbr64` / `endbr32` (Intel CET, emitted by default by modern Linux `gcc` unless `-fcf-protection=none`).
- Add scalar SSE/SSE2 registers (`%xmm0`..`%xmm15`) and core instructions (`movss`/`movsd`, `addss`/`addsd`, `subss`/`subsd`, `mulss`/`mulsd`, `divss`/`divsd`, `ucomiss`/`ucomisd`, `cvtsi2s*`/`cvtts*2si`, `xorps`/`xorpd`, `movaps`/`movups`) so `gcc` C code assembles without `-mno-sse`.

### `xtensa`
- Prune unused `%token` declarations and `#if 0 imm8_x8` from `xtensa/tokens.inc`.
