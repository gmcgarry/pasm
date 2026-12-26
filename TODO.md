# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Implement a minimal ELF object file backend to restore proper multi-section/segment handling and relocations, replacing the previously removed ACK `a.out` and complex ELF work.

### Scanner & Keyword Architecture
- **Keyword shadowing (`scanner.c`):** `item_insert()` prepends to hash buckets so later entries with the same name silently shadow earlier ones (blocks architectures like `mips` where integer and FP mnemonics share names).
- **Target-specific literal syntaxes:** Add support for MPASM radix literals (`B'...'`, `H'...'`, `D'...'`, `O'...'`) and configurable default hex radix (e.g., for `pic` MPASM compatibility).
- **Dotted instruction suffixes (`arm`):** Resolve conflict between `'.'` in `ISALNUM` and ACK-style dotted suffixes (`.EQ`, `.L`, `.S`, `.B`).
- **Case sensitivity vs. `IGNORECASE`:** Review targets where `IGNORECASE` causes case-only symbol collisions (e.g., `msp430` `DELAY` vs `delay:` in `test/msp_blink.asm`).

### Test Coverage
- Expand [`tests/smoke.sh`](tests/smoke.sh) to cover all 20 targets (still missing dedicated byte-level tests for `1802`, `6800`, `arm`, `csky`, `mips`).

---

## Per-Target Outstanding Work

### `1802`
- Reject invalid operand `0` on `LDN 0` (`0x00` = `IDL`), `OUT 0` (`0x60` = `IRX`), and `IN 0` (`0x68`).

### `6502`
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

### `i386` (and x86-64 WIP)
- Complete x86-64 `REX` prefix generation in `opprefix()` (`REXB`, `REXR`, `REXX`, `REX.W` for both operands and `*q` memory+immediate ops) and support `%r8`–`%r15` in `bases`/SIB without overflowing `regindex_ind[8][8]`.
- Fix `expr(%rip)` to compute displacement relative to instruction end (next-RIP) and avoid colliding with `moffs` (`0xA0..0xA3`).
- Fix `*w` (`0x66`) and `*q` (`REX.W`) operand-size prefixes and `movslq` (`0x48 0x63`, currently under `EXTEND` emitting `0x0F 0x63`).
- Classify `%r8b`–`%r15b` as 8-bit `R8` instead of `R32X`.
- Fix `shld`/`shrd` (`extshft`) operand order and 2-operand form.
- Fix `fcomi`/`fcomip`/`fucomi`/`fucomip` classification (currently `FST_ST2`).
- Allow `R16` (`%ax`) in `fstsw` and `arpl`, remove stray `printf` in `ebranch()`, fix `saving` (`operand_long` vs `address_long`), and restore `is_expr(reg_1)` guard in `callop()`.

### `mips`
- Separate integer vs. FP mnemonics (`ADD`/`SUB`/`MUL`/`DIV`/`MOV`/`MADD`/`MSUB`/`MOVN`/`MOVZ`/`MOVF`/`MOVT`) and 1-op vs. 2-op `JALR` so they don't shadow each other in `keywords.inc`.
- Replace literal `_DOT_` keywords (`_DOT_S`, `JALR_DOT_HB`, etc.) with real dotted syntax and add the 16 missing `fcond` keywords.
- Fix `CVT.S.PL`/`CVT.S.PU` (`fd`/`fs` swap), `SDXC1`/`SUXC1`/`SWXC1` (`fs << 11`), `HI16()`/`HA16()` (`>> 16` + distinct `RELO2HI`/`RELO2HISAD`), and `extmsblsb`/`insmsblsb` (`size` range `1..32`).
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
