/*
 * Conditional assembly, repeats, and macro expansion engine for pasm.
 *
 * Runs purely during PASS_1 at the line/character level (hooked via
 * nextchar() in scanner.c), so PASS_2 and PASS_3 replay the already-
 * expanded token stream from tempfile with zero backend changes.
 *
 * Native pasm syntax (always enabled):
 *   .if expr / .ifdef sym / .ifndef sym / .ifb arg / .ifnb arg
 *   .elseif expr (.elif expr) / .else / .endif
 *   .error "msg" / .warning "msg"
 *   .rept N ... .endr
 *   .irp sym, a, b, ... .endr
 *   .irpc sym, abc ... .endr
 *   .macro name [p[=def][:req], ...][, v:vararg] ... .endm (.endmacro)
 *   .exitm / .purgem name
 *   Body references: \param, \1..\9, \@ (unique counter), \# (arg count),
 *                    \() (separator), \\ (literal backslash)
 *
 * Optional dialect spellings are selected exclusively by COMPAT_* macros:
 *   COMPAT_APPLE    : $0..$9, $param inside .macro/.endmacro
 *   COMPAT_MOTOROLA : name MACRO ... ENDM, \1..\9, \@, NARG, MEXIT
 *   COMPAT_INTEL / COMPAT_ASM51 : name MACRO p1,p2 ... ENDM, LOCAL, EXITM,
 *                                 REPT, bare parameter names, & pasting
 *   COMPAT_SDCC     : bare parameter names inside .macro/.endm
 *   COMPAT_MPASM    : name macro p1,p2 ... endm, local, exitm, bare names
 *   COMPAT_AVRASM   : .MACRO/.ENDMACRO with @0..@9
 *   COMPAT_CA65     : bare names, .endmacro, .exitmacro, .paramcount, .local
 */

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "as.h"
#include "error.h"

/* ---------- Limits ---------- */
#define COND_DEPTH	64
#define EXP_DEPTH	64
#define MAX_EXPANSIONS	10000
#define MAX_PARAMS	32
#define MAX_ARGS	64
#define MAX_LOCALS	32
#define MAX_INCPATHS	32

/* ---------- Macro dialect flags (per-macro, determined by definition form) ---------- */
#define MD_BSLASH	0x01	/* \param, \1..\9, \@, \#, \(), \\ (always on for native) */
#define MD_DOLLAR	0x02	/* $0..$9, $param (COMPAT_APPLE) */
#define MD_ATNUM	0x04	/* @0..@9 (COMPAT_AVRASM) */
#define MD_BARE		0x08	/* bare identifier param names (MPASM/INTEL/SDCC/CA65) */
#define MD_AMP		0x10	/* & token pasting (COMPAT_INTEL/ASM51) */
#define MD_NARG		0x20	/* NARG / .paramcount argument count */

/* ---------- Dynamic string buffer ---------- */
struct sbuf {
	char	*data;
	size_t	len;
	size_t	cap;
};

static void
sb_init(struct sbuf *sb)
{
	sb->data = NULL;
	sb->len = 0;
	sb->cap = 0;
}

static void
sb_grow(struct sbuf *sb, size_t need)
{
	if (sb->len + need + 1 <= sb->cap)
		return;
	size_t ncap = sb->cap ? sb->cap * 2 : 128;
	while (ncap < sb->len + need + 1)
		ncap *= 2;
	char *p = (char *)realloc(sb->data, ncap);
	if (!p)
		fatal("out of memory");
	sb->data = p;
	sb->cap = ncap;
}

static void
sb_putc(struct sbuf *sb, char c)
{
	sb_grow(sb, 1);
	sb->data[sb->len++] = c;
	sb->data[sb->len] = '\0';
}

static void
sb_puts(struct sbuf *sb, const char *s)
{
	size_t n = strlen(s);
	sb_grow(sb, n);
	memcpy(sb->data + sb->len, s, n);
	sb->len += n;
	sb->data[sb->len] = '\0';
}

static void
sb_putn(struct sbuf *sb, const char *s, size_t n)
{
	sb_grow(sb, n);
	memcpy(sb->data + sb->len, s, n);
	sb->len += n;
	sb->data[sb->len] = '\0';
}

static void
sb_free(struct sbuf *sb)
{
	free(sb->data);
	sb->data = NULL;
	sb->len = 0;
	sb->cap = 0;
}

/* ---------- Helper: case-insensitive / keyword-aware comparison ---------- */
static int
ci_eq(const char *a, const char *b)
{
	while (*a && *b) {
		if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
			return 0;
		a++;
		b++;
	}
	return *a == '\0' && *b == '\0';
}

static int
macro_name_eq(const char *a, const char *b)
{
#if defined(IGNORECASE) || defined(IGNORECASE_KEYWORDS)
	return ci_eq(a, b);
#else
	return strcmp(a, b) == 0;
#endif
}

static int
is_ident_start(int c)
{
	return ISALPHA(c);
}

static int
is_ident_char(int c)
{
	return ISALNUM(c);
}

static int
is_comment_char(int c)
{
#ifdef ASC_COMMENT
	if (c == ASC_COMMENT)
		return 1;
#endif
#ifdef ASC2_COMMENT
	if (c == ASC2_COMMENT)
		return 1;
#endif
	return 0;
}

/* ---------- Command-line -D defines ---------- */
struct cmd_def {
	char	*name;
	VALUE_T	val;
	struct cmd_def *next;
};

static struct cmd_def *cmd_defs;

void
macro_define_sym(const char *spec)
{
	const char *eq = strchr(spec, '=');
	size_t nlen = eq ? (size_t)(eq - spec) : strlen(spec);
	VALUE_T val = 1;

	if (nlen == 0)
		fatal("-D needs symbol name");
	if (eq)
		val = strtol(eq + 1, NULL, 0);

	struct cmd_def *d = (struct cmd_def *)malloc(sizeof(*d));
	if (!d)
		fatal("out of memory");
	d->name = (char *)malloc(nlen + 1);
	if (!d->name)
		fatal("out of memory");
	memcpy(d->name, spec, nlen);
	d->name[nlen] = '\0';
	d->val = val;
	d->next = cmd_defs;
	cmd_defs = d;
}

void
macro_apply_defines(void)
{
	struct cmd_def *d;
	for (d = cmd_defs; d != NULL; d = d->next) {
		item_t *ip = item_search_sym(d->name);
		if (!ip) {
			ip = item_alloc(S_ABS);
			ip->i_name = remember(d->name);
			ip->i_valu = d->val;
			item_insert(ip, H_LOCAL + hash(d->name));
		} else {
			ip->i_type = S_ABS;
			ip->i_valu = d->val;
		}
	}
}

