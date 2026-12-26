#!/usr/bin/env python3
"""
Per-target instruction test runner, mnemonic coverage auditor, and oracle verifier for pasm.

Usage:
    tests/run_isa.py                      # run all <arch>/isa.test suites
    tests/run_isa.py i386 6502            # run specific targets
    tests/run_isa.py --coverage i386 6502 # also report mnemonic coverage vs keywords.inc
    tests/run_isa.py --oracle i386        # cross-check expected bytes against @oracle assembler
"""

import argparse
import glob
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from typing import Dict, List, Optional, Set, Tuple

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Token prefixes / names in keywords.inc that are not instruction mnemonics
NON_MNEMONIC_TOKENS = {
    "A", "X", "Y", "ST", "RIP", "ACC", "EXTENSION", "DOT",
    "R8", "R8X", "R16", "R32", "R32X", "R64", "RSEG", "RSYSCR", "RSYSDR", "RSYSTR",
    "PREFIX", "ATOGGLE", "OTOGGLE", "REG", "REGW", "REG8", "REG16", "REG32",
    "SREG", "CREG", "FREG", "XREG", "YREG", "ZREG", "COND", "SHFT", "CSR", "SIZE",
}


@dataclass
class TestCase:
    line: int
    asm: str
    expected: Optional[bytes]  # None for @error negative tests
    flags: List[str] = field(default_factory=list)
    fmt: str = "bin"
    headers: List[str] = field(default_factory=list)
    oracle: Optional[str] = None
    oracle_header: Optional[str] = None
    oracle_skip: bool = False
    is_multiline: bool = False


def parse_hex(s: str, path: str, lineno: int) -> bytes:
    cleaned = re.sub(r"\s+", "", s)
    if len(cleaned) % 2 != 0 or not re.fullmatch(r"[0-9a-fA-F]*", cleaned):
        raise ValueError(f"{path}:{lineno}: invalid hex '{s}'")
    return bytes.fromhex(cleaned)


def parse_loop_spec(spec: str, path: str, lineno: int) -> Tuple[str, List[Tuple[str, Optional[int]]]]:
    """Parse 'var={name:val, ...}' or 'var={a, b, c}'."""
    m = re.match(r"^\s*([A-Za-z_]\w*)\s*=\s*\{(.+)\}\s*$", spec)
    if not m:
        raise ValueError(f"{path}:{lineno}: invalid @loop syntax: {spec}")
    var = m.group(1)
    items = []
    for raw in m.group(2).split(","):
        raw = raw.strip()
        if not raw:
            continue
        if ":" in raw:
            k, v = raw.split(":", 1)
            items.append((k.strip(), int(v.strip(), 0)))
        else:
            items.append((raw, None))
    return var, items


def expand_template(line: str, var: str, name: str, val: Optional[int]) -> str:
    """Expand {var} -> name and {var+expr:fmt} -> formatted integer."""
    def repl(m: re.Match) -> str:
        expr = m.group(1).strip()
        fmt = m.group(2)
        if expr == var and fmt is None:
            return name
        if val is None:
            raise ValueError(f"cannot evaluate numeric expression '{expr}' without value for '{name}'")
        # Safe arithmetic only: var, ints, +, -, *, |, &, ^, <<, >>
        py_expr = re.sub(rf"\b{re.escape(var)}\b", str(val), expr)
        if not re.fullmatch(r"[0-9a-fA-FxX\s+\-*|&^<>()]+", py_expr):
            raise ValueError(f"disallowed expression '{expr}'")
        result = eval(py_expr, {"__builtins__": {}}, {})
        return format(result, fmt) if fmt else str(result)

    return re.sub(r"\{([^}:]+)(?::([^}]+))?\}", repl, line)


