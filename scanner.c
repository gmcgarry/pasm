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

#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <stddef.h>
#include "as.h"
#include "error.h"

#include "y.tab.h"

static void readcode(int);
static int induo(int);
static int inident(int);
static int innumber(int);
static int instring(int);
static int inescape(void);
static int infbsym(const char*);
static int strcompare(const char *, const char *);

static void putval(int c);
static int getval(int c);

item_t   *hashtab[H_TOTAL];
int      hashindex;      /* see item_search() */

int default_radix = DEFAULT_RADIX;

static int maxstring;

void
lexinit(void)
{
	extern item_t keytab[];

	item_t *ip;
	for (ip = keytab; ip->i_type; ip++) {
		int h = H_KEY + hash(ip->i_name);
		item_t *p;
		for (p = hashtab[h]; p != 0; p = p->i_next) {
			if (strcompare(ip->i_name, p->i_name) == 0) {
				warning("duplicate keyword \"%s\"", ip->i_name);
				break;
			}
		}
		item_insert(ip, h);
	}
}

int
yylex(void)
{
	int c, c0, c1;

	if (pass == PASS_1) {
		/* scan the input file */
		do {
			c = nextchar();
		} while (isspace(c) && c != '\n');
#ifdef MACH_LEX
		if ((c0 = mach_lex(c)) != 0) {
			c = c0;
		} else
#endif
		if (ISALPHA(c)) {
			c = inident(c);
		} else if (isdigit(c)) {
			c = innumber(c);
		} else {
			switch (c)
			{
				case '=':
				case '<':
				case '>':
				case '|':
				case '&':
					c = induo(c);
					break;
				case '\'':
				case '\"':
					c = instring(c);
					break;
#ifdef ASC_COMMENT
#ifdef ASC2_COMMENT
				case ASC2_COMMENT:
#endif
				case ASC_COMMENT:
					do {
						c = nextchar();
					} while (c != '\n' && c != '\0');
					break;
#endif
#ifdef HEXPREFIX
				case HEXPREFIX:
					c1 = nextchar();
					peekc = c1;
					if (isxdigit(c1))
						c = innumber(c);
					break;
#endif
#ifdef BINPREFIX
				case BINPREFIX:
					c1 = nextchar();
					peekc = c1;
					if (c1 == '0' || c1 == '1')
						c = innumber(c);
					break;
#endif
				case CTRL('A'):
					c = CODE1;
					readcode(1);
					break;
				case CTRL('B'):
					c = CODE2;
					readcode(2);
					break;
				case CTRL('C'):
					c = CODE4;
					readcode(4);
					break;
			}
		}

		/* produce the intermediate token file */
		if (c <= 0)
			return END;
		if (c < 256) {
			putc(c, tempfile);
			putc(0, tempfile);
		} else {
			putval(c);
		}
	} else {
		/* read from intermediate token file */
		c0 = getc(tempfile);
		if (c0 == EOF)
			return END;
		c1 = getc(tempfile);
		if (c1 == EOF)
			return END;

		c = c0 + (c1 << 8);
		if (c >= 256)
			c = getval(c);
	}
	curr_token = c;
	return c;
}

static void
putval(int c)
{
	int64_t v;
	int n = 0;
	char* p = 0;

	assert(c == (c & 0xffff));
	switch (c)
	{
		case CODE1:
			n = 1;
			v = yylval.y_valu;
			goto putnum;
		case CODE2:
			n = 2;
			v = yylval.y_valu;
			goto putnum;
		case CODE4:
			n = 4;
			v = yylval.y_valu;
			goto putnum;
		case NUMBER8:
			v = yylval.y_valu;
			for (n = 0; n < (int)sizeof(v); n++) {
				if (v == 0)
					break;
				v >>= 8;
			}
			if (n <= 4)
				c = NUMBER0 + n;
			else
				n = 8;
			v = yylval.y_valu;
		putnum:
			putc(c, tempfile);
			putc(c >> 8, tempfile);
			while (--n >= 0)
				putc((int)(v >> (n * 8)), tempfile);
			return;
		case IDENT:
		case FBSYM:
			n = sizeof(item_t*);
			p = (char*)&yylval.y_item;
			break;
		case STRING:
		case NUMBERF:
			v = stringlen;
			putc(c, tempfile);
			putc(c >> 8, tempfile);
			for (n = 0; n < (int)sizeof(v); n++) {
				if (v == 0)
					break;
				v >>= 8;
			}
			assert(n <= 4);
			putc(n, tempfile);
			v = stringlen;
			while (--n >= 0)
				putc((int)(v >> (n * 8)), tempfile);
			p = stringbuf;
			n = stringlen;
			while (--n >= 0)
				putc(*p++, tempfile);
			return;
		case OP_EQ:
		case OP_NE:
		case OP_LE:
		case OP_GE:
		case OP_LL:
		case OP_RR:
		case OP_OO:
		case OP_AA:
			break;
		default:
			n = sizeof(word_t);
			p = (char*)&yylval.y_word;
			break;
	}
	putc(c, tempfile);
	putc(c >> 8, tempfile);
	while (--n >= 0)
		putc(*p++, tempfile);
}

