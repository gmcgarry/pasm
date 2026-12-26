# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Implement a minimal relocatable ELF32/ELF64 (`ET_REL`) backend (building on or replacing `elf.c`) supporting `.text`, `.data`, `.rodata`, `.bss`, `.symtab`, `.strtab`, `.shstrtab`, and `.rela.*`/`.rel.*`, verified end-to-end with `pasm-i386 -F elf` + `readelf`/`objdump`/host `ld`.
- Add 64-bit relocation support (`RELO8` in `as.h` / `reloc.c`) for 64-bit targets (e.g., x86-64 `.quad sym` and `movabsq $sym, %rax`).
- Add GAS/GCC directive compatibility gated behind ELF/target macros (`COMPAT_ELF` or per-target where appropriate): `.globl`, `.string`, standalone `.text`/`.data`/`.bss`/`.rodata`, `.section name,"flags",@type`, `.type`, `.size`, `.file`, and `.ident`.

### General Assembler & Testing
- Decide whether `nofit()` in `error.c` (called by `fit(...)`) should become a hard error (`serror`) instead of a pass-3 `warning("too big")` (and audit signed vs. unsigned `fitx()` callers across targets).
- Add `<arch>/isa.test` suites (with `@oracle` where GNU binutils is available) for the remaining 18 targets (currently `i386` and `6502` have `isa.test`) and expand `i386/isa.test` mnemonic coverage (`make test-coverage`).

---

## Per-Target Outstanding Work

### `68k`
- Resolve remaining 3 s/r + 3 r/r `FMOVEM`/`fcregs` yacc conflicts.

### `avr`
- Add proper AVR 22-bit relocation type (`R_AVR_CALL`) in `avr/mach.c` once ELF relocation types are supported (currently uses `RELO4` placeholder).

### `csky`
- Implement 32-bit `mfhi`/`mflo`/`mfhis`/`mflos` and clean up remaining placeholder `BRANCH`/`XXX`/`ITYPE5_1` keywords in `csky/keywords.inc`.
