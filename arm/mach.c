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

#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "as.h"
#include "error.h"
#include "obj.h"


word_t opcode;
int success;
int mode;

void
mflag(const char* flag)
{
	(void)flag;
}

void
machstart(int passno)
{
	(void)passno;
}

void
machfinish(int passno)
{
	(void)passno;
}

void
setcpu(const char* cpu)
{
	if (strcmp(cpu, "arm7tdmi") == 0)
		warning("thumb instructions not supported for arm7tdmi");
	warning("ignoring .cpu directive (%s)", cpu);
}

void
setarch(const char* arch)
{
	/* armv2 armv2a
	 * armv3 armv3m
	 * armv4 armv4t
	 * armv5 armv5e armv5t armv5te
	 * armv6 armv6-m armv6j armv6k armv6s-m armv6t2 armv6z armv6zk
	 * armv7 armv7-a armv7-m armv7-r armv7e-m
	 */
	if (strcmp(arch, "armv2") != 0 &&
	    strcmp(arch, "armv3") != 0 &&
	    strcmp(arch, "armv4") != 0 &&
	    strcmp(arch, "armv5") != 0)
		fatal("unsupported '%s' ISA", arch);
}

void
setfpu(const char* fpu)
{
	warning("ignoring .fpu directive (%s)", fpu);
}

#define ARM_RELO_BRANCH		0x10000

void
branch(word_t brtyp, word_t link, expr_t exp)
{
	ADDR_T offset;
	int rflags = ARM_RELO_BRANCH | RELO4 | RELPC | (((brtyp & 0x01000000U) || link) ? RELPLT : 0);

#ifdef OBJECT_FORMAT
	if (obj_is_active() && relo_needed(exp.typ, rflags)) {
		newrelo_addend(exp.typ, rflags, 0);
		offset = (ADDR_T)((-8 >> 2) & 0xFFFFFF);
		emit4(brtyp | link | offset);
		return;
	}
#endif
	offset = exp.val - DOTVAL - 8;		/* Allow for pipeline */
	if (PASS_RELO && (offset & 0xFC000000) != 0 && (offset & 0xFC000000) != 0xFC000000)
		serror("offset %ld out of range for 26-bit addressing", (long)offset);
	offset = offset>>2 & 0xFFFFFF; 
	emit4(brtyp|link|offset);
	return;
}

void
data(ADDR_T opc, long ins, ADDR_T val, short typ)
{
	ADDR_T tmpval;
	int adrflag = 0;

	if (typ == S_REG) {	/* The argument is a register */
		emit4(opc|ins|val);
		return;
	}

/* No optimisation, so carry on ... */

	ins |= 0x02000000;	/* The argument is an immediate value */
	tmpval = val;
	if (opc == 0xff) {		/* This is an ADR */
		adrflag = 1;
		opc = MOV;
	}

	if (typ == S_ABS) {	/* An absolute value */
		if (calcimm(&opc, &tmpval, typ)) {
			emit4(opc|ins|tmpval);
			return;
		}
	}

	tmpval = val;
	if (!adrflag) {		/* Don't do this for ADRs */
		if (oursmall(calcimm(&opc, &tmpval, typ), 12)) {
			emit4(opc|ins|tmpval);
			return;
		}	
	}

	if (opc == MOV || opc == MVN || opc == ADD || opc == SUB) {
		if (!bflag && pass == PASS_3) {		/* Debugging info */
			/* warning("MOV/ADD extension"); */
			/* if (dflag)
				printf("value: %lx\n", val);*/
		}
		if (oursmall((val & 0xFFFF0000) == 0, 8)) {
			putaddr(opc, ins, val, 2);
			return;
		}
		if (oursmall((val & 0xFF000000) == 0, 4)) {
			putaddr(opc, ins, val, 3);
			return;
		}
		putaddr(opc, ins, val, 4);
		return;
	}
	
	if (pass == PASS_1)
		DOTVAL += 16;	/* Worst case we can emit */
	else
		serror("immediate value out of range");
	return;
}


/* Calculate an immediate value.  This is not as easy as it sounds, because
   the ARM uses an 8-bit value and 4-bit shift to encode the value into a 
   12-bit field.  Unfortunately this means that some numbers may not fit at
   all. */