static int
getval(int c)
{
	int64_t v;
	int n = 0;
	char* p = 0;

	switch (c) {
		case CODE1:
			n = 1;
			goto getnum;
		case CODE2:
			n = 2;
			goto getnum;
		case CODE4:
			n = 4;
			goto getnum;
		case NUMBER0:
			c = NUMBER8;
			goto getnum;
		case NUMBER1:
			n = 1;
			c = NUMBER8;
			goto getnum;
		case NUMBER2:
			n = 2;
			c = NUMBER8;
			goto getnum;
		case NUMBER3:
			n = 3;
			c = NUMBER8;
			goto getnum;
		case NUMBER4:
			n = 4;
			c = NUMBER8;
			goto getnum;
		case NUMBER8:
			n = 8;
		getnum:
			v = 0;
			while (--n >= 0)
			{
				v <<= 8;
				v |= getc(tempfile);
			}
			yylval.y_valu = v;
			return c;
		case IDENT:
		case FBSYM:
			n = sizeof(item_t*);
			p = (char*)&yylval.y_item;
			break;
		case STRING:
		case NUMBERF:
			getval(getc(tempfile) + NUMBER0);
			stringlen = n = (int)yylval.y_valu;
			p = stringbuf;
			p[n] = '\0';
			break;
		case OP_EQ:
		case OP_NE:
		case OP_LE:
		case OP_GE:
		case OP_LL:
		case OP_RR:
		case OP_OO:
		case OP_AA:
			break;
		default:
			n = sizeof(word_t);
			p = (char*)&yylval.y_word;
			break;
	}
	while (--n >= 0)
		*p++ = (char)getc(tempfile);
	return c;
}

/* ---------- lexical scan in pass 1 ---------- */

int
nextchar(void)
{
	int c;

	if (peekc != -1) {
		c = peekc;
		peekc = -1;
		return c;
	}
	if ((c = macro_nextchar()) == 0)
		return 0;
#ifdef LISTING
	if (listflag & 0440)
		putc(c, listfile);
#endif
	return c;
}

static void
readcode(int n)
{
	int c;

	yylval.y_valu = 0;
	do {
		if ((c = getc(input)) == EOF)
			fatal("unexpected EOF in compact input");
		yylval.y_valu <<= 8;
		yylval.y_valu |= c;
	} while (--n);
}

static int
induo(int c)
{
	static short duo[] = {
		('=' << 8) | '=',
		OP_EQ,
		('<' << 8) | '>',
		OP_NE,
		('<' << 8) | '=',
		OP_LE,
		('>' << 8) | '=',
		OP_GE,
		('<' << 8) | '<',
		OP_LL,
		('>' << 8) | '>',
		OP_RR,
		('|' << 8) | '|',
		OP_OO,
		('&' << 8) | '&',
		OP_AA,
		0 /* terminates array */
	};
	short* p;

	c = (c << 8) | nextchar();
	for (p = duo; *p; p++)
		if (*p++ == c)
			return (*p++);
	peekc = c & 0xFF;
	return (c >> 8);
}

static char name[NAMEMAX + 1];

