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

# i386 32-bit: operand sizes, shld/shrd, imul, FPU fcomi/fstsw, arpl
check_bin i386  "x86-32" ".sect .text
movw \$0x1234, (%ebx)
shldl \$3, %eax, %ebx
imull \$5, %ecx, %eax
fcomip %st(1), %st
fnstsw %ax
arpl %ax, %bx" "66c70334120fa4c3036bc105dff1dfe063c3"

# x86-64 (.code64): REX.W/R/X/B, R8..R15, r12/r13 SIB/disp, RIP-relative, imm64, inc/dec, movslq, syscall
check_bin i386  "x86-64" ".sect .text
.code64
pushq %r8
movq \$0x123456789abcdef0, %rax
movq 0x40(%r8,%r12,8), %r15
movq (%r13), %r9
movb %r9b, %sil
incq %rax
movslq %r8d, %r9
leaq target(%rip), %rdi
addq \$1, target(%rip)
syscall
popq %r8
retq
target:" "415048b8f0debc9a785634124f8b7ce0404d8b4d004488ce48ffc04d63c8488d3d0d00000048830505000000010f054158c3"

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

# Scanner binary suffix & 8051 XCHD / register alias fixes
check_bin 8051  "scanner-xchd" "mov a, #10000000b
mov a, #00001000b
xchd a, @r1" "74807408d7"

# 8080 HEXPREFIX '$' and ASC_DOT '$'
check_bin 8080  "hex-dot" "mvi a, \$ff
jmp \$" "3effc30200"

# AVR BITSET, BITLOAD, CBR (~K), MULS, BINPREFIX '%'
check_bin avr   "fixes" "bset 2
cbr r16, 0x0f
muls r16, r17
ldi r16, %10100101" "2894007f010205ea"

# MSP430 emulated Format-I CLR &abs, &0, and >=0x8000 flash
check_bin msp430 "fixes" ".sect .text
.org 0xc000
clr &0x0200
mov &0, r4" "8243000214420000"

# STM8 signed branches, sra/sraw, swap, tnz, wfe
check_bin stm8  "fixes" ".sect .text
lbl:
jrsge lbl
sra a
swap a
tnz a
wfe" "2cfe474e4d728f"

# RISC-V x7, sub, li sign-ext compensation (+0x800), and RV64 (.rv64)
check_bin riscv "fixes" ".sect .text
sub x7, x1, x2
li x7, 0x800" "b3832040b713000093830380"

check_bin riscv "rv64" ".rv64
ld a0, 16(sp)
addw a0, a1, a2
slli a0, a1, 40" "033501013b85c50013958502"

# Thumb UXTH, BKPT, IT EQ
check_bin thumb "fixes" ".sect .text
uxth r0, r1
bkpt #1
it eq" "88b201be08bf"

# Xtensa MOVI negative 12-bit immediate
check_bin xtensa "movi-neg" ".sect .text
movi a2, -1" "22afff"

# Z8 (SAM88RC) big-endian CALL (0xF6) and unconditional JP (0x8D)
check_bin z8    "fixes" "call 0x1234
jp 0x5678" "f612348d5678"

# MPASM B'...' / H'...' / D'...' / O'...' radix literals in PIC
check_format pic hex ":0800000038305A3010300F30" "movlw B'00111000'
movlw H'5A'
movlw D'16'
movlw O'17'"

# ARM dotted suffixes (.EQ, .L)
check_bin arm   "dotted" ".sect .text
add.eq r0, r1, r2" "02008100"