/* ---------- Unified input stack (memory buffers + .include files) ---------- */
struct exp_frame {
	FILE	*fp;		/* non-NULL for .include file, NULL for memory buffer */
	char	*buf;
	size_t	len;
	size_t	pos;
	const char *name;	/* macro name or NULL */
	long	call_lineno;
	int	is_macro;
	/* Saved file state for .include frames */
	long	saved_lineno;
	const char *saved_module;
	const char *saved_filepath;
};

static struct exp_frame exp_stack[EXP_DEPTH];
static int exp_top;
static int total_expansions;
static unsigned long unique_counter;

static const char *incpaths[MAX_INCPATHS];
static int nincpaths;

/* Current line buffer returned char-by-char to nextchar() */
static char *cur_line;
static size_t cur_len;
static size_t cur_pos;

void
add_include_path(const char *dir)
{
	if (nincpaths >= MAX_INCPATHS)
		fatal("too many -I include paths");
	incpaths[nincpaths++] = dir;
}

static FILE *
open_in_dir(const char *dir, size_t dirlen, const char *filename, char *outbuf, size_t outsz)
{
	int n;

	if (dirlen > 0 && dir[dirlen - 1] == '/')
		n = snprintf(outbuf, outsz, "%.*s%s", (int)dirlen, dir, filename);
	else
		n = snprintf(outbuf, outsz, "%.*s/%s", (int)dirlen, dir, filename);
	if (n < 0 || (size_t)n >= outsz)
		return NULL;
	return fopen(outbuf, "r");
}

static int
in_memory_expansion(void)
{
	return exp_top > 0 && exp_stack[exp_top - 1].fp == NULL;
}

const char *
macro_active_name(void)
{
	int i;
	for (i = exp_top - 1; i >= 0; i--) {
		if (exp_stack[i].fp != NULL)
			return NULL;
		if (exp_stack[i].is_macro && exp_stack[i].name)
			return exp_stack[i].name;
	}
	return NULL;
}

long
macro_active_lineno(void)
{
	int i;
	for (i = exp_top - 1; i >= 0; i--) {
		if (exp_stack[i].fp != NULL)
			break;
		if (i == 0 || exp_stack[i - 1].fp != NULL)
			return exp_stack[i].call_lineno;
	}
	return lineno;
}

static void
push_expansion(char *buf, size_t len, const char *name, int is_macro)
{
	if (exp_top >= EXP_DEPTH) {
		free(buf);
		fatal("macro/repeat nesting depth exceeded (%d)", EXP_DEPTH);
	}
	if (++total_expansions > MAX_EXPANSIONS) {
		free(buf);
		fatal("macro/repeat expansion limit exceeded (%d)", MAX_EXPANSIONS);
	}
	struct exp_frame *f = &exp_stack[exp_top];
	memset(f, 0, sizeof(*f));
	f->buf = buf;
	f->len = len;
	f->pos = 0;
	f->name = name;
	f->call_lineno = (!in_memory_expansion()) ? lineno : exp_stack[exp_top - 1].call_lineno;
	f->is_macro = is_macro;
	exp_top++;
}

static void
push_include_file(const char *filename)
{
	FILE *fp = NULL;
	char pathbuf[1024];
	const char *opened = filename;
	const char *slash;
	int i;

	if (exp_top >= EXP_DEPTH)
		fatal("too many nested include/macro levels (%d)", EXP_DEPTH);

	if (filename[0] == '/') {
		fp = fopen(filename, "r");
	} else {
		if (current_filepath != NULL) {
			slash = strrchr(current_filepath, '/');
			if (slash != NULL) {
				fp = open_in_dir(current_filepath, (size_t)(slash - current_filepath),
						 filename, pathbuf, sizeof(pathbuf));
				if (fp != NULL)
					opened = pathbuf;
			}
		}
		if (fp == NULL)
			fp = fopen(filename, "r");
		for (i = 0; fp == NULL && i < nincpaths; i++) {
			fp = open_in_dir(incpaths[i], strlen(incpaths[i]),
					 filename, pathbuf, sizeof(pathbuf));
			if (fp != NULL)
				opened = pathbuf;
		}
	}
	if (!fp)
		fatal("cannot open %s", filename);

	struct exp_frame *f = &exp_stack[exp_top];
	memset(f, 0, sizeof(*f));
	f->fp = fp;
	f->saved_lineno = lineno + 1;
	f->saved_module = modulename;
	f->saved_filepath = current_filepath;
	exp_top++;

	current_filepath = remember(opened);
	slash = strrchr(current_filepath, '/');
	modulename = slash ? slash + 1 : current_filepath;
	lineno = 1;
}

static void
pop_expansion(void)
{
	if (exp_top <= 0)
		return;
	exp_top--;
	struct exp_frame *f = &exp_stack[exp_top];
	if (f->fp != NULL) {
		fclose(f->fp);
		f->fp = NULL;
		lineno = f->saved_lineno;
		modulename = f->saved_module;
		current_filepath = f->saved_filepath;
	} else {
		free(f->buf);
		f->buf = NULL;
		if (!in_memory_expansion())
			lineno = f->call_lineno + 1;
	}
}

static void
exit_current_macro(void)
{
	while (exp_top > 0) {
		if (exp_stack[exp_top - 1].fp != NULL)
			break;
		int was_macro = exp_stack[exp_top - 1].is_macro;
		pop_expansion();
		if (was_macro)
			return;
	}
	serror(".exitm outside of macro expansion");
}

/* Read one raw line from top of unified input stack or top-level FILE *input.
 * Returns 1 if a line was read (stored in sb, including trailing '\n' if present),
 * or 0 on EOF. */
static int
read_raw_line(struct sbuf *sb)
{
	sb_init(sb);
	while (exp_top > 0) {
		struct exp_frame *f = &exp_stack[exp_top - 1];
		if (f->fp != NULL) {
			int c = getc(f->fp);
			if (c == EOF) {
				pop_expansion();
				continue;
			}
			for (;;) {
				sb_putc(sb, (char)c);
				if (c == '\n')
					break;
				c = getc(f->fp);
				if (c == EOF)
					break;
			}
			return 1;
		}
		if (f->pos >= f->len) {
			pop_expansion();
			continue;
		}
		while (f->pos < f->len) {
			char c = f->buf[f->pos++];
			sb_putc(sb, c);
			if (c == '\n')
				break;
		}
		return 1;
	}

	if (!input)
		return 0;
	int c = getc(input);
	if (c == EOF)
		return 0;
	for (;;) {
		sb_putc(sb, (char)c);
		if (c == '\n')
			break;
		c = getc(input);
		if (c == EOF)
			break;
	}
	return 1;
}

/* ---------- Conditional assembly stack ---------- */
struct cond_frame {
	int	parent_active;
	int	branch_taken;
	int	currently_active;
	int	seen_else;
};

static struct cond_frame cond_stack[COND_DEPTH];
static int cond_top;

static int
cond_active(void)
{
	return cond_top == 0 ? 1 : cond_stack[cond_top - 1].currently_active;
}