static int
inident(int c)
{
	char* p = name;
	item_t* ip;
	int n = NAMEMAX;

	do {
#ifdef IGNORECASE
		if (--n >= 0)
			*p++ = (char)tolower(c);
		c = tolower(nextchar());
#else
		if (--n >= 0)
			*p++ = (char)c;
		c = nextchar();
#endif
	} while (ISALNUM(c));
	*p = '\0';
	peekc = c;
	DPRINTF(("looking up identifier \"%s\"\n", name));
	ip = item_search(name);
	DPRINTF(("%s ip=%p\n", name, ip));
	if (ip == 0) {
		ip = item_alloc(S_UND);
		ip->i_name = remember(name);
		DPRINTF(("adding ident %s %p\n", ip->i_name, ip));
		unresolved++;
		item_insert(ip, H_LOCAL + (hashindex % H_SIZE));
	} else if (hashindex < H_SIZE) {
		assert(H_KEY == 0);
		yylval.y_word = (word_t)ip->i_valu;
		return ip->i_type;
	}
	yylval.y_item = ip;
	return IDENT;
}

static void
need_stringbuf(void)
{
	if (!maxstring) {
		maxstring = STRINGMAX;
		if ((stringbuf = malloc((size_t)maxstring)) == 0) {
			fatal("out of memory");
		}
	}
}

static int
innumber(int c)
{
	VALUE_T v;
	char* p;
	int radix = default_radix;
	int nleft;
	static char num[40 + 1];

	p = num;
	nleft = 40;
#ifdef USE_FLOAT
	if (c == '.')
		goto floatconstant;
#endif
	do {
		if (--nleft < 0)
			fatal("number too long");
		if (isupper(c))
			c += ('a' - 'A');
		*p++ = (char)c;
		c = nextchar();
#ifdef USE_FLOAT
		if (c == '.')
			goto floatconstant;
#endif
	} while (isalnum(c));
	peekc = c;
	*p = '\0';
	c = *--p;
	if (c == 'h' || c == 'H') {
		*p = '\0';
		p = num;
		radix = 16;
	} else if ((p - num) >= 2 && (c == 'b' || c == 'B')) {
		char *q;
		for (q = num; q < p && (*q == '0' || *q == '1'); q++)
			;
		if (q == p) {
			*p = '\0';
			p = num;
			radix = 2;
		} else {
			goto parse_prefix;
		}
	} else {
	parse_prefix:
		p = num;
		if (*p == '0') {
			if (p[1] == 'x') {
				radix = 16;
				p += 2;
			} else if (p[1] == 'b' && p[2] != '\0') {
				radix = 2;
				p += 2;
			} else if (p[1] == 't') {
				radix = 10;
				p += 2;
			} else if (p[1] != '\0' && !(p[1] == 'b' || p[1] == 'f')) {
				radix = 8;
				p++;
			}
#ifdef HEXPREFIX
		} else if (*p == HEXPREFIX) {
			radix = 16;
			p++;
#endif
#ifdef BINPREFIX
		} else if (*p == BINPREFIX) {
			radix = 2;
			p++;
#endif
		}
	}
	if (radix == default_radix && radix <= 10 && (c == 'f' || c == 'b'))
		return infbsym(num);
	v = 0;
	while ((c = *p++)) {
		if (c > '9')
			c -= ('a' - '9' - 1);
		c -= '0';
		if ((unsigned)c >= (unsigned)radix)
			serror("digit '%c' exceeds radix %d", '0'+c, radix);
		v = v * radix + c;
	}
	yylval.y_valu = v;
	return NUMBER8;

#ifdef USE_FLOAT
floatconstant:
	do {
		if (--nleft < 0)
			fatal("number too long");
		*p++ = c;
		c = nextchar();
		if (isupper(c))
			c = tolower(c);
	} while (isdigit(c) || (c == '.') || (c == 'e') || (c == '+') || (c == '-'));
	peekc = c;

	*p = '\0';
	stringlen = p - num;
	need_stringbuf();
	assert(stringlen < maxstring);
	strcpy(stringbuf, num);

	return NUMBERF;
#endif
}