# AArch64 (including Apple Silicon syntax)
check_bin aarch64 "apple-arm64" ".section __TEXT,__text,regular,pure_instructions
.globl _start
.p2align 2
_start:
stp fp, lr, [sp, #-16]!
mov fp, sp
mov x0, 42
ldp fp, lr, [sp], #16
ret" "fd7bbfa9fd030091400580d2fd7bc1a8c0035fd6"

# MIPS integer ADD and FP ADD.S (no keyword shadowing)
check_bin mips  "int-fp" ".sect .text
add r1, r2, r3
add.s f0, f2, f4" "2008430000100446"

# 1802, 6800, csky (completing all 20 targets)
check_bin 1802  "basic" "ldi 0x42
inc r1
nop" "f84211c4"

check_bin 6800  "basic" "ldaa #0x42
nop
rts" "86420139"

check_bin 6805  "basic" "lda #0x42
nop
rts" "a6429d81"

check_bin csky  "basic" ".sect .text
addu r1, r2
bkpt" "48600000"

# PIC MPASM default hex radix (59 -> 0x59) and .radix 0t10 override (59 -> 0x3B)
check_format pic hex ":0400000059303B30" "movlw 59
.radix 0t10
movlw 59"

# MSP430 IGNORECASE_KEYWORDS: case-insensitive opcodes, case-sensitive symbols
check_bin msp430 "case-sym" ".sect .text
.equ DELAY, 0x1234
delay:
MOV #DELAY, r4
jmp delay" "34403412fd3f"

check_bin aarch64 "text-data-const" ".data
.const
.text
nop" "1f2003d5"

# Output format checks (Intel HEX and Motorola S-Record)
check_format avr  hex   ":"  "nop"
check_format 68k  srec2 "S0" "nop"

# Driver checks: -I search path, relative .include, multi-error reporting, -W/-w
inc_dir="$TMPDIR/inc"
sub_dir="$TMPDIR/sub"
mkdir -p "$inc_dir" "$sub_dir"
printf '.equ VAL, 0x42\n' > "$inc_dir/defs.inc"
printf '.byte VAL\n' > "$sub_dir/rel.inc"
printf '.include "defs.inc"\n.include "rel.inc"\n' > "$sub_dir/main.s"
if ./pasm-i386 -I "$inc_dir" -F bin -o "$TMPDIR/inc.bin" "$sub_dir/main.s" 2>"$TMPDIR/err"; then
	got=$(od -An -tx1 -v "$TMPDIR/inc.bin" | tr -d ' \n')
	if [ "$got" = "42" ]; then
		echo "PASS [driver/include-path]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [driver/include-path]: got $got expected 42"
		FAIL=$((FAIL + 1))
	fi
else
	echo "FAIL [driver/include-path]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

printf '.byte undef_a\n.byte undef_b\n' > "$TMPDIR/multi.s"
if ./pasm-i386 -F bin -o "$TMPDIR/multi.bin" "$TMPDIR/multi.s" 2>"$TMPDIR/err"; then
	echo "FAIL [driver/multi-error]: unexpectedly succeeded"
	FAIL=$((FAIL + 1))
elif grep -q "undef_a" "$TMPDIR/err" && grep -q "undef_b" "$TMPDIR/err"; then
	echo "PASS [driver/multi-error]"
	PASS=$((PASS + 1))
else
	echo "FAIL [driver/multi-error]: expected both errors, got: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

printf 'unused_sym:\n.byte 1\n' > "$TMPDIR/warn.s"
if ./pasm-i386 -W -F bin -o "$TMPDIR/warn.bin" "$TMPDIR/warn.s" 2>"$TMPDIR/err" && grep -q "unused local symbol unused_sym" "$TMPDIR/err"; then
	echo "PASS [driver/warn-unused]"
	PASS=$((PASS + 1))
else
	echo "FAIL [driver/warn-unused]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

printf 'movq %%rax, %%rbx, %%rcx\n' > "$TMPDIR/inc_err.s"
printf '.include "inc_err.s"\n' > "$TMPDIR/main_inc_err.s"
if ./pasm-i386 -F bin -o "$TMPDIR/inc_err.bin" "$TMPDIR/main_inc_err.s" 2>"$TMPDIR/err"; then
	echo "FAIL [driver/include-lineno]: unexpectedly succeeded"
	FAIL=$((FAIL + 1))
elif grep -q '"inc_err.s", line 1:' "$TMPDIR/err"; then
	echo "PASS [driver/include-lineno]"
	PASS=$((PASS + 1))
else
	echo "FAIL [driver/include-lineno]: expected line 1, got: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

rm -f "$TMPDIR/pass3_err.bin"
printf 'addi a2, a3, 200\n' > "$TMPDIR/pass3_err.s"
if ./pasm-xtensa -F bin -o "$TMPDIR/pass3_err.bin" "$TMPDIR/pass3_err.s" 2>"$TMPDIR/err"; then
	echo "FAIL [driver/pass3-unlink]: unexpectedly succeeded"
	FAIL=$((FAIL + 1))
elif [ ! -e "$TMPDIR/pass3_err.bin" ]; then
	echo "PASS [driver/pass3-unlink]"
	PASS=$((PASS + 1))
else
	echo "FAIL [driver/pass3-unlink]: partial output file was left behind"
	FAIL=$((FAIL + 1))
fi

# Phase 1: Conditionals (.if/.elseif/.else/.endif, .ifdef/.ifndef, -D, .error)
printf '.if MODE == 1\n.byte 0x11\n.elseif MODE == 2\n.byte 0x22\n.else\n.byte 0x33\n.endif\n.ifdef FLAG\n.byte 0xAA\n.endif\n.ifndef NOFLAG\n.byte 0xBB\n.endif\n.if 0\nthis is invalid syntax!\n.endif\n' > "$TMPDIR/cond.s"
if ./pasm-i386 -DMODE=2 -DFLAG -F bin -o "$TMPDIR/cond.bin" "$TMPDIR/cond.s" 2>"$TMPDIR/err"; then
	got=$(od -An -tx1 -v "$TMPDIR/cond.bin" | tr -d ' \n')
	if [ "$got" = "22aabb" ]; then
		echo "PASS [macro/conditionals]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [macro/conditionals]: got $got expected 22aabb"
		FAIL=$((FAIL + 1))
	fi
else
	echo "FAIL [macro/conditionals]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

printf '.error "boom"\n' > "$TMPDIR/errdir.s"
if ./pasm-i386 -F bin -o "$TMPDIR/errdir.bin" "$TMPDIR/errdir.s" 2>"$TMPDIR/err"; then
	echo "FAIL [macro/error-directive]: unexpectedly succeeded"
	FAIL=$((FAIL + 1))
elif grep -q "boom" "$TMPDIR/err"; then
	echo "PASS [macro/error-directive]"
	PASS=$((PASS + 1))
else
	echo "FAIL [macro/error-directive]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

# Phase 2: Repeats (.rept, .irp, .irpc)
check_bin i386 "macro/repeats" ".rept 3
.byte 0x90
.endr
.irp v, 1, 2, 3
.byte \\v
.endr
.irpc c, AB
.byte '\\c'
.endr" "9090900102034142"

# Phase 3: Native macros (params, defaults, :req, :vararg, \@, \#, \(), .ifb, .exitm, .purgem)
check_bin i386 "macro/native" ".macro emit2b a:req, b=0x55
.byte \\a, \\b
.endm
.macro emit_list first, rest:vararg
.byte \\first
.ifnb \\rest
.byte \\rest
.endif
.endm
.macro uniq_lbl
L_\\@:
.byte \\#
.endm
.macro early x
.byte \\x
.exitm
.byte 0xFF
.endm
emit2b 0x10
emit2b 0x20, 0x30
emit_list 1, 2, 3
uniq_lbl a, b
uniq_lbl c
early 0x77
.purgem early" "10552030010203020177"

# Macro error diagnostics & keyword-redefinition rejection
printf '.macro nop\n.byte 1\n.endm\n' > "$TMPDIR/redef.s"
if ./pasm-i386 -F bin -o "$TMPDIR/redef.bin" "$TMPDIR/redef.s" 2>"$TMPDIR/err"; then
	echo "FAIL [macro/reject-keyword]: unexpectedly succeeded"
	FAIL=$((FAIL + 1))
elif grep -q "cannot redefine keyword" "$TMPDIR/err"; then
	echo "PASS [macro/reject-keyword]"
	PASS=$((PASS + 1))
else
	echo "FAIL [macro/reject-keyword]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

printf '.macro badm\n.byte undef_in_macro\n.endm\nbadm\n' > "$TMPDIR/inmac.s"
if ./pasm-i386 -F bin -o "$TMPDIR/inmac.bin" "$TMPDIR/inmac.s" 2>"$TMPDIR/err"; then
	echo "FAIL [macro/error-context]: unexpectedly succeeded"
	FAIL=$((FAIL + 1))
else
	echo "PASS [macro/error-context]"
	PASS=$((PASS + 1))
fi

# Phase 4: COMPAT_* dialect conformance (aarch64 Apple, 68k Motorola, avr AVRASM, 8080 Intel)
check_bin aarch64 "macro/dialect-apple" ".macro addimm dst, src, imm
add \$dst, \$src, #\$imm
.endmacro
addimm x0, x1, 42" "20a80091"

check_bin 68k "macro/dialect-motorola" "ld2 MACRO
moveq #\\1, d0
moveq #NARG, d1
MEXIT
nop
ENDM
ld2 7, 9" "70077202"

check_bin avr "macro/dialect-avrasm" ".MACRO load2
ldi @0, @1
.ENDMACRO
load2 r16, 0x42" "02e4"

check_bin 8080 "macro/dialect-intel" "emitpair MACRO a, b
LOCAL skip
jmp skip
skip:
.byte a, b
ENDM
emitpair 0x11, 0x22" "c303001122"

check_bin avr "device-ignore" ".device atmega328p
.if %1010 == 0Ah
nop
.endif" "0000"

# Phase 5: -E macro-expanded source dump (including .include)
printf '.byte 0x99\n' > "$TMPDIR/inc_e.s"
printf '.macro b2 x\n.byte \\x, \\x\n.endm\nb2 0x42\n.include "inc_e.s"\n' > "$TMPDIR/exp.s"
exp_out=$(./pasm-i386 -E "$TMPDIR/exp.s")
if printf '%s\n' "$exp_out" | grep -q '\.byte 0x42, 0x42' && printf '%s\n' "$exp_out" | grep -q '\.byte 0x99'; then
	echo "PASS [macro/dump-E]"
	PASS=$((PASS + 1))
else
	echo "FAIL [macro/dump-E]: $exp_out"
	FAIL=$((FAIL + 1))
fi

# Compiler compatibility directives (COMPAT_GAS, COMPAT_SDCC, COMPAT_CA65)
check_bin i386 "compat/gas-sections" ".text
.globl start
start:
nop
.rodata
.byte 0x42
.data
.byte 0x99
.bss
.space 2" "904299"

check_bin 8051 "compat/sdcc-8051" ".module testmod
.globl _main
.area CODE (ABS)
_main:
nop
.db 0x11, 0x22
.dw 0x3344
.ds 2
.db 0xff" "00112233440000ff"

check_bin stm8 "compat/sdcc-stm8" ".module stm8mod
.globl _entry
.area CODE (REL,CON)
_entry:
nop
.db 0xaa
.dw 0x1234
.ds 1
.db 0xbb" "9daa123400bb"

check_bin 8080 "compat/sdcc-8080" ".module zmod
.globl _start
.area _CODE (REL,CON)
_start:
nop
.db 0x55
.dw 0x1234" "00553412"

check_bin 6502 "compat/ca65" ".segment \"CODE\"
.import ext1, ext2
.export _main
.proc _main
nop
rts
.endproc
.segment \"RODATA\"
.res 2
.res 2, 0xaa" "ea600000aaaa"

# ELF64 (AMD64) and ELF32 (i386) object output + host link/run
cat << 'EOF' > "$TMPDIR/elf64.s"
.file "elf64.s"
.rodata
ro_val:
	.long 10
.data
data_val:
	.long 20
ptr_to_ro:
	.quad ro_val
.bss
bss_acc:
	.space 4
.text
.globl compute
.type compute, @function
compute:
	pushq %rbp
	movq %rsp, %rbp
	movl ro_val(%rip), %eax
	addl data_val(%rip), %eax
	movl %eax, bss_acc(%rip)
	movl bss_acc(%rip), %edi
	call add_twelve
	popq %rbp
	ret
.size compute, . - compute
EOF
if ./pasm-i386 -m64 -u -F elf -o "$TMPDIR/elf64.o" "$TMPDIR/elf64.s" 2>"$TMPDIR/err"; then
	if command -v readelf >/dev/null 2>&1 && \
	   readelf -h "$TMPDIR/elf64.o" | grep -q "ELF64" && \
	   readelf -r "$TMPDIR/elf64.o" | grep -q "R_X86_64_64" && \
	   readelf -r "$TMPDIR/elf64.o" | grep -q "R_X86_64_PLT32" && \
	   readelf -s "$TMPDIR/elf64.o" | grep -q "35 FUNC.*GLOBAL.*compute"; then
		echo "PASS [i386/elf64-readelf]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [i386/elf64-readelf]: unexpected readelf output"
		FAIL=$((FAIL + 1))
	fi
	if [ "$(uname -m)" = "x86_64" ] && command -v cc >/dev/null 2>&1; then
		cat << 'EOF' > "$TMPDIR/elf64_main.c"
extern int compute(void);
int add_twelve(int x) { return x + 12; }
int main(void) { return compute() == 42 ? 0 : 1; }
EOF
		if cc -no-pie "$TMPDIR/elf64_main.c" "$TMPDIR/elf64.o" -o "$TMPDIR/elf64_prog" 2>/dev/null && \
		   "$TMPDIR/elf64_prog"; then
			echo "PASS [i386/elf64-link-run]"
			PASS=$((PASS + 1))
		else
			echo "FAIL [i386/elf64-link-run]: host link or execution failed"
			FAIL=$((FAIL + 1))
		fi
	fi
else
	echo "FAIL [i386/elf64-readelf]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

cat << 'EOF' > "$TMPDIR/jt.s"
	.text
.La:
	nop
	.section .rodata
	.align 8
.Lt:
	.long .La-.Lt
	.long .La-.Lt+4
	.quad .La-.Lt
EOF
if ./pasm-i386 --64 -F elf -o "$TMPDIR/jt.o" "$TMPDIR/jt.s" 2>"$TMPDIR/err" && \
   command -v readelf >/dev/null 2>&1 && \
   [ "$(readelf -W -r "$TMPDIR/jt.o" | grep -c 'R_X86_64_PC32.*\.text + [08]$')" = 2 ] && \
   readelf -W -r "$TMPDIR/jt.o" | grep -q "R_X86_64_PC64.*\.text + 8$"; then
	echo "PASS [i386/elf64-jumptable-pcsub]"
	PASS=$((PASS + 1))
else
	echo "FAIL [i386/elf64-jumptable-pcsub]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

cat << 'EOF' > "$TMPDIR/local_comm.s"
	.text
	leaq nmbuf.0(%rip), %rax
	ret
	.local nmbuf.0
	.comm nmbuf.0,200,32
EOF
if ./pasm-i386 --64 -F elf -o "$TMPDIR/local_comm.o" "$TMPDIR/local_comm.s" 2>"$TMPDIR/err" && \
   command -v readelf >/dev/null 2>&1 && \
   readelf -W -S "$TMPDIR/local_comm.o" | grep -q "\.bss .*NOBITS .* 32$" && \
   readelf -W -s "$TMPDIR/local_comm.o" | grep -q "200 .*LOCAL .*DEFAULT .* 2 nmbuf.0"; then
	echo "PASS [i386/elf64-local-comm]"
	PASS=$((PASS + 1))
else
	echo "FAIL [i386/elf64-local-comm]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

cat << 'EOF' > "$TMPDIR/dseg_sym.s"
	.text
	.globl dseg
	movq dseg(%rip), %rax
	ret
	.data
dseg:
	.quad 0
EOF
if ./pasm-i386 --64 -F elf -o "$TMPDIR/dseg_sym.o" "$TMPDIR/dseg_sym.s" 2>"$TMPDIR/err" && \
   command -v readelf >/dev/null 2>&1 && \
   readelf -W -s "$TMPDIR/dseg_sym.o" | grep -q "GLOBAL .* dseg$"; then
	echo "PASS [i386/elf64-dseg-sym]"
	PASS=$((PASS + 1))
else
	echo "FAIL [i386/elf64-dseg-sym]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

cat << 'EOF' > "$TMPDIR/mnem_sym.s"
	.text
	.globl add
	.type add, @function
add:
	call and@PLT
	call cmp@PLT
	call imul@PLT
	ret
	.size add, .-add
EOF
if ./pasm-i386 --64 -F elf -o "$TMPDIR/mnem_sym.o" "$TMPDIR/mnem_sym.s" 2>"$TMPDIR/err" && \
   command -v readelf >/dev/null 2>&1 && \
   readelf -W -s "$TMPDIR/mnem_sym.o" | grep -q "FUNC .*GLOBAL .* add$" && \
   readelf -W -r "$TMPDIR/mnem_sym.o" | grep -q "R_X86_64_PLT32.*and" && \
   readelf -W -r "$TMPDIR/mnem_sym.o" | grep -q "R_X86_64_PLT32.*cmp" && \
   readelf -W -r "$TMPDIR/mnem_sym.o" | grep -q "R_X86_64_PLT32.*imul"; then
	echo "PASS [i386/elf64-mnem-sym]"
	PASS=$((PASS + 1))
else
	echo "FAIL [i386/elf64-mnem-sym]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

cat << 'EOF' > "$TMPDIR/elf32.s"
.text
.globl f32
.type f32, @function
f32:
	movl val32, %eax
	call ext32
	ret
.size f32, . - f32
.data
val32:
	.long 99
EOF
if ./pasm-i386 -m32 -u -F elf -o "$TMPDIR/elf32.o" "$TMPDIR/elf32.s" 2>"$TMPDIR/err"; then
	if command -v readelf >/dev/null 2>&1 && \
	   readelf -h "$TMPDIR/elf32.o" | grep -q "ELF32" && \
	   readelf -r "$TMPDIR/elf32.o" | grep -q "R_386_32" && \
	   readelf -r "$TMPDIR/elf32.o" | grep -q "R_386_PC32" && \
	   readelf -s "$TMPDIR/elf32.o" | grep -q "11 FUNC.*GLOBAL.*f32"; then
		echo "PASS [i386/elf32-readelf]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [i386/elf32-readelf]: unexpected readelf output"
		FAIL=$((FAIL + 1))
	fi
else
	echo "FAIL [i386/elf32-readelf]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

cat << 'EOF' > "$TMPDIR/aarch64_elf.s"
.file "aarch64_elf.s"
.rodata
ro_val:
	.long 10
.data
data_val:
	.long 20
ptr_to_ro:
	.quad ro_val
.bss
bss_acc:
	.space 4
.text
.globl compute
.type compute, %function
compute:
	stp x29, x30, [sp, #-16]!
	mov x29, sp
	adrp x0, ro_val
	ldr w1, [x0, :lo12:ro_val]
	adrp x0, data_val
	add x0, x0, :lo12:data_val
	ldr w2, [x0]
	add w0, w1, w2
	adrp x1, bss_acc
	str w0, [x1, :lo12:bss_acc]
	bl add_twelve
	ldp x29, x30, [sp], #16
	ret
.size compute, . - compute
EOF
if ./pasm-aarch64 -u -F elf -o "$TMPDIR/aarch64_elf.o" "$TMPDIR/aarch64_elf.s" 2>"$TMPDIR/err"; then
	if command -v readelf >/dev/null 2>&1 && \
	   readelf -h "$TMPDIR/aarch64_elf.o" | grep -q "AArch64" && \
	   readelf -W -r "$TMPDIR/aarch64_elf.o" | grep -q "R_AARCH64_ABS64" && \
	   readelf -W -r "$TMPDIR/aarch64_elf.o" | grep -q "R_AARCH64_ADR_PREL_PG_HI21" && \
	   readelf -W -r "$TMPDIR/aarch64_elf.o" | grep -q "R_AARCH64_ADD_ABS_LO12_NC" && \
	   readelf -W -r "$TMPDIR/aarch64_elf.o" | grep -q "R_AARCH64_LDST32_ABS_LO12_NC" && \
	   readelf -W -r "$TMPDIR/aarch64_elf.o" | grep -q "R_AARCH64_CALL26" && \
	   readelf -W -s "$TMPDIR/aarch64_elf.o" | grep -q "52 FUNC.*GLOBAL.*compute"; then
		echo "PASS [aarch64/elf64-readelf]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [aarch64/elf64-readelf]: unexpected readelf output"
		FAIL=$((FAIL + 1))
	fi
else
	echo "FAIL [aarch64/elf64-readelf]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

# i386/x86-64 GCC features: .note.GNU-stack, .file/.ident, .comm align, weak reloc, movabsq, @GOTPCREL, endbr64
cat << 'EOF' > "$TMPDIR/elf64_gcc.s"
.file "elf64_gcc.c"
.text
.weak weak_fn
weak_fn:
	endbr64
	ret
.globl caller
.type caller, @function
caller:
	call weak_fn
	movabsq $ext_sym, %rax
	movq ext_sym@GOTPCREL(%rip), %rcx
	ret
.size caller, . - caller
.comm ext_buf, 32, 16
.globl ext_buf
.ident "GCC: test"
.section .note.GNU-stack,"",@progbits
EOF
if ./pasm-i386 -m64 -u -F elf -o "$TMPDIR/elf64_gcc.o" "$TMPDIR/elf64_gcc.s" 2>"$TMPDIR/err"; then
	if command -v readelf >/dev/null 2>&1 && \
	   readelf -W -S "$TMPDIR/elf64_gcc.o" | grep -q '\.note\.GNU-stack' && \
	   readelf -W -s "$TMPDIR/elf64_gcc.o" | grep -q 'FILE.*elf64_gcc\.c' && \
	   readelf -W -s "$TMPDIR/elf64_gcc.o" | grep -q '0000000000000010.*32.*COM.*ext_buf' && \
	   readelf -W -r "$TMPDIR/elf64_gcc.o" | grep -q 'R_X86_64_PLT32.*weak_fn' && \
	   readelf -W -r "$TMPDIR/elf64_gcc.o" | grep -q 'R_X86_64_64.*ext_sym' && \
	   readelf -W -r "$TMPDIR/elf64_gcc.o" | grep -q 'R_X86_64_GOTPCREL.*ext_sym'; then
		echo "PASS [i386/elf64-gcc-features]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [i386/elf64-gcc-features]: unexpected readelf output"
		FAIL=$((FAIL + 1))
	fi
else
	echo "FAIL [i386/elf64-gcc-features]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

# End-to-end gcc -B drop-in assembler test on x86_64 hosts
if [ "$(uname -m)" = "x86_64" ] && command -v gcc >/dev/null 2>&1; then
	mkdir -p "$TMPDIR/pasm-bin"
	ln -sf "$(pwd)/pasm-i386" "$TMPDIR/pasm-bin/as"
	cat << 'EOF' > "$TMPDIR/gcc_hw.c"
#include <stdio.h>
int main(void) { puts("pasm-gcc-ok"); return 0; }
EOF
	if gcc -B "$TMPDIR/pasm-bin" "$TMPDIR/gcc_hw.c" -o "$TMPDIR/gcc_hw" 2>"$TMPDIR/err" && \
	   [ "$("$TMPDIR/gcc_hw")" = "pasm-gcc-ok" ]; then
		echo "PASS [i386/gcc-dropin-as]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [i386/gcc-dropin-as]: $(cat "$TMPDIR/err")"
		FAIL=$((FAIL + 1))
	fi
	cat << 'EOF' > "$TMPDIR/gcc_fp.c"
#include <stdio.h>
double compute_fp(int a, float b, double c) {
	double x = (double)a + (double)b * c;
	if (x > 10.0)
		x = (x - 2.0) / 2.0;
	return x;
}
int main(void) {
	double r = compute_fp(4, 3.0f, 4.0);
	return ((int)r == 7) ? 0 : 1;
}
EOF
	if gcc -B "$TMPDIR/pasm-bin" "$TMPDIR/gcc_fp.c" -o "$TMPDIR/gcc_fp" 2>"$TMPDIR/err" && \
	   "$TMPDIR/gcc_fp"; then
		echo "PASS [i386/gcc-dropin-fp]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [i386/gcc-dropin-fp]: $(cat "$TMPDIR/err")"
		FAIL=$((FAIL + 1))
	fi
	cat << 'EOF' > "$TMPDIR/gcc_o2.c"
#include <stdio.h>
__attribute__((noinline))
long max_or_add(long a, long b, int flag) {
	long m = (a > b) ? a : b;
	return flag ? m + 1 : m - 1;
}
__attribute__((noinline))
double sum_fp(const double *arr, int n) {
	double s = 0.0;
	for (int i = 0; i < n; i++)
		s += arr[i] * 2.0;
	return s;
}
int main(void) {
	double vals[4] = { 1.5, 2.5, 3.0, 4.0 };
	long m = max_or_add(10, 25, 1);
	double s = sum_fp(vals, 4);
	return (m == 26 && (int)s == 22) ? 0 : 1;
}
EOF
	if gcc -O2 -B "$TMPDIR/pasm-bin" "$TMPDIR/gcc_o2.c" -o "$TMPDIR/gcc_o2" 2>"$TMPDIR/err" && \
	   "$TMPDIR/gcc_o2"; then
		echo "PASS [i386/gcc-dropin-o2]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [i386/gcc-dropin-o2]: $(cat "$TMPDIR/err")"
		FAIL=$((FAIL + 1))
	fi
fi

# aarch64 PIE/GOT relocations (:got: and :got_lo12:)
cat << 'EOF' > "$TMPDIR/a64_got.s"
.text
.globl get_ext
get_ext:
	adrp x0, :got:ext_var
	ldr x0, [x0, :got_lo12:ext_var]
	ret
EOF
if ./pasm-aarch64 -u -F elf -o "$TMPDIR/a64_got.o" "$TMPDIR/a64_got.s" 2>"$TMPDIR/err"; then
	if command -v readelf >/dev/null 2>&1 && \
	   readelf -W -r "$TMPDIR/a64_got.o" | grep -q 'R_AARCH64_ADR_GOT_PAGE' && \
	   readelf -W -r "$TMPDIR/a64_got.o" | grep -q 'R_AARCH64_LD64_GOT_LO12_NC'; then
		echo "PASS [aarch64/elf64-got]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [aarch64/elf64-got]: unexpected readelf output"
		FAIL=$((FAIL + 1))
	fi
else
	echo "FAIL [aarch64/elf64-got]: $(cat "$TMPDIR/err")"
	FAIL=$((FAIL + 1))
fi

# Cross-target ELF header & instruction-level relocation verification
for spec in \
	"riscv:-m64:RISC-V:jal ext_fn:R_RISCV_JAL" \
	"arm::ARM:bl ext_fn:R_ARM_CALL" \
	"thumb::ARM:bl ext_fn:R_ARM_THM_CALL" \
	"68k::68000:.long ext_fn:R_68K_32" \
	"mips::MIPS:jal ext_fn:R_MIPS_26" \
	"msp430::MSP430:jmp ext_fn:R_MSP430X_10_PCREL" \
	"avr::AVR:call ext_fn:R_AVR_CALL" \
	"xtensa::Xtensa:call0 ext_fn:R_XTENSA_SLOT0_OP" \
	"csky::C-SKY:br ext_fn:R_CKCORE_PCREL_IMM11BY2"; do
	arch=$(printf '%s' "$spec" | cut -d: -f1)
	flag=$(printf '%s' "$spec" | cut -d: -f2)
	want=$(printf '%s' "$spec" | cut -d: -f3)
	insn=$(printf '%s' "$spec" | cut -d: -f4)
	relo=$(printf '%s' "$spec" | cut -d: -f5)
	printf '.text\n%s\n' "$insn" > "$TMPDIR/elf_$arch.s"
	if ./pasm-"$arch" $flag -u -F elf -o "$TMPDIR/elf_$arch.o" "$TMPDIR/elf_$arch.s" 2>"$TMPDIR/err" && \
	   readelf -h "$TMPDIR/elf_$arch.o" | grep -qi "$want" && \
	   readelf -W -r "$TMPDIR/elf_$arch.o" | grep -q "$relo"; then
		echo "PASS [$arch/elf-reloc]"
		PASS=$((PASS + 1))
	else
		echo "FAIL [$arch/elf-reloc]: $(cat "$TMPDIR/err")"
		FAIL=$((FAIL + 1))
	fi
done

echo "Summary: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