/* ---------- Pass-1 constant expression evaluator for .if / .rept ---------- */
struct expr_ctx {
	const char *p;
	int err;
};

static int64_t eval_or(struct expr_ctx *cx);

static void
ex_skip(struct expr_ctx *cx)
{
	while (*cx->p == ' ' || *cx->p == '\t')
		cx->p++;
}

static int64_t
eval_primary(struct expr_ctx *cx)
{
	ex_skip(cx);
	if (*cx->p == '(') {
		cx->p++;
		int64_t v = eval_or(cx);
		ex_skip(cx);
		if (*cx->p == ')')
			cx->p++;
		else
			cx->err = 1;
		return v;
	}
	if (*cx->p == '-' || *cx->p == '+' || *cx->p == '!' || *cx->p == '~') {
		char op = *cx->p++;
		int64_t v = eval_primary(cx);
		if (op == '-') return -v;
		if (op == '+') return v;
		if (op == '!') return !v;
		return ~v;
	}
	if (isdigit((unsigned char)*cx->p)) {
		char *end = NULL;
		if (cx->p[0] == '0' && (cx->p[1] == 'b' || cx->p[1] == 'B')) {
			cx->p += 2;
			int64_t v = 0;
			while (*cx->p == '0' || *cx->p == '1') {
				v = (v << 1) | (*cx->p - '0');
				cx->p++;
			}
			return v;
		}
		long long v = strtoll(cx->p, &end, 0);
		cx->p = end;
		return (int64_t)v;
	}
#ifdef HEXPREFIX
	if (*cx->p == HEXPREFIX && isxdigit((unsigned char)cx->p[1])) {
		char *end = NULL;
		long long v = strtoll(cx->p + 1, &end, 16);
		cx->p = end;
		return (int64_t)v;
	}
#endif
	if (*cx->p == '\'' && cx->p[1] != '\0' && cx->p[2] == '\'') {
		int64_t v = (unsigned char)cx->p[1];
		cx->p += 3;
		return v;
	}
	if (is_ident_start((unsigned char)*cx->p)) {
		const char *start = cx->p;
		while (is_ident_char((unsigned char)*cx->p))
			cx->p++;
		size_t n = (size_t)(cx->p - start);
		char sym[256];
		if (n >= sizeof(sym))
			n = sizeof(sym) - 1;
		memcpy(sym, start, n);
		sym[n] = '\0';

		/* defined(SYM) or defined SYM */
		if (ci_eq(sym, "defined")) {
			ex_skip(cx);
			int paren = 0;
			if (*cx->p == '(') {
				paren = 1;
				cx->p++;
				ex_skip(cx);
			}
			const char *s2 = cx->p;
			while (is_ident_char((unsigned char)*cx->p))
				cx->p++;
			size_t n2 = (size_t)(cx->p - s2);
			if (n2 >= sizeof(sym))
				n2 = sizeof(sym) - 1;
			memcpy(sym, s2, n2);
			sym[n2] = '\0';
			if (paren) {
				ex_skip(cx);
				if (*cx->p == ')')
					cx->p++;
			}
			item_t *ip = item_search_sym(sym);
			return (ip != NULL && (ip->i_type & S_SCTMASK) != S_UND) ? 1 : 0;
		}

		item_t *ip = item_search_sym(sym);
		if (ip != NULL && (ip->i_type & S_SCTMASK) != S_UND)
			return (int64_t)ip->i_valu;
		return 0;
	}
	cx->err = 1;
	return 0;
}

static int64_t
eval_mul(struct expr_ctx *cx)
{
	int64_t v = eval_primary(cx);
	for (;;) {
		ex_skip(cx);
		if (*cx->p == '*') {
			cx->p++;
			v *= eval_primary(cx);
		} else if (*cx->p == '/') {
			cx->p++;
			int64_t r = eval_primary(cx);
			if (r == 0) { serror("division by zero in .if"); return 0; }
			v /= r;
		} else if (*cx->p == '%') {
			cx->p++;
			int64_t r = eval_primary(cx);
			if (r == 0) { serror("modulo by zero in .if"); return 0; }
			v %= r;
		} else {
			break;
		}
	}
	return v;
}

static int64_t
eval_add(struct expr_ctx *cx)
{
	int64_t v = eval_mul(cx);
	for (;;) {
		ex_skip(cx);
		if (*cx->p == '+') { cx->p++; v += eval_mul(cx); }
		else if (*cx->p == '-') { cx->p++; v -= eval_mul(cx); }
		else break;
	}
	return v;
}

static int64_t
eval_shift(struct expr_ctx *cx)
{
	int64_t v = eval_add(cx);
	for (;;) {
		ex_skip(cx);
		if (cx->p[0] == '<' && cx->p[1] == '<') { cx->p += 2; v <<= eval_add(cx); }
		else if (cx->p[0] == '>' && cx->p[1] == '>') { cx->p += 2; v >>= eval_add(cx); }
		else break;
	}
	return v;
}

static int64_t
eval_rel(struct expr_ctx *cx)
{
	int64_t v = eval_shift(cx);
	for (;;) {
		ex_skip(cx);
		if (cx->p[0] == '<' && cx->p[1] == '=') { cx->p += 2; v = (v <= eval_shift(cx)); }
		else if (cx->p[0] == '>' && cx->p[1] == '=') { cx->p += 2; v = (v >= eval_shift(cx)); }
		else if (cx->p[0] == '<' && cx->p[1] != '<' && cx->p[1] != '>') { cx->p++; v = (v < eval_shift(cx)); }
		else if (cx->p[0] == '>' && cx->p[1] != '>') { cx->p++; v = (v > eval_shift(cx)); }
		else break;
	}
	return v;
}

static int64_t
eval_eq(struct expr_ctx *cx)
{
	int64_t v = eval_rel(cx);
	for (;;) {
		ex_skip(cx);
		if (cx->p[0] == '=' && cx->p[1] == '=') { cx->p += 2; v = (v == eval_rel(cx)); }
		else if ((cx->p[0] == '!' && cx->p[1] == '=') || (cx->p[0] == '<' && cx->p[1] == '>')) {
			cx->p += 2; v = (v != eval_rel(cx));
		}
		else break;
	}
	return v;
}

static int64_t
eval_bitand(struct expr_ctx *cx)
{
	int64_t v = eval_eq(cx);
	for (;;) {
		ex_skip(cx);
		if (cx->p[0] == '&' && cx->p[1] != '&') { cx->p++; v &= eval_eq(cx); }
		else break;
	}
	return v;
}

static int64_t
eval_bitxor(struct expr_ctx *cx)
{
	int64_t v = eval_bitand(cx);
	for (;;) {
		ex_skip(cx);
		if (*cx->p == '^') { cx->p++; v ^= eval_bitand(cx); }
		else break;
	}
	return v;
}

