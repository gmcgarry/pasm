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

# STM8 unified operand addressing modes
check_bin stm8 "mov-ldw" ".sect .text
mov 0x1234, #0x56
mov 0x10, 0x20
mov 0x1000, 0x2000
ldw x, #0x1234
ldw y, x
ldw x, y
ldw x, (0x10, x)
ldw (0x10, x), y
ldw x, [0x20]
ldw x, [0x20.w]" "355612344520105520001000ae1234909393ee10ef1092ce2072ce0020"

check_bin stm8 "rm-rmw-stack" ".sect .text
ld a, #0x42
ld 0x10, a
ld a, (0x04, sp)
ld (0x04, sp), a
inc 0x10
inc 0x1234
cpw x, #0x1000
cpw y, #0x1000
push a
pop a" "a642b7107b046b043c10725c1234a3100090a310008884"

# PIC14 4-bank BANKSEL (banks 0, 1, 2, 3 -> RP0=STATUS<5>, RP1=STATUS<6>)
check_format pic hex ":1000000083120313831603138312031783160317" "banksel 0x000
banksel 0x085
banksel 0x105
banksel 0x185"

# PIC12 baseline runtime ISA selection via .device p12f508
check_format pic hex ":10000000420C2500C501E501A3051009200A0600" ".device p12f508
movlw 0x42
movwf 0x05
addwf 0x05, w
addwf 0x05, f
bsf 0x03, 5
call 0x10
goto 0x20
tris 6"

check_format pic hex ":0800000002004108A405C404" ".device p12f508
option
.dt 0x41
banksel 0x20"

# Negative test: PIC14-only instruction rejected on PIC12
printf '.device p12f508\nreturn\n' > "$TMPDIR/pic12_bad.s"
if ./pasm-pic -F hex -o "$TMPDIR/pic12_bad.hex" "$TMPDIR/pic12_bad.s" >/dev/null 2>&1; then
	echo "FAIL [pic/pic12-reject-return]: expected error for PIC14-only instruction"
	FAIL=$((FAIL + 1))
else
	echo "PASS [pic/pic12-reject-return]"
	PASS=$((PASS + 1))
fi

# Output format checks (Intel HEX and Motorola S-Record)
check_format avr  hex   ":"  "nop"
check_format 68k  srec2 "S0" "nop"

echo "Summary: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
