# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Implement a minimal relocatable ELF32/ELF64 (`ET_REL`) backend (building on or replacing `elf.c`) supporting `.text`, `.data`, `.rodata`, `.bss`, `.symtab`, `.strtab`, `.shstrtab`, and `.rela.*`/`.rel.*`, verified end-to-end with `pasm-i386 -F elf` + `readelf`/`objdump`/host `ld`.
- Add 64-bit relocation support (`RELO8` in `as.h` / `reloc.c`) for 64-bit targets (e.g., x86-64 `.quad sym` and `movabsq $sym, %rax`).
- Add GAS/GCC directive compatibility gated behind ELF/target macros (`COMPAT_ELF` or per-target where appropriate): `.globl`, `.string`, standalone `.text`/`.data`/`.bss`/`.rodata`, `.section name,"flags",@type`, `.type`, `.size`, `.file`, and `.ident`.

### Mach-O Output Format
- Evaluate whether to add a minimal relocatable Mach-O (`MH_OBJECT`) output backend for Apple Silicon (`aarch64` / `x86_64`) alongside ELF, or rely on ELF + converter/linker workflows; define required load commands (`LC_SEGMENT_64`, `LC_SYMTAB`, `LC_BUILD_VERSION`) and Apple relocation types (`ARM64_RELOC_PAGE21`, `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_BRANCH26`, etc.).
- Guard all Mach-O-specific logic and directives behind `#ifdef COMPAT_MACHO` (including Apple Mach-O directives/relocations in `aarch64/` and any core Mach-O hooks).