static int64_t
eval_bitor(struct expr_ctx *cx)
{
	int64_t v = eval_bitxor(cx);
	for (;;) {
		ex_skip(cx);
		if (cx->p[0] == '|' && cx->p[1] != '|') { cx->p++; v |= eval_bitxor(cx); }
		else break;
	}
	return v;
}

static int64_t
eval_and(struct expr_ctx *cx)
{
	int64_t v = eval_bitor(cx);
	for (;;) {
		ex_skip(cx);
		if (cx->p[0] == '&' && cx->p[1] == '&') {
			cx->p += 2;
			int64_t r = eval_bitor(cx);
			v = (v && r);
		} else break;
	}
	return v;
}

static int64_t
eval_or(struct expr_ctx *cx)
{
	int64_t v = eval_and(cx);
	for (;;) {
		ex_skip(cx);
		if (cx->p[0] == '|' && cx->p[1] == '|') {
			cx->p += 2;
			int64_t r = eval_and(cx);
			v = (v || r);
		} else break;
	}
	return v;
}

static int64_t
eval_const_expr(const char *s)
{
	struct expr_ctx cx;
	cx.p = s;
	cx.err = 0;
	int64_t v = eval_or(&cx);
	if (cx.err)
		serror("invalid constant expression in directive: %s", s);
	return v;
}

/* ---------- Macro table ---------- */
struct macro_param {
	char	*name;
	char	*defval;
	int	req;
	int	vararg;
};

struct macro_def {
	char	*name;
	int	dialect;
	int	nparams;
	struct macro_param params[MAX_PARAMS];
	char	*body;
	size_t	body_len;
	struct macro_def *next;
};

static struct macro_def *macros;

static struct macro_def *
find_macro(const char *name)
{
	struct macro_def *m;
	for (m = macros; m != NULL; m = m->next) {
		if (macro_name_eq(m->name, name))
			return m;
	}
	return NULL;
}

static void
free_macro_def(struct macro_def *m)
{
	int i;
	free(m->name);
	for (i = 0; i < m->nparams; i++) {
		free(m->params[i].name);
		free(m->params[i].defval);
	}
	free(m->body);
	free(m);
}

static void
purge_macro(const char *name)
{
	struct macro_def **pp = &macros;
	while (*pp) {
		if (macro_name_eq((*pp)->name, name)) {
			struct macro_def *dead = *pp;
			*pp = dead->next;
			free_macro_def(dead);
			return;
		}
		pp = &(*pp)->next;
	}
	serror("undefined macro '%s' in .purgem", name);
}

/* ---------- Line tokenization helpers ---------- */
static const char *
skip_ws(const char *p)
{
	while (*p == ' ' || *p == '\t')
		p++;
	return p;
}

/* Strip trailing comments and whitespace into a trimmed copy (respecting quotes) */
static void
strip_comment_trim(const char *src, char *dst, size_t dstsz)
{
	const char *p = src;
	size_t out = 0;
	char q = 0;

	while (*p && *p != '\n' && *p != '\r') {
		if (q) {
			if (*p == '\\' && p[1]) {
				if (out + 2 < dstsz) { dst[out++] = *p++; dst[out++] = *p++; }
				else break;
				continue;
			}
			if (*p == q)
				q = 0;
		} else {
			if (*p == '\'' || *p == '"')
				q = *p;
			else if (is_comment_char((unsigned char)*p))
				break;
			else if (p[0] == '/' && p[1] == '/')
				break;
		}
		if (out + 1 < dstsz)
			dst[out++] = *p;
		p++;
	}
	while (out > 0 && (dst[out - 1] == ' ' || dst[out - 1] == '\t'))
		out--;
	dst[out] = '\0';
}

/* Read one identifier/directive token starting at p; returns pointer after token. */
static const char *
read_word(const char *p, char *buf, size_t bufsz)
{
	size_t n = 0;
	p = skip_ws(p);
	while (*p && (isalnum((unsigned char)*p) || *p == '_' || *p == '.' || *p == '$' || *p == '@')) {
		if (n + 1 < bufsz)
			buf[n++] = *p;
		p++;
	}
	buf[n] = '\0';
	return p;
}

/* Split comma-separated list respecting quotes, (), [] */
static int
split_args(const char *src, char **argv, int max_args)
{
	char clean[2048];
	strip_comment_trim(src, clean, sizeof(clean));
	const char *p = skip_ws(clean);
	if (*p == '\0')
		return 0;

	int n = 0;
	while (*p && n < max_args) {
		p = skip_ws(p);
		const char *start = p;
		int depth = 0;
		char q = 0;
		while (*p) {
			if (q) {
				if (*p == '\\' && p[1]) { p += 2; continue; }
				if (*p == q) q = 0;
			} else {
				if (*p == '\'' || *p == '"') q = *p;
				else if (*p == '(' || *p == '[') depth++;
				else if (*p == ')' || *p == ']') { if (depth > 0) depth--; }
				else if (*p == ',' && depth == 0) break;
			}
			p++;
		}
		const char *end = p;
		while (end > start && (end[-1] == ' ' || end[-1] == '\t'))
			end--;
		size_t len = (size_t)(end - start);
		char *a = (char *)malloc(len + 1);
		if (!a)
			fatal("out of memory");
		memcpy(a, start, len);
		a[len] = '\0';
		argv[n++] = a;
		if (*p == ',')
			p++;
	}
	return n;
}

/* Check if a word is a built-in keyword/mnemonic/directive */
static int
is_builtin_keyword(const char *word)
{
	if (ci_eq(word, ".macro") || ci_eq(word, ".endm") || ci_eq(word, ".endmacro") ||
	    ci_eq(word, ".exitm") || ci_eq(word, ".purgem") ||
	    ci_eq(word, ".rept") || ci_eq(word, ".irp") || ci_eq(word, ".irpc") || ci_eq(word, ".endr") ||
	    ci_eq(word, ".if") || ci_eq(word, ".ifdef") || ci_eq(word, ".ifndef") ||
	    ci_eq(word, ".ifb") || ci_eq(word, ".ifnb") || ci_eq(word, ".elseif") ||
	    ci_eq(word, ".elif") || ci_eq(word, ".else") || ci_eq(word, ".endif") ||
	    ci_eq(word, ".error") || ci_eq(word, ".warning"))
		return 1;
	item_t *ip = item_search(word);
	return (ip != NULL && hashindex < H_SIZE);
}

/* Check if a raw line starts a nested macro or terminates one */
static int
is_macro_start_line(const char *line)
{
	char w1[128], w2[128];
	const char *p = read_word(line, w1, sizeof(w1));
	if (ci_eq(w1, ".macro"))
		return 1;
#if defined(COMPAT_MOTOROLA) || defined(COMPAT_INTEL) || defined(COMPAT_ASM51) || defined(COMPAT_MPASM)
	if (w1[0] != '\0') {
		read_word(p, w2, sizeof(w2));
		if (ci_eq(w2, "macro"))
			return 1;
	}
#else
	(void)p; (void)w2;
#endif
	return 0;
}