int
calcimm(ADDR_T *opc, ADDR_T *val, short typ)
{
	int i = 0;

	if (typ == S_UND)
		return(0);	/* Can't do anything with an undefined label */

	if ((*val & 0xFFFFFF00) == 0)	/* Value is positive, but < 256, */
		return(1); 		/* so doesn't need a shift */

	if ((~*val & 0xFFFFFF00) == 0) {	/* Value is negative, but < 256, */
		if (*opc == AND)	/* so no shift required, only */
			{		/* inversion */
			*val = ~*val;
			*opc = BIC;
			return(1);
			}
		if (*opc == MOV)
			{
			*val = ~*val;
			*opc = MVN;
			return(1);
			}
		if (*opc == ADC)
			{
			*val = ~*val;
			*opc = SBC;
			return(1);
			}

	}	
	if ((-1**val & 0xFFFFFF00) == 0) { /* Same idea ... */
		if (*opc == ADD)
			{
			*val *= -1;
			*opc = SUB;
			return(1);
			}
		if (*opc == CMP)
			{
			*val *= -1;
			*opc = CMN;
			return(1);
			}
	}

	do{					/* Now we need to shift */
		rotateleft2(&*val);		/* Rotate left by two bits */
		i++;
		if((*val & 0xFFFFFF00) == 0) {	/* Got a value < 256 */
			*val = *val|i<<8;	/* OR in the shift */
			return(1);
		}
		if ((~*val & 0xFFFFFF00) == 0) { /* If negative, carry out */
			if (*opc == AND)	/* inversion as before */
				{
				*val = ~*val|i<<8;
				*opc = BIC;
				return(1);
				}
			if (*opc == MOV)
				{
				*val = ~*val|i<<8;
				*opc = MVN;
				return(1);
				}
			if (*opc == ADC)
				{
				*val = ~*val|i<<8;
				*opc = SBC;
				return(1);
				}
		}	
	}while(i<15);

	return(0);	/* Failed if can't encode it after 16 rotates */
}

/* Calculate an offset in an address */

word_t
calcoffset(ADDR_T val)
{
	if((val & 0xFFFFF000) == 0)
		return((unsigned int)val | 0x00800000U);
	val *= -1;
	if((val & 0xFFFFF000) == 0)
		return((unsigned int)val);
	serror("offset out of range");
	return(0);
}


/* This routine deals with STR and LDR instructions */

void
strldr(ADDR_T opc, long ins, ADDR_T val)
{

	long reg, reg2;	/* The registers we are using */
	long tmpval;

	/* If the expression was a register, then just output it and save 24 bytes */

	if (success) {
		if ((opc & 0x04000000) == 0 && (val & 0x02000000) == 0) {
			/* Halfword/doubleword split 8-bit immediate: bits[7:4] in 11:8, bits[3:0] in 3:0 */
			long off = val & 0xFFF;
			if (off > 0xFF)
				serror("halfword offset out of range");
			val = (val & ~0xFFF) | 0x00400000 | ((off & 0xF0) << 4) | (off & 0x0F);
		}
		emit4(opc|ins|val);
		return;
	}

	reg = ins & 0x0000F000;		/* Extract register from instruction */

	if (opc == LDR) {

		tmpval = val - DOTVAL - 8;
		if (oursmall((tmpval & 0xFFFFF000) == 0, 16)) {	/* If it's +ve */
			emit4(opc|ins|tmpval|0x018F0000);	/* PC rel, up bit */
			return;
		}

		tmpval *= -1;
		if (oursmall((tmpval & 0xFFFFF000) == 0, 16)) {	/* If it's -ve */
			emit4(opc|ins|tmpval|0x010F0000);	/* PC rel, no up bit */
			return;
		}

		if (!bflag && pass == PASS_3) {	/* Debugging info */
			/* warning("LDR address extension"); */
			if (dflag)
				printf("value: %lx\n", val);
		}

		opc = 0x03A00000;	/* Set opc for putaddr */

		if (oursmall((val & 0xFFFF0000) == 0, 8)) {
			putaddr(opc, ins & 0xFFBFFFFF, val, 2);
			emit4(0x05100000|ins|reg<<4);
			return;
		}
		if (oursmall((val & 0xFF000000) == 0, 4)) {
			putaddr(opc, ins & 0xFFBFFFFF, val, 3);
			emit4(0x05100000|ins|reg<<4);
			return;
		}
		putaddr(opc, ins & 0xFFBFFFFF, val, 4);
		emit4(0x05100000|ins|reg<<4);
		return;
	}

/* If the failure was an STR instruction, things are a bit more complicated as
   we can't overwrite the register before we store its value.  We therefore
   need to use another register as well, which must be saved and restored. 
   This register is saved on a stack pointed to by R12.  Apart from this
   complication, the scheme is similar to the LDR above.  */

	if (opc == STR) {
		reg2 = reg >> 12;	    /* Use R6 as the second register, */
		reg2 = (reg2 == 6 ? 0 : 6); /* or R0 if we can't */

		tmpval = val - DOTVAL - 8;
		if (oursmall((tmpval & 0xFFFFF000) == 0, 24)) {	/* If it's +ve */
			emit4(opc|ins|tmpval|0x018F0000);	/* PC rel, up bit */
			return;
		}

		tmpval *= -1;
		if (oursmall((tmpval & 0xFFFFF000) == 0, 24)) {	/* If it's -ve */
			emit4(opc|ins|tmpval|0x010F0000);	/* PC rel, no up bit */
			return;
		}

		if (!bflag && pass == PASS_3) {	/* Debugging info */
			/* warning("STR address extension"); */
			if (dflag)
				printf("value: %lx\n", val);
		}

		opc = 0x03A00000;	/* Set opc for putaddr */

		if (oursmall((val & 0xFFFF0000) == 0, 8)) {
			emit4(0xE92C0000|1<<reg2);
			putaddr(opc, (ins & 0xFFBF0FFF)|reg2<<12, val, 2);
			emit4(0x05000000|ins|reg2<<16);
			emit4(0xE8BC0000|1<<reg2);
			return;
		}
		if (oursmall((val & 0xFF000000) == 0, 4)) {
			emit4(0xE92C0000|1<<reg2);
			putaddr(opc, (ins & 0xFFBF0FFF)|reg2<<12, val, 3);
			emit4(0x05000000|ins|reg2<<16);
			emit4(0xE8BC0000|1<<reg2);
			return;
		}
		emit4(0xE92C0000|1<<reg2);
		putaddr(opc, (ins & 0xFFBF0FFF)|reg2<<12, val, 4);
		emit4(0x05000000|ins|reg2<<16);
		emit4(0xE8BC0000|1<<reg2);	
		return;
	}

}


