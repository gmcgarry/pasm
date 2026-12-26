/*
 * Copyright (c) 1987, 1990, 1993, 2005 Vrije Universiteit, Amsterdam, The Netherlands.
 * All rights reserved.
 * 
 * Redistribution and use of the Amsterdam Compiler Kit in source and
 * binary forms, with or without modification, are permitted provided
 * that the following conditions are met:
 * 
 *    * Redistributions of source code must retain the above copyright
 *      notice, this list of conditions and the following disclaimer.
 * 
 *    * Redistributions in binary form must reproduce the above
 *      copyright notice, this list of conditions and the following
 *      disclaimer in the documentation and/or other materials provided
 *      with the distribution.
 * 
 *    * Neither the name of Vrije Universiteit nor the names of the
 *      software authors or contributors may be used to endorse or
 *      promote products derived from this software without specific
 *      prior written permission.
 * 
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS, AUTHORS, AND
 * CONTRIBUTORS ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL VRIJE UNIVERSITEIT OR ANY AUTHORS OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#define DEVICE_UNKNOWN		0
#define DEVICE_MC6805		1
#define DEVICE_ST7		2
#define DEVICE_STM8		3

#define MODE_NONE		0
#define MODE_REG		1
#define MODE_IMM		2
#define MODE_DIRECT		3
#define MODE_INDEXED		4
#define MODE_SP_INDEXED		5
#define MODE_INDIRECT		6
#define MODE_INDIRECT_INDEXED	7

struct operand {
	int mode;
	int reg;
	int wide;
	int has_offset;
	expr_t exp;
};

extern int deviceid;
extern struct operand cur_op, op_1, op_2;

#define fitj(z)	((unsigned)(z) + 0x80 <= 0xFF)

void branch(int opc, expr_t exp, expr_t cell);
void emit_mov(const struct operand *dst, const struct operand *src);
void emit_ldw(int opc, const struct operand *dst, const struct operand *src);
void emit_cpw(int opc, const struct operand *dst, const struct operand *src);
void emit_rmw(int opc, const struct operand *op);
void emit_rm(int opc, const struct operand *dst, const struct operand *src);
void emit_push(const struct operand *op);
void emit_pop(const struct operand *op);
void emit_jump(int opc, const struct operand *op);
void emit_farjump(int opc, const struct operand *op);
void emit_tworeg(int opc, const struct operand *dst, const struct operand *src);
void emit_ldf(const struct operand *dst, const struct operand *src);