static int
is_macro_end_line(const char *line)
{
	char w1[128];
	read_word(line, w1, sizeof(w1));
	if (ci_eq(w1, ".endm") || ci_eq(w1, ".endmacro"))
		return 1;
#if defined(COMPAT_MOTOROLA) || defined(COMPAT_INTEL) || defined(COMPAT_ASM51) || defined(COMPAT_MPASM)
	if (ci_eq(w1, "endm"))
		return 1;
#endif
	return 0;
}

static int
is_rept_start_line(const char *line)
{
	char w1[128];
	read_word(line, w1, sizeof(w1));
	if (ci_eq(w1, ".rept") || ci_eq(w1, ".irp") || ci_eq(w1, ".irpc"))
		return 1;
#if defined(COMPAT_INTEL) || defined(COMPAT_ASM51)
	if (ci_eq(w1, "rept") || ci_eq(w1, "irp"))
		return 1;
#endif
	return 0;
}

static int
is_rept_end_line(const char *line)
{
	char w1[128];
	read_word(line, w1, sizeof(w1));
	if (ci_eq(w1, ".endr"))
		return 1;
#if defined(COMPAT_INTEL) || defined(COMPAT_ASM51)
	if (ci_eq(w1, "endm"))
		return 1;
#endif
	return 0;
}

/* ---------- Collect block until matching terminator ---------- */
static char *
collect_block(int is_macro, size_t *out_len)
{
	struct sbuf body;
	sb_init(&body);
	int depth = 1;
	long extra_lines = 0;

	for (;;) {
		struct sbuf line;
		if (!read_raw_line(&line)) {
			sb_free(&line);
			sb_free(&body);
			fatal(is_macro ? "unterminated .macro definition" : "unterminated .rept/.irp block");
		}
		if (!in_memory_expansion())
			extra_lines++;
		if (is_macro ? is_macro_start_line(line.data) : is_rept_start_line(line.data)) {
			depth++;
		} else if (is_macro ? is_macro_end_line(line.data) : is_rept_end_line(line.data)) {
			depth--;
			if (depth == 0) {
				sb_free(&line);
				break;
			}
		}
		sb_putn(&body, line.data, line.len);
		sb_free(&line);
	}
	if (!in_memory_expansion())
		lineno += extra_lines;
	*out_len = body.len;
	return body.data ? body.data : strdup("");
}

/* ---------- Macro definition ---------- */
static void
define_macro(const char *name, const char *param_str, int dialect)
{
	size_t body_len = 0;
	char *body = collect_block(1, &body_len);

	if (is_builtin_keyword(name)) {
		serror("cannot redefine keyword '%s' as macro", name);
		free(body);
		return;
	}

	struct macro_def *m = (struct macro_def *)calloc(1, sizeof(*m));
	if (!m)
		fatal("out of memory");
	m->name = strdup(name);
	m->dialect = dialect;
	m->body = body;
	m->body_len = body_len;

	char *raw_params[MAX_PARAMS];
	int np = split_args(param_str, raw_params, MAX_PARAMS);
	int i;
	for (i = 0; i < np; i++) {
		char *p = raw_params[i];
		char *eq = strchr(p, '=');
		char *defv = NULL;
		if (eq) {
			*eq = '\0';
			defv = strdup(skip_ws(eq + 1));
		}
		/* Trim trailing ws on name before checking :req / :vararg */
		size_t nl = strlen(p);
		while (nl > 0 && (p[nl - 1] == ' ' || p[nl - 1] == '\t'))
			p[--nl] = '\0';

		int req = 0, vararg = 0;
		char *colon = strchr(p, ':');
		if (colon) {
			*colon = '\0';
			if (ci_eq(colon + 1, "req"))
				req = 1;
			else if (ci_eq(colon + 1, "vararg"))
				vararg = 1;
			else
				serror("unknown macro parameter qualifier ':%s'", colon + 1);
		}
		if ((dialect & MD_BARE) && is_builtin_keyword(p))
			warning("macro parameter '%s' shadows register or keyword", p);

		m->params[m->nparams].name = strdup(p);
		m->params[m->nparams].defval = defv;
		m->params[m->nparams].req = req;
		m->params[m->nparams].vararg = vararg;
		m->nparams++;
		free(raw_params[i]);
	}

	/* Replace existing macro of same name if already defined */
	struct macro_def **pp = &macros;
	while (*pp) {
		if (macro_name_eq((*pp)->name, name)) {
			struct macro_def *old = *pp;
			m->next = old->next;
			*pp = m;
			free_macro_def(old);
			return;
		}
		pp = &(*pp)->next;
	}
	m->next = macros;
	macros = m;
}

