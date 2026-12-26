# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Implement a minimal relocatable ELF32/ELF64 (`ET_REL`) backend (building on or replacing `elf.c`) supporting `.text`, `.data`, `.rodata`, `.bss`, `.symtab`, `.strtab`, `.shstrtab`, and `.rela.*`/`.rel.*`, verified end-to-end with `pasm-i386 -F elf` + `readelf`/`objdump`/host `ld`.
- Add 64-bit relocation support (`RELO8` in `as.h` / `reloc.c`) for 64-bit targets (e.g., x86-64 `.quad sym` and `movabsq $sym, %rax`).
- Add GAS/GCC directive compatibility gated behind ELF/target macros (`COMPAT_ELF` or per-target where appropriate): `.globl`, `.string`, standalone `.text`/`.data`/`.bss`/`.rodata`, `.section name,"flags",@type`, `.type`, `.size`, `.file`, and `.ident`.

### Mach-O Output Format
- Evaluate whether to add a minimal relocatable Mach-O (`MH_OBJECT`) output backend for Apple Silicon (`aarch64` / `x86_64`) alongside ELF, or rely on ELF + converter/linker workflows; define required load commands (`LC_SEGMENT_64`, `LC_SYMTAB`, `LC_BUILD_VERSION`) and Apple relocation types (`ARM64_RELOC_PAGE21`, `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_BRANCH26`, etc.).
- Guard all Mach-O-specific logic and directives behind `#ifdef COMPAT_MACHO` (including Apple Mach-O directives/relocations in `aarch64/` and any core Mach-O hooks).

---

## Per-Target Outstanding Work

### `68k`
- Fix `moveq #imm, dN` defaulting to word size (`move.w #imm, dN`) instead of 2-byte `moveq` (`0x7000`).
- Resolve remaining 3 s/r + 3 r/r `FMOVEM`/`fcregs` yacc conflicts.

### `aarch64`
- Add register-offset loads/stores (`ldr x0, [x1, x2, lsl #3]`), `smull`/`umull`, `mrs`/`msr` system registers, and scalar FP/NEON (`s0`–`s31`, `d0`–`d31`, `v0`–`v31`) for full compiler output.

### `arm`
- Set the `U=1` bit (`0x01800000`) on zero-offset `[Rn]` loads/stores to match GNU `as` (`ldr r0, [r1]` -> `00 00 91 e5` instead of `00 00 11 e5`).

### `avr`
- Add proper AVR 22-bit relocation type (`R_AVR_CALL`) in `avr/mach.c` once ELF relocation types are supported (currently uses `RELO4` placeholder).

### `csky`
- Implement 32-bit `mfhi`/`mflo`/`mfhis`/`mflos` and clean up remaining placeholder `BRANCH`/`XXX`/`ITYPE5_1` keywords in `csky/keywords.inc`.

### `pic`
- Add Intel HEX record decoding in `tests/run_isa.py` (ignoring config-word padding at `2 * config_addr`) so `pic/isa.test` can cover positive PIC12/PIC14 instruction encodings.

### `thumb`
- Add missing `neg` (alias for `rsbs`) and `sxtb`/`sxth` sign-extend mnemonics to `thumb/keywords.inc`.

### `xtensa`
- Add 24-bit `nop` (`f0 20 00`) to `xtensa/keywords.inc` (currently only 16-bit `nop.n` is defined).