static int
instring(int termc)
{
	char* p;
	int c;

	need_stringbuf();
	p = stringbuf;
	for (;;)
	{
		c = nextchar();
		if (c == '\n' || c == '\0')
		{
			peekc = c;
			serror("non-terminated string");
			break;
		}
		if (c == termc)
			break;
		if (c == '\\')
			c = inescape();
		if (p >= &stringbuf[maxstring - 1])
		{
			ptrdiff_t cnt = p - stringbuf;

			if ((stringbuf = realloc(stringbuf, (size_t)(maxstring += 256))) == 0)
			{
				fatal("out of memory");
			}
			p = stringbuf + cnt;
		}
		*p++ = (char)c;
	}
	stringlen = (int)(p - stringbuf);
	*p = '\0';
#ifdef NO_CC
#define VALIDCC	(stringlen == 1)
#else
#define VALIDCC	(stringlen == 1 || stringlen == 2 || stringlen == 4)
#endif
	if (termc == '\'' && VALIDCC) {
		VALUE_T v = 0;
		p = stringbuf;
#ifdef BYTES_REVERSED
		while (*p) {
			v <<= 8;
			v |= *p++;
		}
#else
		for (int i = 0; *p; i += 8)
			v |= (*p++ << i);
#endif
		yylval.y_valu = v;
		return NUMBER8;
	}
#undef VALIDCC
	return STRING;
}

static int
inescape(void)
{
	int c, j, r;

	c = nextchar();
	if (c >= '0' && c <= '7')
	{
		r = c - '0';
		for (j = 0; j < 2; j++)
		{
			c = nextchar();
			if (c < '0' || c > '7')
			{
				peekc = c;
				return r;
			}
			r <<= 3;
			r += (c - '0');
		}
		return r;
	}
	switch (c)
	{
		case 'b':
			return '\b';
		case 'f':
			return '\f';
		case 'n':
			return '\n';
		case 'r':
			return '\r';
		case 't':
			return '\t';
		case '\'':
			return '\'';
		case '"':
			return '"';
	}
	return c;
}

static int
infbsym(const char* p)
{
	int lab;
	item_t* ip;

	lab = *p++ - '0';
	if ((unsigned)lab < 10)
	{
		if (*p++ == 'f')
		{
			ip = fb_ptr[FB_FORW + lab];
			if (ip == 0)
			{
				ip = fb_alloc(lab);
				fb_ptr[FB_FORW + lab] = ip;
			}
			goto ok;
		}
		ip = fb_ptr[FB_BACK + lab];
		if (ip != 0 && *p == 0)
			goto ok;
	}
	serror("bad numeric label");
	ip = fb_alloc(0);
ok:
	yylval.y_item = ip;
	return FBSYM;
}

int
hash(const char* p)
{
	unsigned short h;
	int c;

	h = 0;
	while ((c = *p++)) {
		h = (unsigned short)(h << 2);
#if defined(IGNORECASE) || defined(IGNORECASE_KEYWORDS)
		h = (unsigned short)(h + tolower(c));
#else
		h = (unsigned short)(h + c);
#endif
	}
	return (h % H_SIZE);
}

/* Parse a target-syntax integer literal (0x, 0b, 0t, octal, HEXPREFIX, BINPREFIX, h/b suffix) */
int
parse_num_literal(const char *s, const char **endp, int64_t *out)
{
	const char *p = s;
	int radix = default_radix;
	int64_t v = 0;

#ifdef HEXPREFIX
	if (*p == HEXPREFIX && isxdigit((unsigned char)p[1])) {
		radix = 16;
		p++;
	} else
#endif
#ifdef BINPREFIX
	if (*p == BINPREFIX && (p[1] == '0' || p[1] == '1')) {
		radix = 2;
		p++;
	} else
#endif
	if (isdigit((unsigned char)*p)) {
		const char *e = p;
		while (isalnum((unsigned char)*e))
			e++;
		if (e > p + 1 && (e[-1] == 'h' || e[-1] == 'H')) {
			radix = 16;
			while (p < e - 1) {
				int d = tolower((unsigned char)*p++);
				d = (d > '9') ? (d - 'a' + 10) : (d - '0');
				if (d < 0 || d >= 16)
					return 0;
				v = v * 16 + d;
			}
			*endp = e;
			*out = v;
			return 1;
		}
		if (e > p + 2 && (e[-1] == 'b' || e[-1] == 'B')) {
			const char *q = p;
			while (q < e - 1 && (*q == '0' || *q == '1'))
				q++;
			if (q == e - 1) {
				while (p < e - 1)
					v = (v << 1) | (*p++ - '0');
				*endp = e;
				*out = v;
				return 1;
			}
		}
		if (*p == '0') {
			if (p[1] == 'x' || p[1] == 'X') { radix = 16; p += 2; }
			else if ((p[1] == 'b' || p[1] == 'B') && (p[2] == '0' || p[2] == '1')) { radix = 2; p += 2; }
			else if (p[1] == 't' || p[1] == 'T') { radix = 10; p += 2; }
			else if (isdigit((unsigned char)p[1])) { radix = 8; p++; }
		}
	} else {
		return 0;
	}

	const char *start = p;
	while (isalnum((unsigned char)*p)) {
		int d = tolower((unsigned char)*p);
		d = (d > '9') ? (d - 'a' + 10) : (d - '0');
		if (d < 0 || d >= radix)
			break;
		v = v * radix + d;
		p++;
	}
	if (p == start)
		return 0;
	*endp = p;
	*out = v;
	return 1;
}


