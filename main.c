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

/*
 * Micro processor assembler framework written by
 *	Johan Stevenson, Vrije Universiteit, Amsterdam
 * modified by
 *	Johan Stevenson, Han Schaminee and Hans de Vries
 *		Philips S&I, T&M, PMDS, Eindhoven
 */

#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <signal.h>

#include "error.h"

#include "version.h"

#include "as.h"
#include "y.tab.h"

int	curr_token;
int	pass = PASS_1;
int	peekc;
int	unresolved;
long	lineno;
int	hllino;
int	nerrors;
int	sflag = SYM_DEF;
int	wflag = 0;
const char	*progname;
const char	*modulename;
const char	*current_filepath;
common_t	*commons;
int	uflag;
#ifdef LISTING
int	dflag;
#endif
ADDR_T	relonami = RELO_UNDEF;
const char *relosymname = NULL;
long relo_pcsub_line = 0;
#ifdef THREE_PASS
int	bflag;
#endif
FILE	*input;
FILE	*tempfile;
char	*stringbuf;
int	stringlen;
ADDR_T	DOTVAL;
int	DOTSCT;
item_t	*fb_ptr[4*FB_SIZE];
#ifdef THREE_PASS
int	nbits;
int	bitindex;
#endif
#ifdef LISTING
int	listmode;
int	listtemp;
int	listflag;
int	listcolm;
int	listeoln = 1;
FILE	*listfile;
#endif

static void pass_1(int, char **);
static void parse(const char *);
static void pass_23(int);
static void commfinish(void);


const char *aoutpath = "a.out";
static int eflag = 0;

extern int nsect;
extern int nsymb;

#ifndef OUTPUT_FORMAT
#define OUTPUT_FORMAT "bin"
#endif

const char* output_format = OUTPUT_FORMAT;

void
stop(void)
{
	if (nerrors != 0 && out_opened) {
		outfinish();
		if (aoutpath != NULL)
			remove(aoutpath);
	}
	exit(nerrors != 0);
}

static void
stop_on_signal(int sig)
{
	(void)sig;
	stop();
}

static void
banner(void)
{
#define STRINGIFY(s)	#s
#define XSTRINGIFY(s)	STRINGIFY(s)
	printf("Portable Assembler %s (%s)\n", VERSION_STR, XSTRINGIFY(MACH));
}

static void
usage(void)
{
	banner();
	printf("Usage: %s [options] file ...\n", progname ? progname : "pasm");
	printf("Options:\n");
	printf("  -o <file>   Output file (default: a.out)\n");
#ifdef ELF
	printf("  -F <fmt>    Output format (bin, elf, hex, hex32, srec2, srec3, srec4, ti, tdr, byte, od, oct)\n");
#else
	printf("  -F <fmt>    Output format (bin, hex, hex32, srec2, srec3, srec4, ti, tdr, byte, od, oct)\n");
#endif
	printf("  -I <dir>    Add directory to .include search path\n");
	printf("  -m <arg>    Target-specific option\n");
	printf("  -d[octal]   Enable listing (default 0700)\n");
	printf("  -b          Disable branch/size optimization\n");
	printf("  -u          Treat undefined symbols as external\n");
	printf("  -s[octal]   Symbol table verbosity\n");
	printf("  -w          Suppress warnings\n");
	printf("  -W / -Wall  Enable extra warnings (e.g. unused local symbols)\n");
	printf("  -D[sym[=v]] Define symbol for .if/.ifdef (bare -D enables parser debug)\n");
	printf("  -E          Preprocess / expand macros only and print to stdout\n");
	printf("  -v          Print version banner\n");
	printf("  -h          Print this help and exit\n");
	stop();
}