/* ---------- Macro body substitution ---------- */
static char *
substitute_body(const struct macro_def *m, char **args, int nargs, const char *leading_label, size_t *out_len)
{
	struct sbuf out;
	sb_init(&out);

	if (leading_label && leading_label[0]) {
		sb_puts(&out, leading_label);
		sb_puts(&out, ":\n");
	}

	/* Resolve effective values for declared parameters */
	char *vals[MAX_PARAMS];
	int i;
	for (i = 0; i < m->nparams; i++) {
		if (m->params[i].vararg) {
			struct sbuf va;
			sb_init(&va);
			int j;
			for (j = i; j < nargs; j++) {
				if (j > i)
					sb_puts(&va, ", ");
				sb_puts(&va, args[j]);
			}
			vals[i] = va.data ? va.data : strdup("");
		} else if (i < nargs && args[i][0] != '\0') {
			vals[i] = strdup(args[i]);
		} else if (m->params[i].defval != NULL) {
			vals[i] = strdup(m->params[i].defval);
		} else {
			if (m->params[i].req)
				serror("missing required argument '%s' for macro '%s'", m->params[i].name, m->name);
			vals[i] = strdup("");
		}
	}

	unsigned long uid = unique_counter++;
	char uid_str[32], narg_str[32];
	snprintf(uid_str, sizeof(uid_str), "%lu", uid);
	snprintf(narg_str, sizeof(narg_str), "%d", nargs);

	/* Collect dialect LOCAL / .local label lists at top of body */
	char *locals[MAX_LOCALS];
	int nlocals = 0;
	const char *p = m->body;

#if defined(COMPAT_MPASM) || defined(COMPAT_INTEL) || defined(COMPAT_ASM51) || defined(COMPAT_CA65)
	if (m->dialect & MD_BARE) {
		for (;;) {
			const char *ls = p;
			char w[64];
			const char *after = read_word(ls, w, sizeof(w));
			if (ci_eq(w, "local") || ci_eq(w, ".local")) {
				const char *eol = strchr(after, '\n');
				size_t ll = eol ? (size_t)(eol - after) : strlen(after);
				char *tmp = (char *)malloc(ll + 1);
				if (!tmp) fatal("out of memory");
				memcpy(tmp, after, ll);
				tmp[ll] = '\0';
				char *largs[MAX_LOCALS];
				int nl = split_args(tmp, largs, MAX_LOCALS - nlocals);
				int k;
				for (k = 0; k < nl; k++)
					locals[nlocals++] = largs[k];
				free(tmp);
				p = eol ? eol + 1 : after + ll;
				continue;
			}
			break;
		}
	}
#endif

	char in_quote = 0;
	int in_comment = 0;

	while (*p) {
		if (*p == '\n') {
			in_quote = 0;
			in_comment = 0;
			sb_putc(&out, *p++);
			continue;
		}
		if (in_comment) {
			sb_putc(&out, *p++);
			continue;
		}
		if (in_quote) {
			/* Allow native \param, \@, \#, \() inside quotes (needed for .irpc '\c' and .ascii "\msg") */
			if (*p == '\\' && (m->dialect & MD_BSLASH)) {
				if (p[1] == '(' && p[2] == ')') { p += 3; continue; }
				if (p[1] == '@') { sb_puts(&out, uid_str); p += 2; continue; }
				if (p[1] == '#') { sb_puts(&out, narg_str); p += 2; continue; }
				if (p[1] >= '1' && p[1] <= '9') {
					int idx = p[1] - '1';
					if (idx < m->nparams) sb_puts(&out, vals[idx]);
					else if (idx < nargs) sb_puts(&out, args[idx]);
					p += 2;
					continue;
				}
				if (isalpha((unsigned char)p[1]) || p[1] == '_') {
					const char *s = p + 1;
					const char *e = s;
					while (isalnum((unsigned char)*e) || *e == '_')
						e++;
					size_t len = (size_t)(e - s);
					int matched = 0;
					for (i = 0; i < m->nparams; i++) {
						if (strlen(m->params[i].name) == len &&
						    strncmp(m->params[i].name, s, len) == 0) {
							sb_puts(&out, vals[i]);
							matched = 1;
							break;
						}
					}
					if (matched) { p = e; continue; }
				}
			}
			if (*p == '\\' && p[1]) {
				sb_putc(&out, *p++);
				sb_putc(&out, *p++);
				continue;
			}
			if (*p == in_quote)
				in_quote = 0;
			sb_putc(&out, *p++);
			continue;
		}
		if (*p == '"' || *p == '\'') {
			in_quote = *p;
			sb_putc(&out, *p++);
			continue;
		}
		if (is_comment_char((unsigned char)*p) || (p[0] == '/' && p[1] == '/')) {
			in_comment = 1;
			sb_putc(&out, *p++);
			continue;
		}

		/* Native backslash forms: \param, \1..\9, \@, \#, \(), \\ */
		if (*p == '\\' && (m->dialect & MD_BSLASH)) {
			if (p[1] == '\\') {
				sb_putc(&out, '\\');
				p += 2;
				continue;
			}
			if (p[1] == '(' && p[2] == ')') {
				p += 3;
				continue;
			}
			if (p[1] == '@') {
				sb_puts(&out, uid_str);
				p += 2;
				continue;
			}
			if (p[1] == '#') {
				sb_puts(&out, narg_str);
				p += 2;
				continue;
			}
			if (p[1] >= '1' && p[1] <= '9') {
				int idx = p[1] - '1';
				if (idx < m->nparams)
					sb_puts(&out, vals[idx]);
				else if (idx < nargs)
					sb_puts(&out, args[idx]);
				p += 2;
				continue;
			}
			if (isalpha((unsigned char)p[1]) || p[1] == '_') {
				const char *s = p + 1;
				const char *e = s;
				while (isalnum((unsigned char)*e) || *e == '_')
					e++;
				size_t len = (size_t)(e - s);
				int matched = 0;
				for (i = 0; i < m->nparams; i++) {
					if (strlen(m->params[i].name) == len &&
					    strncmp(m->params[i].name, s, len) == 0) {
						sb_puts(&out, vals[i]);
						matched = 1;
						break;
					}
				}
				if (matched) {
					p = e;
					continue;
				}
			}
		}

		/* COMPAT_APPLE: $0..$9 and $param */
		if (*p == '$' && (m->dialect & MD_DOLLAR)) {
			if (p[1] >= '0' && p[1] <= '9') {
				int idx = p[1] - '0';
				if (idx < m->nparams)
					sb_puts(&out, vals[idx]);
				else if (idx < nargs)
					sb_puts(&out, args[idx]);
				p += 2;
				continue;
			}
			if (isalpha((unsigned char)p[1]) || p[1] == '_') {
				const char *s = p + 1;
				const char *e = s;
				while (isalnum((unsigned char)*e) || *e == '_')
					e++;
				size_t len = (size_t)(e - s);
				int matched = 0;
				for (i = 0; i < m->nparams; i++) {
					if (strlen(m->params[i].name) == len &&
					    strncmp(m->params[i].name, s, len) == 0) {
						sb_puts(&out, vals[i]);
						matched = 1;
						break;
					}
				}
				if (matched) {
					p = e;
					continue;
				}
			}
		}

		/* COMPAT_AVRASM: @0..@9 */
		if (*p == '@' && (m->dialect & MD_ATNUM) && p[1] >= '0' && p[1] <= '9') {
			int idx = p[1] - '0';
			if (idx < m->nparams)
				sb_puts(&out, vals[idx]);
			else if (idx < nargs)
				sb_puts(&out, args[idx]);
			p += 2;
			continue;
		}

		/* COMPAT_INTEL: & token pasting */
		if (*p == '&' && (m->dialect & MD_AMP)) {
			if (isalpha((unsigned char)p[1]) || p[1] == '_') {
				const char *s = p + 1;
				const char *e = s;
				while (isalnum((unsigned char)*e) || *e == '_')
					e++;
				size_t len = (size_t)(e - s);
				int matched = 0;
				for (i = 0; i < m->nparams; i++) {
					if (strlen(m->params[i].name) == len &&
					    strncmp(m->params[i].name, s, len) == 0) {
						sb_puts(&out, vals[i]);
						if (*e == '&')
							e++;
						matched = 1;
						break;
					}
				}
				if (matched) {
					p = e;
					continue;
				}
			}
		}

		/* Token-aware bare identifiers: NARG / .paramcount, LOCAL labels, bare param names */
		if ((m->dialect & (MD_BARE | MD_NARG)) && (isalpha((unsigned char)*p) || *p == '_' || *p == '.')) {
			const char *s = p;
			const char *e = s;
			while (isalnum((unsigned char)*e) || *e == '_' || *e == '.')
				e++;
			size_t len = (size_t)(e - s);
			int matched = 0;

			if ((m->dialect & MD_NARG) &&
			    ((len == 4 && strncasecmp(s, "NARG", 4) == 0) ||
			     (len == 11 && strncasecmp(s, ".paramcount", 11) == 0))) {
				sb_puts(&out, narg_str);
				matched = 1;
			}
			if (!matched && nlocals > 0) {
				for (i = 0; i < nlocals; i++) {
					if (strlen(locals[i]) == len && strncmp(locals[i], s, len) == 0) {
						sb_puts(&out, ".Lm");
						sb_puts(&out, uid_str);
						sb_putc(&out, '_');
						sb_puts(&out, locals[i]);
						matched = 1;
						break;
					}
				}
			}
			if (!matched && (m->dialect & MD_BARE)) {
				for (i = 0; i < m->nparams; i++) {
					if (strlen(m->params[i].name) == len &&
					    strncmp(m->params[i].name, s, len) == 0) {
						sb_puts(&out, vals[i]);
						matched = 1;
						break;
					}
				}
			}
			if (matched) {
				if ((m->dialect & MD_AMP) && *e == '&')
					e++;
				p = e;
				continue;
			}
			sb_putn(&out, s, len);
			p = e;
			continue;
		}

		sb_putc(&out, *p++);
	}

	for (i = 0; i < m->nparams; i++)
		free(vals[i]);
	for (i = 0; i < nlocals; i++)
		free(locals[i]);

	*out_len = out.len;
	return out.data ? out.data : strdup("");
}

