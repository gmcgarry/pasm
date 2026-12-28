# TODO

## Core / Cross-Target

### Minimal ELF Backend
- Emit target-appropriate NOP padding (instead of `0x00` zero bytes) for `.align`/`.p2align`/`.balign` inside executable (`SHF_EXECINSTR`) sections (e.g., `0x90` on `i386`, `0xD503201F` on `aarch64`, `0x00000013` on `riscv`) so loop-alignment gaps emitted by `gcc -O2` execute safely.
- Optionally re-enable `SHF_MERGE` in `pseudo.c` by targeting local symbols (rather than `STT_SECTION`) for relocations into mergeable string/constant sections, allowing `ld` to deduplicate entries across `.o` files.
- Evaluate basic DWARF directive support (`.loc`, `.uleb128`, `.sleb128`) if assembling `gcc -g` output is desired.

### Tooling & Testing
- Add a `make test-oracle` target in `Makefile` to run `tests/run_isa.py --oracle` across all oracle-enabled targets (`i386`, `aarch64`, `arm`, `thumb`, `riscv`, `mips`, `msp430`, `avr`).

### Mach-O Output Format
- Evaluate whether to add a minimal relocatable Mach-O (`MH_OBJECT`) output backend for Apple Silicon (`aarch64` / `x86_64`) alongside ELF, or rely on ELF + converter/linker workflows; define required load commands (`LC_SEGMENT_64`, `LC_SYMTAB`, `LC_BUILD_VERSION`) and Apple relocation types (`ARM64_RELOC_PAGE21`, `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_BRANCH26`, etc.).
- Guard all Mach-O-specific logic and directives behind `#ifdef COMPAT_MACHO` (including Apple Mach-O directives/relocations in `aarch64/` and any core Mach-O hooks).

### Common support
- does not support the .file directive emitted by GCC with '-g' option: .file 0 "/home/gmcgarry/src/assemblers/pasm" "build/1802/parser.c"

---

## Per-Target Outstanding Work

### `riscv`
- Add `%hi(sym)`, `%lo(sym)`, `%pcrel_hi(sym)`, and `%pcrel_lo(sym)` relocation modifiers (`R_RISCV_HI20`, `R_RISCV_LO12_I`/`S`, `R_RISCV_PCREL_HI20`, `R_RISCV_PCREL_LO12_I`/`S`) for full `gcc -B` ELF linking on RISC-V.

### 'i386'
- (done) `cwtl`/`cbtw`/`cwtd`, single-operand shifts (`salq -32(%rbp)`), `l`/`q`/`w` suffixed shift/rotate forms, `movzwl (%rdx,%rax), %eax`.
- Check Intel vs AT&T/GAS syntax for remaining GAS-only mnemonics against `as --64` (sweep the `gcc -O2` output of a larger corpus).
- Branch relaxation is not iterated to a fixed point: the `gcc -O2` `parser.s` assembles to a `.text` 20 bytes larger than GNU `as` (a few `jcc rel32` that GAS shortens). Valid code, just not minimal.
- `sym - local_label` PC-relative differences only become relocations in data directives (`.long`/`.quad`); the `relo_pcsub_line` side-channel would be cleaner carried in `expr_t`.