int
main(int argc, char **argv)
{

	char *p;
	int i;
	static char sigs[] = {
		SIGHUP, SIGINT, SIGQUIT, SIGTERM, 0
	};

	progname = *argv++; argc--;

	for (p = sigs; (i = *p++) != 0; )
		if (signal(i, SIG_IGN) != SIG_IGN)
			signal(i, stop_on_signal);

	for (i = 0; i < argc; i++) {
		p = argv[i];
		if (*p++ != '-')
			continue;
		switch (*p++) {
		case '-':
#ifdef ELF
			if (strcmp(p, "64") == 0 || strcmp(p, "32") == 0) {
				output_format = "elf";
				uflag = 1;
				mflag(p);
				break;
			}
			if (strcmp(p, "noexecstack") == 0 ||
			    strncmp(p, "gdwarf", 6) == 0) {
				break;
			}
#endif
			if (*p != '\0') {
				mflag(p);
				break;
			}
			argv[i] = 0;
			if (++i >= argc)
				fatal("-m needs argument");
			mflag(argv[i]);
			break;
		case 'm':
#ifdef ELF
			if (strncmp(p, "x86-used-note=", 14) == 0 ||
			    strncmp(p, "arch=", 5) == 0 ||
			    strncmp(p, "tune=", 5) == 0 ||
			    strncmp(p, "abi=", 4) == 0 ||
			    strncmp(p, "cpu=", 4) == 0 ||
			    strncmp(p, "fpu=", 4) == 0 ||
			    strncmp(p, "float-abi=", 10) == 0 ||
			    strncmp(p, "eabi=", 5) == 0)
				break;
#endif
			if (*p != '\0') {
				mflag(p);
				break;
			}
			argv[i] = 0;
			if (++i >= argc)
				fatal("-m needs argument");
			mflag(argv[i]);
			break;
#ifdef ELF
		case 'Q':
		case 'V':
			/* Tolerate GNU as driver flags (-Qy, -Qn, -V) */
			break;
#endif
		case 'D':
			if (*p != '\0') {
				macro_define_sym(p);
				break;
			}
#ifdef YYDEBUG
			yydebug = 1;
#endif
			break;
		case 'E':
			eflag = 1;
			break;
		case 'F':
			if (*p != '\0') {
				output_format = p;
				break;
			}
			argv[i] = 0;
			if (++i >= argc)
				fatal("-F needs argument");
			output_format = argv[i];
			break;
		case 'o':
			if (*p != '\0') {
				aoutpath = p;
				break;
			}
			argv[i] = 0;
			if (++i >= argc)
				fatal("-o needs filename");
			aoutpath = argv[i];
			break;
		case 'd':
#ifdef LISTING
			dflag = 0;
			while (*p >= '0' && *p <= '7')
				dflag = (dflag << 3) + *p++ - '0';
			if ((dflag & 0777) == 0)
				dflag |= 0700;	/* -d defaults to 0700 */
			dflag &= ~4;		/* source lines not needed for pass 1 */
#endif
			break;
		case 's':
			sflag = 0;
			while (*p >= '0' && *p <= '7')
				sflag = (sflag << 3) + *p++ - '0';
			break;
		case 'r':
		case 'v':
			banner();
			break;
		case 'u':
			uflag = 1;
			break;
		case 'b':
#ifdef THREE_PASS
			bflag = 1;
#endif
			break;
		case 'I':
			if (*p != '\0') {
				add_include_path(p);
				break;
			}
			argv[i] = 0;
			if (++i >= argc)
				fatal("-I needs directory");
			add_include_path(argv[i]);
			break;
		case 'w':
			wflag = -1;
			break;
		case 'W':
			wflag = 1;
			break;
		case 'h':
			usage();
			break;
		default:
			continue;
		}
		argv[i] = 0;
	}
	sflag |= SYM_SCT;

	pass_1(argc, argv);
#if 0
	create_additional_sections();
#endif
#ifdef THREE_PASS
	pass_23(PASS_2);
#endif
	pass_23(PASS_3);
	if (nerrors == 0)
		outfinish();
	stop();

	return 0;
}