/* ---------- Repeat expansion (.rept / .irp / .irpc) ---------- */
static void
expand_rept(int64_t count)
{
	size_t blen = 0;
	char *body = collect_block(0, &blen);
	if (count <= 0) {
		free(body);
		return;
	}
	struct sbuf out;
	sb_init(&out);
	int64_t i;
	for (i = 0; i < count; i++)
		sb_putn(&out, body, blen);
	free(body);
	if (out.len > 0)
		push_expansion(out.data, out.len, NULL, 0);
	else
		sb_free(&out);
}

static void
expand_irp(const char *sym, char **items, int nitems, int is_chars)
{
	size_t blen = 0;
	char *body = collect_block(0, &blen);

	char irp_name[] = ".irp";
	char *symcopy = strdup(sym);
	if (!symcopy)
		fatal("out of memory");

	struct macro_def tmp;
	memset(&tmp, 0, sizeof(tmp));
	tmp.name = irp_name;
	tmp.dialect = MD_BSLASH;
	tmp.nparams = 1;
	tmp.params[0].name = symcopy;
	tmp.body = body;
	tmp.body_len = blen;

	struct sbuf out;
	sb_init(&out);

	if (is_chars) {
		const char *s = (nitems > 0) ? items[0] : "";
		size_t k;
		for (k = 0; s[k] != '\0'; k++) {
			char ch[2];
			ch[0] = s[k];
			ch[1] = '\0';
			char *a[1] = { ch };
			size_t slen = 0;
			char *sub = substitute_body(&tmp, a, 1, NULL, &slen);
			sb_putn(&out, sub, slen);
			free(sub);
		}
	} else {
		int i;
		for (i = 0; i < nitems; i++) {
			char *a[1] = { items[i] };
			size_t slen = 0;
			char *sub = substitute_body(&tmp, a, 1, NULL, &slen);
			sb_putn(&out, sub, slen);
			free(sub);
		}
	}
	free(symcopy);
	free(body);
	if (out.len > 0)
		push_expansion(out.data, out.len, NULL, 0);
	else
		sb_free(&out);
}