def parse_test_file(path: str) -> List[TestCase]:
    cases: List[TestCase] = []
    flags: List[str] = []
    fmt = "bin"
    headers: List[str] = []
    oracle: Optional[str] = None
    oracle_header: Optional[str] = None

    with open(path, "r", encoding="utf-8") as f:
        raw_lines = f.readlines()

    i = 0
    n = len(raw_lines)

    def add_single_line(text: str, lineno: int) -> None:
        nonlocal cases
        oracle_skip = False
        if "@oracle-skip" in text:
            oracle_skip = True
            text = text.replace("@oracle-skip", "").strip()

        if text.startswith("@error "):
            asm = text[len("@error "):].strip().replace("\\n", "\n")
            cases.append(TestCase(
                line=lineno, asm=asm, expected=None,
                flags=list(flags), fmt=fmt, headers=list(headers),
            ))
            return

        if "=>" not in text:
            raise ValueError(f"{path}:{lineno}: expected 'asm => hex' or directive, got: {text}")
        lhs, rhs = text.split("=>", 1)
        asm = lhs.strip().replace("\\n", "\n")
        exp = parse_hex(rhs.strip(), path, lineno)
        cases.append(TestCase(
            line=lineno, asm=asm, expected=exp,
            flags=list(flags), fmt=fmt, headers=list(headers),
            oracle=oracle, oracle_header=oracle_header,
            oracle_skip=oracle_skip, is_multiline=("\n" in asm or ":" in asm),
        ))

    while i < n:
        lineno = i + 1
        line = raw_lines[i].strip()
        i += 1
        if not line or line.startswith("#"):
            continue

        if line == "@flags" or line.startswith("@flags "):
            flags = shlex.split(line[len("@flags"):].strip())
        elif line.startswith("@format "):
            fmt = line[len("@format "):].strip()
        elif line == "@header" or line.startswith("@header "):
            arg = line[len("@header"):].strip()
            if not arg:
                headers = []
            else:
                headers.append(arg)
        elif line == "@oracle" or line.startswith("@oracle "):
            arg = line[len("@oracle"):].strip()
            oracle = arg if arg else None
        elif line == "@oracle-header" or line.startswith("@oracle-header "):
            arg = line[len("@oracle-header"):].strip()
            oracle_header = arg if arg else None
        elif line.startswith("@loop "):
            var, items = parse_loop_spec(line[len("@loop "):], path, lineno)
            body: List[Tuple[int, str]] = []
            while i < n:
                bline = raw_lines[i].strip()
                blno = i + 1
                i += 1
                if bline == "@end":
                    break
                if bline and not bline.startswith("#"):
                    body.append((blno, bline))
            else:
                raise ValueError(f"{path}:{lineno}: unterminated @loop")
            for name, val in items:
                for blno, bline in body:
                    expanded = expand_template(bline, var, name, val)
                    add_single_line(expanded, blno)
        elif line.startswith("@case"):
            asm_lines: List[str] = []
            exp_bytes: Optional[bytes] = None
            is_error = False
            oracle_skip = "@oracle-skip" in line
            start_lno = lineno
            while i < n:
                cline = raw_lines[i].strip()
                clno = i + 1
                i += 1
                if cline == "@end":
                    break
                if not cline or cline.startswith("#"):
                    continue
                if cline.startswith("=>"):
                    exp_bytes = parse_hex(cline[2:].strip(), path, clno)
                elif cline == "@error":
                    is_error = True
                else:
                    asm_lines.append(cline)
            else:
                raise ValueError(f"{path}:{start_lno}: unterminated @case")
            if not is_error and exp_bytes is None:
                raise ValueError(f"{path}:{start_lno}: @case missing '=> <hex>' or '@error'")
            cases.append(TestCase(
                line=start_lno, asm="\n".join(asm_lines),
                expected=None if is_error else exp_bytes,
                flags=list(flags), fmt=fmt, headers=list(headers),
                oracle=oracle, oracle_header=oracle_header,
                oracle_skip=oracle_skip, is_multiline=True,
            ))
        else:
            add_single_line(line, lineno)

    return cases


def ensure_binary(arch: str) -> str:
    binary = os.path.join(ROOT, f"pasm-{arch}")
    if not os.path.exists(binary):
        r = subprocess.run(
            ["make", "--no-print-directory", f"MACH={arch}"],
            cwd=ROOT, capture_output=True, text=True,
        )
        if r.returncode != 0:
            raise RuntimeError(f"failed to build pasm-{arch}:\n{r.stderr}{r.stdout}")
    return binary


def decode_ihex(data: bytes) -> bytes:
    """Extract contiguous data bytes from Intel HEX (skipping high config-word records >= 0x1ffe)."""
    out = bytearray()
    for line in data.decode("ascii", errors="replace").splitlines():
        line = line.strip()
        if not line.startswith(":") or len(line) < 11:
            continue
        length = int(line[1:3], 16)
        addr = int(line[3:7], 16)
        rectype = int(line[7:9], 16)
        if rectype == 0 and addr < 0x1FFE:
            out.extend(bytes.fromhex(line[9:9 + length * 2]))
    return bytes(out)


def assemble_pasm(binary: str, src: str, flags: List[str], fmt: str, tmpdir: str) -> Tuple[Optional[bytes], Optional[str]]:
    in_path = os.path.join(tmpdir, "in.s")
    out_path = os.path.join(tmpdir, f"out.{fmt}")
    with open(in_path, "w", encoding="utf-8") as f:
        f.write(src)
    cmd = [binary, *flags, "-F", fmt, "-o", out_path, in_path]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        err = (r.stderr + " " + r.stdout).strip()
        return None, err or f"exit {r.returncode}"
    with open(out_path, "rb") as f:
        raw = f.read()
    return (decode_ihex(raw) if fmt == "hex" else raw), None