/* ---------- pass 1: arguments, modules, archives ---------- */

static void
pass_1(int argc, char **argv)
{
	DPRINTF(("------------- start of pass %d (1) -------------\n", pass));

	char *p;

#ifdef THREE_PASS
	bitindex = -1;
	nbits = BITCHUNK;
#endif

	tempfile = tmpfile();
#ifdef LISTING
	listmode = dflag;
	if (listmode & 0440)
		listfile = tmpfile();
#endif
	lexinit();
	macro_apply_defines();
	if (eflag) {
		while (--argc >= 0) {
			p = *argv++;
			if (p == 0)
				continue;
			if (p[0] == '-' && p[1] == '\0') {
				input = stdin;
				current_filepath = NULL;
				newmodule("STDIN");
			} else {
				if ((input = fopen(p, "r")) == NULL)
					fatal("cannot open %s", p);
				current_filepath = p;
				newmodule(p);
			}
			peekc = -1;
			int ch;
			while ((ch = nextchar()) != 0)
				putchar(ch);
			macro_eof_check();
			macro_reset();
			if (input != stdin)
				fclose(input);
		}
		exit(nerrors != 0);
	}
	machstart(PASS_1);
	while (--argc >= 0) {
		p = *argv++;
		if (p == 0)
			continue;
		if (p[0] == '-' && p[1] == '\0') {
			input = stdin;
			current_filepath = NULL;
			parse("STDIN");
			continue;
		}
		if ((input = fopen(p, "r")) == NULL)
			fatal("cannot open %s", p);
		current_filepath = p;
		parse(p);
		fclose(input);
	}
	machfinish(PASS_1);
	commfinish();

	DPRINTF(("------------- end of pass %d (1) -------------\n", pass));
}

static void
parse(const char *s)
{
	DPRINTF(("--- start of parse of \"%s\" ---\n", s));

	int i;
	item_t *ip;
	const char *p;

	for (p = s; *p; )
		if (*p++ == '/')
			s = p;
	for (i = 0; i < FB_SIZE; i++)
		fb_ptr[FB_BACK+i] = 0;
	newmodule(s);
	peekc = -1;
	yyparse();
	macro_eof_check();
	macro_reset();

	/*
	 * Check for undefined symbols, convert to external symbols
	 */
	for (i = 0; i < H_SIZE; i++) {
		for (ip = hashtab[H_LOCAL+i]; ip; ip = ip->i_next) {
			if (ip->i_type & S_EXTERN)
				continue;
			if ((ip->i_type & ~S_USED) == S_UND) {
				if (!uflag)
					serror("undefined symbol %s", ip->i_name);
				ip->i_type |= S_EXTERN;
			} else if (wflag > 0 &&
				   (ip->i_type & (S_USED | S_SECTION)) == 0 &&
				   ip->i_name[0] != '.') {
				warning("unused local symbol %s", ip->i_name);
			}
		}
	}

	/*
	 * Check for undefined numeric labels
	 */
	for (i = 0; i < FB_SIZE; i++) {
		if ((ip = fb_ptr[FB_FORW+i]) == 0)
			continue;
		serror("undefined label %d", i);
		fb_ptr[FB_FORW+i] = 0;
	}

	DPRINTF(("--- end of parse ---\n"));
}

static void
pass_23(int n)
{
	DPRINTF(("------------- start of pass %d (2/3) -------------\n", n));

	int i;
	sect_t *sp;

	if (nerrors)
		stop();
	pass = n;
	nsymb = 1;
#ifdef LISTING
	listmode >>= 3;
	if (listmode & 4)
		rewind(listfile);
	listeoln = 1;
#endif
#ifdef THREE_PASS
	bitindex = -1;
	nbits = BITCHUNK;
#endif
	for (i = 0; i < FB_SIZE; i++)
		fb_ptr[FB_FORW+i] = fb_ptr[FB_HEAD+i];
	if (pass == PASS_3)
		outstart();
	for (sp = sect; sp < &sect[SECTMAX]; sp++) {
		sp->s_size = 0;
		sp->s_zero = 0;
#ifdef THREE_PASS
		sp->s_gain = 0;
#endif
	}
	machstart(n);
        newmodule(modulename);
	rewind(tempfile);
	yyparse();
	machfinish(n);
	commfinish();

	DPRINTF(("------------- end of pass %d (2/3) -------------\n", pass));
}

