# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Evaluate basic DWARF directive support (`.loc`, `.uleb128`, `.sleb128`) if assembling `gcc -g` output is desired.
- Review `.word` width (`WORDSIZE = 2` vs. 4) on 32/64-bit RISC GAS targets (`aarch64`, `arm`, `riscv`, `mips`) where GNU `as` treats `.word` as 32-bit and `.hword`/`.short` as 16-bit.

### Mach-O Output Format
- Evaluate whether to add a minimal relocatable Mach-O (`MH_OBJECT`) output backend for Apple Silicon (`aarch64` / `x86_64`) alongside ELF, or rely on ELF + converter/linker workflows; define required load commands (`LC_SEGMENT_64`, `LC_SYMTAB`, `LC_BUILD_VERSION`) and Apple relocation types (`ARM64_RELOC_PAGE21`, `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_BRANCH26`, etc.).
- Guard all Mach-O-specific logic and directives behind `#ifdef COMPAT_MACHO` (including Apple Mach-O directives/relocations in `aarch64/` and any core Mach-O hooks).

---

## Per-Target Outstanding Work

### `aarch64`
- Add NEON element/lane forms (`v0.s[1]`, `ld1`/`st1`, `ins`/`umov`, `movi`, `addv`, `fmla`, widening/narrowing ops) and LSE `cas` if needed.

### `i386`
- Add scalar SSE/SSE2 registers (`%xmm0`..`%xmm15`) and core instructions (`movss`/`movsd`, `addss`/`addsd`, `subss`/`subsd`, `mulss`/`mulsd`, `divss`/`divsd`, `ucomiss`/`ucomisd`, `cvtsi2s*`/`cvtts*2si`, `xorps`/`xorpd`, `movaps`/`movups`) so `gcc` C code assembles without `-mno-sse`.

### `xtensa`
- Prune unused `%token` declarations and `#if 0 imm8_x8` from `xtensa/tokens.inc`.
