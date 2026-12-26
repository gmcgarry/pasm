#define LISTING
#define THREE_PASS
#define COMPAT_GAS
#define COMPAT_ELF
#define ELF
#if 0
#define ASLD
#endif

/* ========== Machine independent type declarations ========== */

#define IGNORECASE_KEYWORDS
#define WORDSIZE	4

/*
#define WORDS_REVERSED
#define BYTES_REVERSED
*/

#define ADDR_T		int64_t
#define word_t		unsigned int

#define ALIGNWORD	4
#define ALIGNSECT	4
#define VALWIDTH	8

/* Some character constants for scanner*/
#define ASC_COMMENT     '#'
#define CTRL(x)         ((x) & 037)
#define ISALNUM(c)      (isalnum(c) || (c) == '_' || (c) == '.')

#define OUTPUT_FORMAT	"hex"