void
newmodule(const char *s)
{
	static char nmbuf[STRINGMAX];

	switchsect(DEFAULT_SECTION);
	if (s && s != modulename) {
		strncpy(nmbuf, s, STRINGMAX-1);
		modulename = nmbuf;
	} else {
		modulename = s;
	}
	lineno = 1;
#ifdef NEEDED
	/*
	 * problem: it shows the name of the tempfile, not any name
	 * the user is familiar with. Moreover, it is not reproducable.
	 */
	if ((sflag & (SYM_EXT|SYM_LOC|SYM_LAB)) && PASS_SYMB)
		newsymb(s, S_MOD, (VALUE_T)0);
#endif
#ifdef LISTING
	listtemp = 0;
	if (dflag & 01000)
		listtemp = listmode;
	listflag = listtemp;
#endif
}

static void
commfinish(void)
{
	int i;
	common_t *cp;
	sect_t *sp;
	item_t *ip;
	ADDR_T addr;

	switchsect(S_UND);

	/*
	 * assign .comm labels and produce .comm symbol table entries
	 */
	for (cp = commons; cp; cp = cp->c_next) {
		ip = cp->c_it;
		if (pass == PASS_1)
			cp->c_size = (ADDR_T)ip->i_valu;
		if (!( ip->i_type & S_EXTERN)) {
			sp = &sect[ip->i_type & S_SCTMASK];
			if (pass == PASS_1) {
				addr = (ADDR_T)(sp->s_size + sp->s_comm);
				if (cp->c_align > 1) {
					addr = (ADDR_T)((addr + cp->c_align - 1) & ~(cp->c_align - 1));
					if (cp->c_align > sp->s_align)
						sp->s_align = cp->c_align;
				}
				sp->s_comm = (ADDR_T)((addr - sp->s_size) + (ADDR_T)ip->i_valu);
				ip->i_valu = addr;
				ip->i_type &= ~S_TYPEMASK;
			}
#ifdef THREE_PASS
                        if (pass == PASS_2) {
                                ip->i_valu -= sp->s_gain;
                        }
#endif
		}
		if (PASS_SYMB) {
			if (pass != PASS_3 && (ip->i_type & S_EXTERN)) {
				ip->i_valu = nsymb;
			}
			newsymb_sized(ip->i_name, ip->i_type,
				      (ip->i_type & S_EXTERN) ? cp->c_align : ip->i_valu,
				      cp->c_size);
		}
	}
	if (!PASS_SYMB)
		return;

	/*
	 * produce symbol table entries for undefined's
	 */
	for (i = 0; i<H_SIZE; i++) {
		for (ip = hashtab[H_LOCAL+i]; ip; ip = ip->i_next) {
			if ((ip->i_type & (S_EXTERN|S_SCTMASK)) != (S_EXTERN|S_UND))
				continue;
			if (pass != PASS_3) {
				/* save symbol table index for possible relocation */
				ip->i_valu = nsymb;
			}
			newsymb(ip->i_name, S_EXTERN|S_UND, (ADDR_T)0);
		}
	}

	/*
	 * produce symbol table entries for sections
	 */
	if (sflag & SYM_SCT) {
		for (i = 1; i < nsect; i++) {
			ip = sect[i].s_item;
			newsymb(ip->i_name, (ip->i_type | S_SECTION), load(ip));
		}
	}

}