/* This routine deals with ADR instructions.  The ARM does not have a
   'calculate effective address' instruction, so we use ADD, SUB, MOV or
   MVN instead.  ADR is not a genuine instruction, but is provided to make
   life easier.  At present these are all calculated by using a MOV and
   successive ADDs.  Even if the address will fit into a single MOV, we 
   still use two instructions; the second is a no-op.  This is to cure the
   optimisation problem with mobile addresses ! */


void
calcadr(word_t ins, word_t reg, ADDR_T val, short typ)
{
	ADDR_T tmpval = val;
	word_t opc = 0xff;	/* Dummy opc used as a flag for data() */

/* First check that the address is in range */

	if (val < 0) 
		tmpval = ~tmpval; /* Invert negative addresses for check */

	if ((tmpval & 0xFC000000) && (typ != S_UND)) {
		serror("adr address out of range");
		return;
	}

/* Can't do it PC relative, so use an absolute MOV instead */

	data (opc, ins|reg<<12, val, typ);
	return; 

}


word_t
calcshft(ADDR_T val, short typ, word_t styp)
{
	if (typ == S_UND) 
		return(0);

	if (val & 0xFFFFFFE0) 
		serror("shiftcount out of range");

	if (styp && !val) 
		warning("shiftcount 0");

	return (word_t)((val & 0x1F) << 7);
}

void
rotateleft2(ADDR_T *x)
{
	unsigned long bits;

	bits = *x & 0xC0000000;
	*x <<= 2 ;
	if (bits) {
		bits >>= 30;
		*x |= (long)bits;
	}
	return;
}


/* 
   This routine overcomes the 12-bit encoding problem by outputting a number
   a byte at a time.  For a MOV, it first uses a MOV, then successive ADDs.  
   It will not use any more ADDs than needed to completely output the number.  
   A similar approach is used for ADDs and SUBs.
   There is a problem here with optimisation in the third pass; if the 
   instruction needed two ADDs in the second pass, but only one in the third 
   pass, then the second ADD is replaced with a no-op.  We cannot emit one 
   less instruction, because that will upset other addresses.
*/

