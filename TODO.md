# TODO

## Minimal ELF Backend
- Implement a minimal ELF object file backend to restore proper multi-section/segment handling, replacing the previously removed ACK `a.out` and complex ELF work.

## STM8 Backend (`stm8/`)
- **Unified `operand` refactor:** Currently `stm8/grammar.inc` duplicates addressing modes (`immediate`, `direct`, `indirect`, `(optoff reg16)`, `(optoff SP)`, `(indirect, reg16)`, register) across `LDW`, `CPW`, `RMW`, `RM`, `PUSH`, `POP`, etc. Refactor to parse into a unified `struct operand` and handle prefix selection (`0x90`/`0x91`/`0x92`/`0x72`), short/long sizing (`small()`), and validation in `stm8/mach.c`.
  - Store `expr_t` (not `ADDR_T`) in `struct operand` so `.typ` is preserved for `newrelo()` and `small()`.
  - Support two-operand instructions (`LDW`, `MOV`, `RM`, `CPW`) rather than overwriting a single global `op`.
  - Preserve the `.w` wide-pointer indicator (`optw`) in `indirect` to distinguish 8-bit vs 16-bit indirect pointers (`[addr]` vs `[addr.w]`).
- **Existing `LDW` bugs in `stm8/grammar.inc` to fix during the refactor:**
  - `LDW reg16 ',' reg16` checks `if ($1 == Y)` instead of `$2 == Y`.
  - Several `LDW` rules call `small(PASS_RELO, fitb(...) ? 1 : 2)` with swapped/misused arguments.

## PIC Backend (`pic/`)
- **`banksel()` 4-bank support:** Midrange PIC14 banks 0–3 require two bit-oriented instructions (`bcf`/`bsf STATUS, 5` for RP0 and `bcf`/`bsf STATUS, 6` for RP1). Currently `pic/mach.c` only toggles bit 5 (`0x1283`/`0x1683`), supporting banks 0 and 1.

## Build / Linker (`-fno-common`)
- `i386`, `stm8`, `thumb`, and `xtensa` fail to link under GCC 10+ (`-fno-common`) because `main.c`'s `#define extern` trick turns `extern` declarations in `<arch>/mach.h` into definitions that collide with definitions in `<arch>/mach.c` (`i386/mach.c`, `stm8/mach.c:deviceid`, `thumb/mach.c:isa`, `xtensa/mach.c:use_litbase`).
