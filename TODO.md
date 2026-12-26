# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Evaluate basic DWARF directive support (`.loc`, `.uleb128`, `.sleb128`) if assembling `gcc -g` output is desired.

### Mach-O Output Format
- Evaluate whether to add a minimal relocatable Mach-O (`MH_OBJECT`) output backend for Apple Silicon (`aarch64` / `x86_64`) alongside ELF, or rely on ELF + converter/linker workflows; define required load commands (`LC_SEGMENT_64`, `LC_SYMTAB`, `LC_BUILD_VERSION`) and Apple relocation types (`ARM64_RELOC_PAGE21`, `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_BRANCH26`, etc.).
- Guard all Mach-O-specific logic and directives behind `#ifdef COMPAT_MACHO` (including Apple Mach-O directives/relocations in `aarch64/` and any core Mach-O hooks).

---

## Per-Target Outstanding Work

### `aarch64`
- Add NEON element/lane forms (`v0.s[1]`, `ld1`/`st1`, `ins`/`umov`, `movi`, `addv`, `fmla`, widening/narrowing ops) and LSE `cas` if needed.

### `i386`
- Add `cmovcc` conditional moves (`cmove`/`cmovne`/`cmovl`/`cmovg`/`cmovge`/`cmovle`/`cmova`/`cmovae`/`cmovb`/`cmovbe`) and verify `gcc -O2 -B` output.