def assemble_oracle(oracle_cmd: str, src: str, oracle_header: Optional[str], tmpdir: str) -> Tuple[Optional[bytes], Optional[str]]:
    parts = shlex.split(oracle_cmd)
    if not shutil.which(parts[0]):
        return None, f"oracle '{parts[0]}' not found"
    in_path = os.path.join(tmpdir, "ora.s")
    obj_path = os.path.join(tmpdir, "ora.o")
    bin_path = os.path.join(tmpdir, "ora.bin")
    with open(in_path, "w", encoding="utf-8") as f:
        f.write(".text\n")
        if oracle_header:
            f.write(oracle_header + "\n")
        f.write(src + "\n")
    r = subprocess.run([*parts, "-o", obj_path, in_path], capture_output=True, text=True)
    if r.returncode != 0:
        return None, f"oracle error: {r.stderr.strip()}"
    r2 = subprocess.run(["objcopy", "-O", "binary", "-j", ".text", obj_path, bin_path], capture_output=True, text=True)
    if r2.returncode != 0:
        return None, f"objcopy error: {r2.stderr.strip()}"
    with open(bin_path, "rb") as f:
        return f.read(), None


def run_target(arch: str, use_oracle: bool, show_coverage: bool) -> Tuple[int, int]:
    test_path = os.path.join(ROOT, arch, "isa.test")
    cases = parse_test_file(test_path)
    binary = ensure_binary(arch)

    passed = 0
    failed = 0

    with tempfile.TemporaryDirectory() as tmpdir:
        # Group consecutive batchable positive cases (same flags/fmt/headers, single-line, bin)
        idx = 0
        while idx < len(cases):
            c = cases[idx]
            if c.expected is not None and c.fmt == "bin" and not c.is_multiline:
                batch = [c]
                idx += 1
                while idx < len(cases):
                    nxt = cases[idx]
                    if (nxt.expected is not None and nxt.fmt == "bin" and not nxt.is_multiline
                            and nxt.flags == c.flags and nxt.headers == c.headers):
                        batch.append(nxt)
                        idx += 1
                    else:
                        break
                src = "\n".join(c.headers + [b.asm for b in batch]) + "\n"
                expected_all = b"".join(b.expected for b in batch if b.expected is not None)
                actual_all, err = assemble_pasm(binary, src, c.flags, "bin", tmpdir)
                if err is None and actual_all == expected_all:
                    passed += len(batch)
                else:
                    # Fall back to per-case assembly to report exact failing line(s)
                    for b in batch:
                        bsrc = "\n".join(b.headers + [b.asm]) + "\n"
                        actual, berr = assemble_pasm(binary, bsrc, b.flags, b.fmt, tmpdir)
                        if berr is not None:
                            print(f"FAIL [{arch}] {arch}/isa.test:{b.line}: {b.asm}\n  error: {berr}")
                            failed += 1
                        elif actual != b.expected:
                            print(
                                f"FAIL [{arch}] {arch}/isa.test:{b.line}: {b.asm}\n"
                                f"  expected: {b.expected.hex(' ')}\n"
                                f"  actual:   {actual.hex(' ')}"
                            )
                            failed += 1
                        else:
                            passed += 1
            else:
                idx += 1
                src = "\n".join(c.headers + [c.asm]) + "\n"
                actual, err = assemble_pasm(binary, src, c.flags, c.fmt, tmpdir)
                if c.expected is None:
                    # Negative test: must fail
                    if err is None:
                        print(f"FAIL [{arch}] {arch}/isa.test:{c.line}: expected error for '@error {c.asm}', but assembled to {actual.hex(' ')}")
                        failed += 1
                    else:
                        passed += 1
                else:
                    if err is not None:
                        print(f"FAIL [{arch}] {arch}/isa.test:{c.line}: {c.asm.splitlines()[0]}\n  error: {err}")
                        failed += 1
                    elif actual != c.expected:
                        print(
                            f"FAIL [{arch}] {arch}/isa.test:{c.line}: {c.asm.splitlines()[0]}\n"
                            f"  expected: {c.expected.hex(' ')}\n"
                            f"  actual:   {actual.hex(' ')}"
                        )
                        failed += 1
                    else:
                        passed += 1

        if use_oracle:
            ora_ok = 0
            ora_fail = 0
            for c in cases:
                if c.expected is None or not c.oracle or c.oracle_skip:
                    continue
                obytes, oerr = assemble_oracle(c.oracle, c.asm, c.oracle_header, tmpdir)
                if oerr is not None:
                    print(f"ORACLE FAIL [{arch}] {arch}/isa.test:{c.line}: {c.asm.splitlines()[0]} ({oerr})")
                    ora_fail += 1
                elif obytes != c.expected:
                    print(
                        f"ORACLE DIFF [{arch}] {arch}/isa.test:{c.line}: {c.asm.splitlines()[0]}\n"
                        f"  isa.test: {c.expected.hex(' ')}\n"
                        f"  oracle:   {obytes.hex(' ')}"
                    )
                    ora_fail += 1
                else:
                    ora_ok += 1
            print(f"ORACLE [{arch}]: {ora_ok}/{ora_ok + ora_fail} matched")
            failed += ora_fail

    status = "PASS" if failed == 0 else "FAIL"
    print(f"{status} [{arch}/isa]: {passed} passed, {failed} failed")

    if show_coverage:
        report_coverage(arch, cases)

    return passed, failed