/* ---------- Process one raw line; returns 1 if consumed by preprocessor ---------- */
static int
process_line(const char *line)
{
	char w1[128], w2[128], clean[2048];
	const char *p = read_word(line, w1, sizeof(w1));

	/* 1. Conditional directives (always inspected, even when skipping) */
	if (ci_eq(w1, ".if") || ci_eq(w1, ".ifdef") || ci_eq(w1, ".ifndef") ||
	    ci_eq(w1, ".ifb") || ci_eq(w1, ".ifnb")) {
		if (cond_top >= COND_DEPTH)
			fatal("conditional nesting too deep");
		int parent = cond_active();
		int taken = 0;
		if (parent) {
			strip_comment_trim(p, clean, sizeof(clean));
			if (ci_eq(w1, ".if")) {
				taken = (eval_const_expr(clean) != 0);
			} else if (ci_eq(w1, ".ifdef") || ci_eq(w1, ".ifndef")) {
				char sym[128];
				read_word(clean, sym, sizeof(sym));
				item_t *ip = item_search_sym(sym);
				int def = (ip != NULL && (ip->i_type & S_SCTMASK) != S_UND);
				taken = ci_eq(w1, ".ifdef") ? def : !def;
			} else if (ci_eq(w1, ".ifb") || ci_eq(w1, ".ifnb")) {
				const char *s = skip_ws(clean);
				if (*s == '<') {
					size_t l = strlen(s);
					int blank = (l >= 2 && s[l - 1] == '>' && l == 2);
					taken = ci_eq(w1, ".ifb") ? blank : !blank;
				} else {
					int blank = (*s == '\0');
					taken = ci_eq(w1, ".ifb") ? blank : !blank;
				}
			}
		}
		cond_stack[cond_top].parent_active = parent;
		cond_stack[cond_top].branch_taken = taken;
		cond_stack[cond_top].currently_active = parent && taken;
		cond_stack[cond_top].seen_else = 0;
		cond_top++;
		return 1;
	}
	if (ci_eq(w1, ".elseif") || ci_eq(w1, ".elif")) {
		if (cond_top <= 0 || cond_stack[cond_top - 1].seen_else) {
			serror("misplaced %s", w1);
			return 1;
		}
		struct cond_frame *cf = &cond_stack[cond_top - 1];
		if (cf->parent_active && !cf->branch_taken) {
			strip_comment_trim(p, clean, sizeof(clean));
			int taken = (eval_const_expr(clean) != 0);
			cf->branch_taken = taken;
			cf->currently_active = taken;
		} else {
			cf->currently_active = 0;
		}
		return 1;
	}
	if (ci_eq(w1, ".else")) {
		if (cond_top <= 0 || cond_stack[cond_top - 1].seen_else) {
			serror("misplaced .else");
			return 1;
		}
		struct cond_frame *cf = &cond_stack[cond_top - 1];
		cf->seen_else = 1;
		cf->currently_active = cf->parent_active && !cf->branch_taken;
		return 1;
	}
	if (ci_eq(w1, ".endif")) {
		if (cond_top <= 0) {
			serror("unmatched .endif");
			return 1;
		}
		cond_top--;
		return 1;
	}

	/* If currently skipping inside a false conditional branch, discard the line */
	if (!cond_active())
		return 1;

	/* 2. .include (and COMPAT_MPASM INCLUDE) */
	if (ci_eq(w1, ".include")
#ifdef COMPAT_MPASM
	    || ci_eq(w1, "include")
#endif
	) {
		strip_comment_trim(p, clean, sizeof(clean));
		const char *fn = skip_ws(clean);
		size_t fl = strlen(fn);
		char unq[1024];
		if (fl >= 2 && ((fn[0] == '"' && fn[fl - 1] == '"') ||
				(fn[0] == '<' && fn[fl - 1] == '>'))) {
			size_t n = fl - 2;
			if (n >= sizeof(unq)) n = sizeof(unq) - 1;
			memcpy(unq, fn + 1, n);
			unq[n] = '\0';
			fn = unq;
		}
		if (fn[0] == '\0')
			serror(".include requires filename");
		else
			push_include_file(fn);
		return 2;	/* consumed and switched file; do not emit '\n' */
	}

	/* 3. .error / .warning */
	if (ci_eq(w1, ".error") || ci_eq(w1, ".warning")) {
		strip_comment_trim(p, clean, sizeof(clean));
		const char *msg = skip_ws(clean);
		size_t ml = strlen(msg);
		char unq[1024];
		if (ml >= 2 && msg[0] == '"' && msg[ml - 1] == '"') {
			size_t n = ml - 2;
			if (n >= sizeof(unq)) n = sizeof(unq) - 1;
			memcpy(unq, msg + 1, n);
			unq[n] = '\0';
			msg = unq;
		}
		if (ci_eq(w1, ".error"))
			serror("%s", msg);
		else
			warning("%s", msg);
		return 1;
	}

	/* 3. .rept / .irp / .irpc */
	if (ci_eq(w1, ".rept")
#if defined(COMPAT_INTEL) || defined(COMPAT_ASM51)
	    || ci_eq(w1, "rept")
#endif
	) {
		strip_comment_trim(p, clean, sizeof(clean));
		expand_rept(eval_const_expr(clean));
		return 1;
	}
	if (ci_eq(w1, ".irp") || ci_eq(w1, ".irpc")
#if defined(COMPAT_INTEL) || defined(COMPAT_ASM51)
	    || ci_eq(w1, "irp")
#endif
	) {
		int is_chars = ci_eq(w1, ".irpc");
		char *args[MAX_ARGS];
		int n = split_args(p, args, MAX_ARGS);
		if (n < 1) {
			serror("%s requires symbol name", w1);
		} else {
			expand_irp(args[0], args + 1, n - 1, is_chars);
		}
		int i;
		for (i = 0; i < n; i++)
			free(args[i]);
		return 1;
	}

	/* 4. .macro / .exitm / .purgem */
	if (ci_eq(w1, ".macro")) {
		const char *rest = read_word(p, w2, sizeof(w2));
		if (w2[0] == '\0') {
			serror(".macro requires a name");
			return 1;
		}
		int d = MD_BSLASH;
#ifdef COMPAT_APPLE
		d |= MD_DOLLAR;
#endif
#ifdef COMPAT_AVRASM
		d |= MD_ATNUM;
#endif
#if defined(COMPAT_SDCC) || defined(COMPAT_CA65)
		d |= MD_BARE;
#endif
#ifdef COMPAT_CA65
		d |= MD_NARG;
#endif
		define_macro(w2, rest, d);
		return 1;
	}
	if (ci_eq(w1, ".exitm")
#ifdef COMPAT_MOTOROLA
	    || ci_eq(w1, "mexit")
#endif
#if defined(COMPAT_MPASM) || defined(COMPAT_INTEL) || defined(COMPAT_ASM51)
	    || ci_eq(w1, "exitm")
#endif
#ifdef COMPAT_CA65
	    || ci_eq(w1, ".exitmacro")
#endif
	) {
		exit_current_macro();
		return 1;
	}
	if (ci_eq(w1, ".purgem")) {
		read_word(p, w2, sizeof(w2));
		if (w2[0] == '\0')
			serror(".purgem requires a macro name");
		else
			purge_macro(w2);
		return 1;
	}

	/* 5. Label-position dialect definitions: `name MACRO [params]` */
#if defined(COMPAT_MOTOROLA) || defined(COMPAT_INTEL) || defined(COMPAT_ASM51) || defined(COMPAT_MPASM)
	if (w1[0] != '\0' && *skip_ws(p) != ':') {
		const char *rest = read_word(p, w2, sizeof(w2));
		if (ci_eq(w2, "macro")) {
			int d = MD_BSLASH;
#ifdef COMPAT_MOTOROLA
			d |= MD_NARG;
#endif
#if defined(COMPAT_INTEL) || defined(COMPAT_ASM51)
			d |= MD_BARE | MD_AMP;
#endif
#ifdef COMPAT_MPASM
			d |= MD_BARE;
#endif
			define_macro(w1, rest, d);
			return 1;
		}
	}
#endif

	/* 6. Macro invocation: `name [args]` or `label: name [args]` */
	if (w1[0] != '\0') {
		const char *after_w1 = skip_ws(p);
		const char *inv_name = w1;
		const char *inv_args = after_w1;
		const char *leading_label = NULL;

		if (*after_w1 == ':') {
			leading_label = w1;
			inv_args = read_word(after_w1 + 1, w2, sizeof(w2));
			inv_name = w2;
		}
		if (inv_name[0] != '\0') {
			struct macro_def *m = find_macro(inv_name);
			if (m != NULL) {
				char *args[MAX_ARGS];
				int nargs = split_args(inv_args, args, MAX_ARGS);
				size_t elen = 0;
				char *ebuf = substitute_body(m, args, nargs, leading_label, &elen);
				int i;
				for (i = 0; i < nargs; i++)
					free(args[i]);
				if (elen > 0)
					push_expansion(ebuf, elen, m->name, 1);
				else
					free(ebuf);
				return 1;
			}
		}
	}

	return 0;
}

/* ---------- Public character pump called by scanner.c:nextchar() ---------- */
int
macro_nextchar(void)
{
	for (;;) {
		if (cur_pos < cur_len)
			return (unsigned char)cur_line[cur_pos++];

		free(cur_line);
		cur_line = NULL;
		cur_len = 0;
		cur_pos = 0;

		struct sbuf line;
		if (!read_raw_line(&line)) {
			sb_free(&line);
			return 0;
		}
		int rc = process_line(line.data);
		if (rc != 0) {
			sb_free(&line);
			/* Return a single newline for top-level/file directive lines so lineno advances
			 * (except rc == 2 for .include which already switched to line 1 of the new file) */
			if (rc == 1 && !in_memory_expansion()) {
				cur_line = strdup("\n");
				cur_len = 1;
				cur_pos = 0;
			}
			continue;
		}
		cur_line = line.data;
		cur_len = line.len;
		cur_pos = 0;
	}
}

void
macro_eof_check(void)
{
	if (cond_top > 0) {
		serror("unterminated .if block at end of file");
		cond_top = 0;
	}
}

void
macro_reset(void)
{
	while (exp_top > 0)
		pop_expansion();
	free(cur_line);
	cur_line = NULL;
	cur_len = 0;
	cur_pos = 0;
	cond_top = 0;
	total_expansions = 0;
}
