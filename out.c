#include <assert.h>

#include "as.h"
#include "error.h"

#include "emitter.h"

extern const char *aoutpath;
extern const char *output_format;
int out_opened;

void
outstart(void)
{
	DPRINTF(("--- OUTSTART ---\n"));
#ifdef ELF
	elfstart();
#else
	int rc = emitopen(aoutpath, output_format, NULL);
	if (rc)
		fatal("cannot open output file");
#endif
	out_opened = 1;
}

void
outfinish(void)
{
	DPRINTF(("--- OUTFINISH ---\n"));
	if (!out_opened)
		return;
#ifdef ELF
	elffinish();
#else
	emitclose();
#endif
	out_opened = 0;
}

/* ------------------------------------------------------------ */
static void
write1(int arg)
{
	switch (pass) {
		case PASS_1:
			if (DOTSCT == S_UND)
				nosect();
			/* fallthrough */
		case PASS_2:
			sect[DOTSCT].s_zero = 0;
			break;
		case PASS_3:
			while (sect[DOTSCT].s_zero) {
				emitbyte(0);
				sect[DOTSCT].s_zero--;
			}
			emitaddr((unsigned long)(DOTVAL - sect[DOTSCT].s_base));
			emitbyte(arg);
			break;
	}
	DOTVAL++;
}

void
emit1(int arg)
{
	DPRINTF(("emit1(0x%02x)\n", arg & 0xff));
#ifdef LISTING
	if (listeoln) {
		if (listflag & 1) {
			listcolm += printx(VALWIDTH, (ADDR_T)DOTVAL);
			listcolm++;
			putchar(' ');
		}
		listeoln = 0;
	}
	if (listflag & 2)
		listcolm += printx(2, (ADDR_T)arg);
#endif
	write1(arg);
}

void
emit2(int arg)
{
	DPRINTF(("emit2(0x%04x)\n", arg & 0xffff));

#if defined(LISTING) && defined(LISTING_OCTAL)
	if (listeoln) {
		if (listflag & 1) {
			listcolm += printf("%08o ", (ADDR_T)DOTVAL);
			listcolm++;
		}
		listeoln = 0;
	}
	if (listflag & 2)
		listcolm += printf("%06o ", (unsigned int)(arg & 0xFFFF));
	write1(arg);
	write1((arg >> 8));
	return;
#endif

#ifdef BYTES_REVERSED
	emit1((arg >> 8));
	emit1(arg);
#else
	emit1(arg);
	emit1((arg >> 8));
#endif
}

void
emit4(long arg)
{
	DPRINTF(("emit4(0x%04x)\n", arg & 0xffffffff));
#ifdef WORDS_REVERSED
	emit2((int)(arg >> 16));
	emit2((int)(arg));
#else
	emit2((int)(arg));
	emit2((int)(arg >> 16));
#endif
}

void
emitx(ADDR_T val, int n)
{
	DPRINTF(("emitx(val=%lx, n=%d)\n", val, n));

	switch (n) {
		case 1:
			emit1((int)val);
			break;
		case 2:
			emit2((int)val);
			break;
		case 4:
			emit4((long)val);
			break;
		default:
			assert(0);
	}
}

void
emit8(int64_t arg)
{
#ifdef WORDS_REVERSED
	emit2((int)(arg >> 48));
	emit2((int)(arg >> 32));
	emit2((int)(arg >> 16));
	emit2((int)(arg));
#else
	emit2((int)(arg));
	emit2((int)(arg >> 16));
	emit2((int)(arg >> 32));
	emit2((int)(arg >> 48));
#endif
}

void
emitstr(int zero)
{
	int i;
	char* p;

	p = stringbuf;
	i = stringlen;
	while (--i >= 0)
		emit1(*p++);
	if (zero)
		emit1(0);
}

/* ------------------------------------------------------------ */

#ifdef USE_FLOAT

#if !defined IEEEFLOAT && !defined PDPFLOAT
	#define IEEEFLOAT
#endif

#if defined WORDS_REVERSED
	#define FL_MSL_AT_LOW_ADDRESS 1
	#define FL_MSW_AT_LOW_ADDRESS 1
#else
	#define FL_MSL_AT_LOW_ADDRESS 0
	#define FL_MSW_AT_LOW_ADDRESS 0
#endif

#if defined BYTES_REVERSED
	#define FL_MSB_AT_LOW_ADDRESS 1
#else
	#define FL_MSB_AT_LOW_ADDRESS 0
#endif

#define gen1 emit1
#include "con_float.h"

void
emitf(int size, int negative)
{
	char buffer[40];

	if (stringlen > sizeof(buffer)-1)
		fatal("floating point constant too long");

	if (negative) {
		buffer[0] = '-';
		strcpy(buffer+1, stringbuf);
		con_float(buffer, size);
	} else {
		con_float(stringbuf, size);
	}
}

#endif