def extract_mnemonics(arch: str) -> Set[str]:
    """Preprocess <arch>/keywords.inc with <arch>/machdef.h to get active mnemonics."""
    machdef = os.path.join(ROOT, arch, "machdef.h")
    machh = os.path.join(ROOT, arch, "mach.h")
    kwfile = os.path.join(ROOT, arch, "keywords.inc")
    with tempfile.NamedTemporaryFile(mode="w", suffix=".c", delete=False) as f:
        f.write(f'#include "{machdef}"\n')
        if os.path.exists(machh):
            f.write(f'#include "{machh}"\n')
        f.write(f'#include "{kwfile}"\n')
        wrapper = f.name
    try:
        r = subprocess.run(
            ["cc", "-E", "-P", f"-I{ROOT}", f"-I{os.path.join(ROOT, arch)}", wrapper],
            capture_output=True, text=True,
        )
        text = r.stdout if r.returncode == 0 else open(kwfile, encoding="utf-8").read()
    finally:
        if os.path.exists(wrapper):
            os.unlink(wrapper)

    mnemonics: Set[str] = set()
    for m in re.finditer(r'\{\s*0\s*,\s*([^,]+?)\s*,\s*[^,]+?\s*,\s*"([^"]+)"\s*\}', text):
        tok = m.group(1).strip()
        name = m.group(2).strip()
        if tok.startswith("PSEUDOOP_") or tok.startswith("'") or tok in NON_MNEMONIC_TOKENS:
            continue
        if name.startswith(".") or name.startswith("%") or name == "$":
            continue
        mnemonics.add(name.lower())
    return mnemonics


def report_coverage(arch: str, cases: List[TestCase]) -> None:
    defined = extract_mnemonics(arch)
    tested: Set[str] = set()
    for c in cases:
        if c.expected is None:
            continue
        for line in c.asm.splitlines():
            s = line.strip()
            if not s or s.endswith(":"):
                continue
            # Strip leading label if 'lbl: instr'
            if ":" in s.split()[0]:
                parts = s.split(":", 1)
                s = parts[1].strip()
                if not s:
                    continue
            first = s.split()[0].lower()
            tested.add(first)
    covered = defined & tested
    missing = sorted(defined - tested)
    pct = (100.0 * len(covered) / len(defined)) if defined else 100.0
    print(f"COVERAGE [{arch}]: {len(covered)}/{len(defined)} mnemonics ({pct:.1f}%)")
    if missing:
        preview = ", ".join(missing[:25])
        more = f" (+{len(missing) - 25} more)" if len(missing) > 25 else ""
        print(f"  untested: {preview}{more}")


def discover_targets() -> List[str]:
    paths = sorted(glob.glob(os.path.join(ROOT, "*", "isa.test")))
    return [os.path.basename(os.path.dirname(p)) for p in paths]


def main() -> int:
    ap = argparse.ArgumentParser(description="Run per-target pasm ISA tests.")
    ap.add_argument("targets", nargs="*", help="Target architectures to test (default: all with isa.test)")
    ap.add_argument("--coverage", action="store_true", help="Report mnemonic coverage against keywords.inc")
    ap.add_argument("--oracle", action="store_true", help="Cross-check expected bytes against @oracle assembler")
    args = ap.parse_args()

    targets = args.targets if args.targets else discover_targets()
    if not targets:
        print("No <arch>/isa.test files found.")
        return 0

    total_pass = 0
    total_fail = 0
    for arch in targets:
        test_path = os.path.join(ROOT, arch, "isa.test")
        if not os.path.exists(test_path):
            print(f"SKIP [{arch}]: no {arch}/isa.test")
            continue
        p, f = run_target(arch, use_oracle=args.oracle, show_coverage=args.coverage)
        total_pass += p
        total_fail += f

    print(f"ISA Summary: {total_pass} passed, {total_fail} failed")
    return 1 if total_fail else 0


if __name__ == "__main__":
    sys.exit(main())
