# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Switch remaining ELF targets (`riscv`, `arm`, `thumb`, `68k`, `mips`, `avr`, `csky`) from `IGNORECASE` to `IGNORECASE_KEYWORDS` so mixed-case C symbols and `.note.GNU-stack` preserve case.
- Wire up instruction-level ELF relocations (calls, branches, `auipc`+`addi`/`%hi`/`%lo`) on `riscv`, `arm`, `thumb`, `mips`, `msp430`, `xtensa`, and `csky` as needed for cross-object linking on those targets.
- Evaluate basic DWARF directive support (`.loc`, `.uleb128`, `.sleb128`) if assembling `gcc -g` output is desired.
- Review `.word` width (`WORDSIZE = 2` vs. 4) on 32/64-bit RISC GAS targets (`aarch64`, `arm`, `riscv`, `mips`) where GNU `as` treats `.word` as 32-bit and `.hword`/`.short` as 16-bit.
- Document `-F elf` output and `gcc -B` drop-in assembler usage in `README.md`.

### Mach-O Output Format
- Evaluate whether to add a minimal relocatable Mach-O (`MH_OBJECT`) output backend for Apple Silicon (`aarch64` / `x86_64`) alongside ELF, or rely on ELF + converter/linker workflows; define required load commands (`LC_SEGMENT_64`, `LC_SYMTAB`, `LC_BUILD_VERSION`) and Apple relocation types (`ARM64_RELOC_PAGE21`, `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_BRANCH26`, etc.).
- Guard all Mach-O-specific logic and directives behind `#ifdef COMPAT_MACHO` (including Apple Mach-O directives/relocations in `aarch64/` and any core Mach-O hooks).

---

## Per-Target Outstanding Work

### `aarch64`
- Add NEON element/lane forms (`v0.s[1]`, `ld1`/`st1`, `ins`/`umov`, `movi`, `addv`, `fmla`, widening/narrowing ops) and LSE `cas` if needed.

### `i386`
- Add `cmovcc` conditional moves (`cmove`/`cmovne`/`cmovl`/`cmovg`/`cmovge`/`cmovle`/`cmova`/`cmovae`/`cmovb`/`cmovbe`) and verify `gcc -O2 -B` output.