static int
strcompare(const char *s1, const char *s2)
{
	DPRINTF(("comparing \"%s\" with \"%s\"\n", s1, s2));
#if defined(IGNORECASE) || defined(IGNORECASE_KEYWORDS)
	while (*s1 && *s2) {
		int a = tolower(*s1++);
		int b = tolower(*s2++);
		if (a != b)
			return (a - b);
	}
	return (*s1 - *s2);
#else
	return strcmp(s1, s2);
#endif
}

item_t*
item_search(const char* p)
{
	int h;
	item_t* ip;
	int rc;

	for (h = hash(p); h < H_TOTAL; h += H_SIZE) {
		ip = hashtab[h];
		while (ip != 0) {
			rc = h < H_LOCAL ? strcompare(p, ip->i_name) : strcmp(p, ip->i_name);
			if (rc == 0)
				goto done;
			ip = ip->i_next;
		}
	}
done:
	hashindex = h;

	if (ip)
		DPRINTF(("found %s (type=%d,value=%ld)\n", ip->i_name, ip->i_type, ip->i_valu));

	return ip;
}

item_t*
item_search_sym(const char* p)
{
	int h;
	item_t* ip = NULL;

	for (h = H_LOCAL + hash(p); h < H_TOTAL; h += H_SIZE) {
		ip = hashtab[h];
		while (ip != 0) {
			if (strcmp(p, ip->i_name) == 0)
				goto done;
			ip = ip->i_next;
		}
	}
done:
	hashindex = h;
	return ip;
}

void
item_insert(item_t* ip, int h)
{
	DPRINTF(("inserted %s at %d\n", ip->i_name, h));
	ip->i_next = hashtab[h];
	hashtab[h] = ip;

	DPRINTF(("row %d looks like this: ", h));
	for (item_t *p = hashtab[h]; p != 0; p = p->i_next)
		DPRINTF(("%s ", p->i_name));
	DPRINTF(("\n"));
}

void
item_remove(item_t* ip)
{
	item_t **pp;
	int h;

	for (h = hash(ip->i_name); h < H_TOTAL; h += H_SIZE) {
		pp = &hashtab[h];
		while (*pp && *pp != ip)
			pp = &(*pp)->i_next;
		if (*pp) {
			*pp = (*pp)->i_next;
			return;
		}
	}
	fatal("could not remove item");
}

item_t*
item_alloc(int typ)
{
	item_t* ip;
	static int nleft = 0;
	static item_t* next;

	if (--nleft < 0) {
		next = (item_t*)malloc(MEMINCR);
		if (next == 0)
			fatal("out of memory");
		nleft += (int)(MEMINCR / sizeof(item_t));
	}
	ip = next++;
	ip->i_next = 0;
	ip->i_type = typ;
	ip->i_name = 0;
	ip->i_valu = 0;
	return ip;
}

item_t*
fb_alloc(int lab)
{
	item_t *ip, *p;

	ip = item_alloc(S_UND);
	p = fb_ptr[FB_TAIL + lab];
	if (p == 0)
		fb_ptr[FB_HEAD + lab] = ip;
	else
		p->i_next = ip;
	fb_ptr[FB_TAIL + lab] = ip;
	return ip;
}

item_t*
fb_shift(int lab)
{
	item_t* ip;

	ip = fb_ptr[FB_FORW + lab];
	if (ip == 0) {
		if (pass == PASS_1)
			ip = fb_alloc(lab);
		else
			ip = fb_ptr[FB_HEAD + lab];
	}
	fb_ptr[FB_BACK + lab] = ip;
	fb_ptr[FB_FORW + lab] = ip->i_next;
	return ip;
}