void
putaddr(ADDR_T opc, long ins, long val, int count)
{
	long tmpval = val;
	long reg = ins & 0x0000F000;

	emit4(opc|ins|(val & 0x000000FF));

	tmpval = (val & 0x0000FF00) >> 8 | 0x00000C00;

	/* Decide what to use for the additional instructions */

	if (opc == 0x03a00000)		/* This one is for strldr */
		opc = 0x02800000;

	if (opc == MOV)
		opc = ADD;

	if (opc == MVN)
		opc = SUB;

	ins &= ~0x000F0000;		/* Clear Rn before setting Rn = Rd */

	if ((tmpval & 0x000000FF) != 0)
		emit4(opc|ins|reg<<4|tmpval);
	else
		emit4(0xE1A00000);	/* ARM NOP (mov r0, r0) */

	if (count == 3 || count == 4) {	/* Must use three or more instructions */
		if ((val & 0xFFFF0000) != 0) {
			tmpval = (val & 0x00FF0000) >> 16 | 0x00000800;
			emit4(opc|ins|reg<<4|tmpval);
		}
		else 
			emit4(0xE1A00000);		/* ARM NOP */
	}

	if (count == 4) {	/* Must use four instructions */
		if ((val & 0xFF000000) != 0) {
			tmpval = (val & 0xFF000000) >> 24 | 0x00000400;
			emit4(opc|ins|reg<<4|tmpval);
		}
		else 
			emit4(0xE1A00000);		/* ARM NOP */
	}

	return;
}


/* The following piece of code is stolen from comm7.c; it needs some minor 
   fixes for the ARM, so it is included here rather than altering the existing
   code.  It maintains a bit table to say whether or not an optimisation is
   possible.  The original had some problems:
   (a).	  It assumed that the memory returned by malloc() was cleared to zero.
          This is true on a Sun, but not under Minix; small() should really
	  use calloc() instead.
   (b).   It assumed that if an optimisation was possible in pass 2, it must
          also be possible in pass 3, and produced an assertion error if it
	  wasn't.   This is OK for optimising things like long or short branch
	  instructions on a 68000, but not for ADRs on the ARM.  A previous
	  optimisation may place an address out of 12-bit encoding range on
	  pass 3, when it was in range on pass 2.  However we have to be 
	  careful here .....
 */

#define PBITTABSZ	128
static char *pbittab[PBITTABSZ];

int
oursmall(int fitsmall, int gain)
{
	register int bit;
	register char *p;

	if (DOTSCT == S_UND)
		nosect();
	if (bflag)
		return(0);
	if (nbits == BITCHUNK) {
		bitindex++;
		nbits = 0;
		if (bitindex == PBITTABSZ) {
			static int w_given;
			if (pass == PASS_1 && ! w_given) {
				w_given = 1;
				warning("bit table overflow");
			}
			return(0);
		}
		if (pbittab[bitindex] == 0 && pass == PASS_1) {
			if ((pbittab[bitindex] = malloc(MEMINCR)) == 0) {
				static int w2_given;

				if (!w2_given) {
					w2_given = 1;
					warning("out of space for bit table");
				}
			}
		}
		if (pbittab[bitindex] == 0)
			return (0);
	}
	bit = 1 << (nbits&7);
	p = pbittab[bitindex]+(nbits>>3);
	nbits++;

	switch (pass) {
	case PASS_1:
		*p = 0;
		return(0);
	case PASS_2:
		if (fitsmall) {
			sect[DOTSCT].s_gain += gain;
			*p |= (char)bit;
		}
		return(fitsmall);
	case PASS_3:
		if (!(fitsmall || (*p & bit) == 0)) {
			printf("line: %ld - small failed\n", lineno);
			printf("fitsmall: %d bit: %d\n", fitsmall, (*p & bit));
			if (fitsmall) 
				return(0);
			else
				serror("This one is fatal!");
		}
		return(*p & bit);
	default:
            assert(0);
	}
	/*NOTREACHED*/
}

#ifdef ELF
int
mach_elf_info(struct elf_target_info *info)
{
	info->elf_class = ELFCLASS32;
	info->elf_data = ELFDATA2LSB;
	info->e_machine = EM_ARM;
	info->e_flags = 0x05000000; /* EF_ARM_EABI_VER5 */
	info->use_rela = 0;
	return 1;
}

int
mach_elf_reloc(int reltype, int is_pcrel, int size, int64_t *addend)
{
	(void)addend;
	if (is_pcrel) {
		if (size == 4) {
			if (reltype & ARM_RELO_BRANCH)
				return (reltype & RELPLT) ? R_ARM_CALL : R_ARM_PC24;
			return R_ARM_REL32;
		}
	} else {
		if (size == 4) return R_ARM_ABS32;
		if (size == 2) return R_ARM_ABS16;
		if (size == 1) return R_ARM_ABS8;
	}
	return -1;
}
#endif