### Conditional Assembly, Repeats & Macros
Design notes: macro expansion must be character/line level in pass 1 (pass 1 writes a token stream to `tempfile` that passes 2/3 replay), so macros and conditionals are handled in `yylex()`/`nextchar()` and need no state in later passes. `\` is the only character no target uses outside string escapes (`@`, `%`, `$`, `&`, `#` and `{}` are all identifier/prefix/comment/operator characters on some target), so native macro syntax uses GAS-style `\param`. `.local` and `.define` are already taken by `keywords.c`.
- Phase 1 — conditionals: `.if expr`/`.elseif`/`.else`/`.endif`, `.ifdef`/`.ifndef`, `.ifb`/`.ifnb`, `.error "text"`/`.warning "text"`, and `-Dsym[=val]` on the command line. Conditions are evaluated in pass 1 (no forward references); document this.
- Phase 2 — repeats: `.rept N`/`.endr`, `.irp sym, a, b, c`, `.irpc`. Generalise `include_stack` in `pseudo.c` to take a memory-buffer source as well as a `FILE *` (prefer a string-buffer source in `nextchar()` over `fmemopen`, which some Windows toolchains lack). Add a nesting depth limit and an expansion-count limit.
- Phase 3 — macros: `.macro name [param[=default][:req], ...][, vararg:vararg]` … `.endm` (alias `.endmacro`), `.exitm`, `.purgem`, with `\param`, `\()`, `\\`, `\@` (unique per-expansion counter) and `\#` (argument count). Define in `yylex()` by recording raw lines to the matching `.endm` (nesting-aware) and returning `'\n'`; expand in `inident()` for an identifier at statement start that matches the macro table. Split invocation arguments on top-level commas respecting quotes and `()`/`[]`. A macro name that matches an existing mnemonic or directive is an error. Honour `IGNORECASE_KEYWORDS`. Report errors inside an expansion as the invocation line plus `in macro 'name'`. Mark expanded lines in the listing. Numeric local labels (`1:`/`1f`/`1b`) already work inside macros.
- Phase 4 — dialect compatibility (see the macro syntax proposal, section 7). Dialects are selected exclusively by the `COMPAT_*` macros (compile-time, like the existing `#ifdef COMPAT_GAS`/`COMPAT_ELF` gates in `keywords.c`); there is no `-M` option, `.macro_syntax` directive or dialect mask. The native pasm syntax (`.macro`/`.endm`, `\param`) is always available whatever is defined. `macro.c` builds its dialect table from `#ifdef COMPAT_*` blocks; to try another dialect on a target, define the gate (e.g. `COPTIONS="... -DCOMPAT_AVRASM"`) or add it to that target's `machdef.h`. All enabled dialects are active together, each recognised by its own definition form; where a dialect shares the native `.macro` form but uses bare parameter names (e.g. sdas), both reference styles are accepted (`\p` cannot collide with a bare identifier). A dialect is a descriptor of five features: definition form (`.macro name` vs label-position `name MACRO`), terminator/exit spellings, parameter-reference style (`\p`, `\1`..`\9`, `@0`..`@9`, `$0`/`$name`, `{1}`, bare name, `&p`), unique-label scheme (`\@` vs `LOCAL`), and argument-count spelling (`\#`, `NARG`, `.narg`, `.paramcount`). Styles that can collide (`@n`, `$n`, `{n}`) are fixed per macro by the form that defined it. Bare-name and `&p` substitution are token-aware (never inside strings/comments) and warn when a parameter shadows a register or mnemonic. A macro name equal to a mnemonic/register/directive is an error in every dialect. New gates to introduce: `COMPAT_MOTOROLA`, `COMPAT_AVRASM`, `COMPAT_CA65`, optionally `COMPAT_ARMASM`.
  - GAS-family targets (i386, arm, thumb, riscv, mips, xtensa, csky): native only. NASM/MASM forms are out of scope (`%`/`@` are identifier or register characters in AT&T syntax).
  - `aarch64` (`COMPAT_APPLE`): `.macro`/`.endmacro` with `$0`/`$name`.
  - Motorola family (68k, 6800 `COMPAT_AS68`, 6809): new `COMPAT_MOTOROLA` — `name MACRO`/`ENDM`, `\1`..`\9`, `\@`, `NARG`, `MEXIT`.
  - Intel family (8080 `COMPAT_INTEL`, 8051 `COMPAT_ASM51`/`COMPAT_SDCC`, z8 to verify): `name MACRO p1,p2`/`ENDM`, `LOCAL`, `EXITM`, `REPT`, `IRP`, bare names, `&` concatenation; sdas `.macro`/`.endm` with bare names.
  - `pic` (`COMPAT_MPASM`): `name macro p1,p2`/`endm`, `local`, `exitm`, bare names.
  - `avr` (new `COMPAT_AVRASM`): `.MACRO`/`.ENDMACRO`, `@0`..`@9` recognised only as `@`+digit inside a macro body (`@` is an identifier character on avr).
  - `6502` (`COMPAT_C64`/`COMPAT_APPLE`; new `COMPAT_CA65`): ca65 bare names, `.endmacro`, `.exitmacro`, `.paramcount`, macro-scope `.local` list (`.local` already means "non-global" in pasm); 64tass `.macro`/`.endm` with `\1` is already native; DASM `MAC`/`ENDM` with `{1}` to verify.
  - `pdp11`: MACRO-11 aliases `.mexit`, `.narg`, bare-name substitution.
  - To verify against the real manuals before implementing: `msp430` (`COMPAT_NAKEN`), `stm8` (sdas vs COSMIC), `1802` (`COMPAT_XASM18`), `z8`.
  - Tests: one `@case` per dialect spelling in the owning target's `isa.test`; a conformance smoke check that the same macro in native and dialect form assembles to identical bytes; negative tests (wrong/missing terminator, parameter shadowing a register, nested-definition mismatch).
- Add a macro-expanded source dump (`-E` style) for debugging, and tests: macro `@case` blocks in the per-target `isa.test` files plus a macro smoke section covering nesting, defaults, `vararg`, `\@`, recursion-limit errors and error-location reporting.
- Full survey and rationale: see the macro syntax proposal written for this task (survey of GAS, Motorola/vasm, Intel/MASM, MPASM, AVRASM, ca65 and cpp).

