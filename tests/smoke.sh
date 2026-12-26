#!/bin/sh
set -eu

TMPDIR="$(mktemp -d)"
trap 'rm -rf "$TMPDIR"' EXIT

PASS=0
FAIL=0

check_bin() {
	arch="$1"
	name="$2"
	src="$3"
	expected_hex="$4"

	bin="./pasm-$arch"
	if [ ! -x "$bin" ]; then
		make --no-print-directory MACH="$arch" >/dev/null
	fi

	printf '%s\n' "$src" > "$TMPDIR/in.s"
	if ! "$bin" -F bin -o "$TMPDIR/out.bin" "$TMPDIR/in.s" >/dev/null 2>&1; then
		echo "FAIL [$arch/$name]: assembler failed"
		FAIL=$((FAIL + 1))
		return
	fi

	actual_hex="$(od -An -tx1 -v "$TMPDIR/out.bin" | tr -d ' \n\r\t')"
	if [ "$actual_hex" != "$expected_hex" ]; then
		echo "FAIL [$arch/$name]: expected=$expected_hex actual=$actual_hex"
		FAIL=$((FAIL + 1))
		return
	fi

	echo "PASS [$arch/$name]"
	PASS=$((PASS + 1))
}

check_format() {
	arch="$1"
	fmt="$2"
	prefix="$3"
	src="$4"

	bin="./pasm-$arch"
	if [ ! -x "$bin" ]; then
		make --no-print-directory MACH="$arch" >/dev/null
	fi

	printf '%s\n' "$src" > "$TMPDIR/in.s"
	if ! "$bin" -F "$fmt" -o "$TMPDIR/out.$fmt" "$TMPDIR/in.s" >/dev/null 2>&1; then
		echo "FAIL [$arch/fmt-$fmt]: assembler failed"
		FAIL=$((FAIL + 1))
		return
	fi

	first_line="$(head -n 1 "$TMPDIR/out.$fmt")"
	case "$first_line" in
		"$prefix"*)
			echo "PASS [$arch/fmt-$fmt]"
			PASS=$((PASS + 1))
			;;
		*)
			echo "FAIL [$arch/fmt-$fmt]: unexpected first line '$first_line'"
			FAIL=$((FAIL + 1))
			;;
	esac
}

# Core instructions & expressions across representative targets
check_bin 6502  "basic" "lda #0x42
sta 0x10
rts" "a942851060"

check_bin 8080  "basic" "mvi a, 0x42
nop
ret" "3e4200c9"

check_bin 8051  "basic" "mov a, #0x42
nop
ret" "74420022"

check_bin 6809  "basic" "nop
rts" "1239"

check_bin 68k   "basic" "nop
rts" "4e714e75"

check_bin avr   "basic" "ldi r16, 0x42
nop
ret" "02e400000895"

check_bin pdp11 "basic" "nop
rts pc" "a0008700"

check_bin i386  "basic" ".sect .text
nop
ret" "90c3"

# Core directives & expression evaluation (including '*' in combine)
check_bin 6502  "directives" ".byte 2*3+1
.asciz \"HI\"" "07484900"

# Output format checks (Intel HEX and Motorola S-Record)
check_format avr  hex   ":"  "nop"
check_format 68k  srec2 "S0" "nop"

echo "Summary: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
