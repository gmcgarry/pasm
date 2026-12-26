# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Implement a minimal ELF object file backend to restore proper multi-section/segment handling and relocations, replacing the previously removed ACK `a.out` and complex ELF work.
- Add 64-bit relocation support (`RELO8` in `as.h` / `reloc.c`) for 64-bit targets (e.g., x86-64 `.quad sym` and `movabsq $sym, %rax`).
- Add GAS/GCC directive compatibility gated behind ELF/target macros (`COMPAT_ELF` or per-target where appropriate): `.globl`, `.string`, standalone `.text`/`.data`/`.bss`/`.rodata`, `.section name,"flags",@type`, `.type`, `.size`, `.file`, and `.ident`.

### General Assembler & Testing
- Consider defaulting to `.text` when instructions appear before an explicit `.sect` (or unifying `DEFAULT_SECTION` behavior across targets).
- Audit and eliminate remaining yacc shift/reduce and reduce/reduce conflicts across targets (`8051`, `arm`, `6502`, `thumb`, `xtensa`, etc.), as they can silently shadow valid grammar rules.
- Add `<arch>/isa.test` suites (with `@oracle` where GNU binutils is available) for the remaining 18 targets (currently `i386` and `6502` have `isa.test`) and expand `i386/isa.test` mnemonic coverage (`make test-coverage`).

---

## Per-Target Outstanding Work

### `1802`
- Reject invalid operand `0` on `LDN 0` (`0x00` = `IDL`), `OUT 0` (`0x60` = `IRX`), and `IN 0` (`0x68`).

### `6502`
- Add 8-bit immediate range checks (`fit(fitx(..., 8))`) on `addop '#' expr`, `LDXOP '#' expr`, `LDYOP '#' expr`, `CPXOP '#' expr`, and `BITOP '#' expr` (currently values > 255 are silently truncated).
- Separate W65C02 `TRB`/`TSB` from `BITOP` so they don't silently accept `#imm` or `,X`.
- Clean up empty-rule reduce/reduce conflicts in `operation`/`instr`/`pseudoop` (`6502/grammar.inc`).

### `6800`
- Reject invalid `#imm` and `<dp` modes on store/jump `XOP` instructions (`staa`, `stab`, `stx`, `sts`, `jmp`, `jsr`).
- Fix `#ifdef AUTOCONVERT_LONG_BRANCHES` code in `6800/mach.c` (missing semicolon and `saving` calculation) and parenthesize `fitj(z)` in `6800/mach.h`.

### `6809`
- Route direct-page shrinking (`XOP sexpr`) and non-PC indexed `offset()` shrinking through `small()` so `sect[DOTSCT].s_gain` stays accurate across passes.
- Reject `PSHS S`/`PULS S` and `PSHU U`/`PULU U` (currently `S` and `U` share bit `0x40`).
- Reject invalid addressing modes on `leax`/`leay`/`leas`/`leau` and non-`0x60..0x6F` `XOP REG`.

### `68k`
- Fix MMU `mask` range check (`0..7` instead of `fit3` `1..8`).
- Fix `FSAVRES` `ALT` check (masked off by `$1 & 07`).
- Resolve duplicate `pmove` keyword and re-enable `chk`.

### `8051`
- Fix `T2`/`T2EX` SFR bit addresses (`P1(0)`/`P1(1)` instead of `P0(0)`/`P0(1)`).
- Map `.ds`/`ds` to space reservation (`PSEUDOOP_ZERO`/`PSEUDOOP_SPACE`) instead of 2-byte `PSEUDOOP_DATA`.
- Guard `bit` RAM/SFR range checks with `pass != PASS_1` so forward symbols don't trigger `fatal()`.
- Resolve `expr : '#' expr` and `const8 : expr` grammar conflicts (54 s/r, 15 r/r).

### `8080`
- Distinguish `M`, `SP`, and `PSW` (all currently aliased to `6`) so invalid register combinations (e.g., `PUSH SP`, `LXI PSW`, `MOV SP, A`) are rejected.

### `arm`
- Separate `"B"` from `DATA1` so `ADD label` and `B R0, R1, R2` aren't misparsed.
- Fix `MOVLT`/`MOVGE`/`MOVGT` condition codes being clobbered by default `optcond` (`0xE0000000`).
- Fix `putaddr()` multi-instruction `ADD`/`SUB` expansion (clear `Rn` bits 19:16 before ORing `Rd << 16`, and use `0xE1A00000` instead of `0xF0000000` for NOP).
- Implement proper split-immediate encoding for `LDRH`/`STRH`/`LDRD`/`STRD` and PC-relative `LDRB`/`STRB`/`LDRH`/`STRH`/`LDRD`/`STRD`.
- Fix `aoptshift` passing register number instead of shift type to `calcshft()`.

### `avr`
- Reject `XREG` in `LDD`/`STD` (`Y`/`Z` only).
- Fix `reg8` range check (`||` instead of `&&`).
- Add proper AVR 22-bit relocation type in `avr/mach.c` (currently uses `RELO4` placeholder).