### Driver, Tooling & Infrastructure
- Decide the fate of untracked local files: `68020/`, `6805/` (looks like a half-started target), `doc/`, `test/`, `stm8/grammar.inc.new`; commit, move, or `.gitignore` them.

### Code Quality & Compiler Strictness
- Enable `-Wconversion` / `-Wsign-conversion` (~80 warnings in core + more per target and in generated `parser.c`): narrow `short` globals (`pass`, `peekc`, `DOTSCT`, `hashindex`, `nerrors`, ...) and `char` buffer stores (`scanner.c`, `misc.c`, `file.c`) to consistent types, and make `VALUE_T`→`int`/`ADDR_T` truncations explicit.
- Backends compare `unsigned` against `short` (`word_t` defaults to `short`) in generated `parser.c`; consider an unsigned `word_t` per target.
- Replace `extern` declarations embedded in `grammar.inc` actions with prototypes in each `mach.h` (they trigger `-Wredundant-decls` as targets grow).
- Keyword items share the symbol hash with user symbols: `.text`/`.data` returned by `item_search()` are keyword items, so a backend looking up a section by name must skip `H_KEY` (fixed locally in `aarch64`; add a core `item_search_sym()` helper and reuse it in other backends).
- Run `WERROR=1` builds with both GCC and Clang in CI (currently a manual step).

---

## Per-Target Outstanding Work

### `aarch64`
- Add NEON element/lane forms (`v0.s[1]`, `ld1`/`st1`, `ins`/`umov`, `movi`, `addv`, `fmla`, widening/narrowing ops) and scalar FP conversions/fused ops (`fcvt*`, `scvtf`, `ucvtf`, `fmadd`).
- Add register-offset extends (`uxtw`/`sxtw`/`sxtx`), `ldpsw`, exclusive/atomic ops (`ldxr`/`stxr`/`ldar`/`stlr`/`cas`), and bitfield ops (`ubfx`/`sbfx`/`bfi`/`bfxil`).

### `avr`
- Add proper AVR 22-bit relocation type (`R_AVR_CALL`) in `avr/mach.c` once ELF relocation types are supported (currently uses `RELO4` placeholder).

### `xtensa`
- Tighten immediate/offset range and alignment checks in `xtensa/grammar.inc`: split signed `imm8` (`addi`: `-128..127`) from unsigned `uimm8` (`l8ui`/`s8i`: `0..255`), check 2-byte alignment and `0..510` range for `FORMAT_RRI8_TSIx2` (`l16ui`/`l16si`/`s16i`), check `0..60` 4-byte alignment for `FORMAT_RRRN_TSIx4` (`l32i.n`/`s32i.n`), and add range checks for `imm8_x256` (`addmi`), `imm12` (`movi`), `imm12_x8` (`entry`), `FORMAT_BRI12_SI` (12-bit signed branch), `CALLOP`, and `JUMPOP` (18-bit).
- Fix `CALLOP` (`call0`/`call4`/`call8`/`call12`) PC-relative base calculation (`target - ((DOTVAL & ~3) + 4)` instead of `target - (DOTVAL + 4)`).
- Fix `FORMAT_RI6` (`beqz.n`/`bnez.n`) to encode a 6-bit PC-relative offset (`target - (DOTVAL + 4)`, `0..63`) rather than `imm16`, and fix `break.n` to take a 4-bit immediate (`0..15`) instead of a register (`FORMAT_RRRN_S`).
- Clean up `xtensa/grammar.inc` and `xtensa/mach.c`: remove debug `printf` in `sectname`, skip `H_KEY` in `sectname` lookup (same keyword-vs-symbol issue as `aarch64`), fix `"invalid 4-bit alue"` typo, and fix `literal()`/`literal2()` calling both `newident()` and `newlabel()` (plus `.literal_position` support).
- Enable windowed ABI (`entry`, `call4`/`call8`/`call12`, `callx4`/`callx8`/`callx12`, `retw`, `movsp`, `rotw`) and cache/MMU instructions currently under `#if 0` in `xtensa/keywords.inc` if needed.