### `csky`
- Fix `lrw` PC-relative offset (`(DOTVAL & ~3)`), 7-bit unsigned word-offset range check, negative-offset handling, and support multiple `.pool`/`.literals` blocks.
- Fix operand order for `cmphs`/`cmplt`/`cmpne` (separate from `TWOOP`).
- Implement `mfhi`/`mflo`/`mfhis`/`mflos` (currently `IMPL` `0x0000`) and clean up duplicate/unimplemented keywords (`addc`/`subc`/`jbf`/`RTYPE2`/`RTYPE3`/`ITYPE5_1`/`BRANCH`).

### `mips`
- Add the 16 missing `fcond` keywords (`OP__DOT_F` .. `OP__DOT_NGT`) and fix `JALR_DOT_HB` / `JR_DOT_HB` dotted syntax.
- Fix `HI16()`/`HA16()` (`>> 16` + distinct `RELO2HI`/`RELO2HISAD`) and `extmsblsb`/`insmsblsb` (`size` range `1..32`).
- Use `small()` for variable-size `OP_LI`.

### `msp430`
- Add grammar rule for `RM2` (`RLA`, `RLC`).
- Check `(exp.typ & S_SCTMASK) == S_ABS` in `constant()` before shrinking to constant generator registers.
- Remove `expr : '#' expr` so illegal `#imm` isn't accepted in `dst`.

### `pdp11`
- Restrict `fregister` to `f0`–`f3` / `r0`–`r3` (reject `r4`–`r7` which overflow the 2-bit AC field into the opcode).
- Diagnose odd branch/SOB target addresses instead of silently truncating bit 0.

### `pic`
- Implement `PAGESEL` (currently a silent no-op).
- Map MPASM `DS` to space reservation instead of 1-byte `PSEUDOOP_DATA`.
- Ensure `machfinish()` writes the config word at absolute `2 * config_addr` even when `s_base != 0`.
- Support 1-instruction `banksel` for 2-bank PIC14 devices (e.g., `p16f84a`) vs. 2-instruction `banksel` for 4-bank devices (e.g., `p16f887`).

### `riscv`
- Add grammar rules for base CSR instructions (`csrrw`, `csrrs`, `csrrc`, `csrrwi`, `csrrsi`, `csrrci`) and fix `"csrcsi"`/`"csrcci"` typos.
- Implement or remove empty `CSR REG` rule; support `.w` / `(rs1)` syntax for `lr`/`sc`/`amo*` atomics.
- Add range checks on `imm5`/`imm12`/`imm13`/`imm21`/`offset21`.

### `stm8`
- Fix `JP`, `CALL`, `CALLF`, `INT`, and `JPF` (currently routed through `BRANCH`/`RMW`/`RM` with wrong encodings).
- Implement `addw`, `subw`, `ADD`/`SUB SP, #imm8`, `TWOREG` (`exg`, `exgw`, `div`, `divw`, `mul`), `LDF`, and `tnzw X/Y` (move `tnzw` from `IMPL` to `OPW`).
- Fix `BIT` emitting `0x72` prefix when `deviceid != DEVICE_STM8`.

### `thumb`
- Separate `SUB` from `ADD` on `format_05b` and `format_12b` (currently `SUB` emits `ADD`).
- Fix `CBZ`/`CBNZ` (`format_20`) to take a PC-relative label and shift `offset >> 1`.
- Fix `LDR Rd, =expr` literal pool placement when `.pool` is omitted (`machfinish()` currently only emits literals in `PASS_3`).
- Fix `MSR`/`MRS` (distinguish `MSR` vs `MRS`, support `APSR`/`SPSR`, fix `BASEPRI`/`BASEPRI_MAX`/`FAULTMASK` IDs `0x11`/`0x12`/`0x13`), `CPSIE`/`CPSID` (flag operands instead of registers), `PUSH {PC}`/`POP {LR}` validation, `LDST` reduce/reduce conflict, and missing `LE` condition code.
- Remove bogus `ISA(ARMv6)` gate on `ADD format_03`.

### `xtensa`
- Add `b4constu` rule for `bgeui`/`bltui` (currently using signed `b4const`).
- Fix `FIT(x, b)` macro for both signed and unsigned range checks.
- Add missing grammar rules for active keywords (`ssai`, `all4`/`all8`/`any4`/`any8`, `bf`/`bt`/`loopgtz`/`loopnez`, `break`, `lddec`/`ldinc`, `ssi`/`ssiu`).
- Fix `literal()` section registration (`DOTSCT` vs `sct`) and 2-expression `.literal` dropping `$6`.
- Fix `FORMAT_RSR`, `FORMAT_BRI12`, `JUMPOP` relocation type, and `"ccompore0"` typo.

### `z8`
- Apply working-register base (`0xC0` on SAM88RC / `0xE0` on Z8) when `REG`/`REGW` is used in 8-bit register-file operand slots.
- Distinguish `LDE` from `LDC` on `@REGW` forms (`0x82`/`0x92` vs `0xC3`/`0xD3`).
- Prevent conditional `Jcc` mnemonics from accepting an extra `COND,` prefix.
- Fix `#ifndef SAM88RC` `INCW REG16` rule (undefined `REG16` / `$3`).
