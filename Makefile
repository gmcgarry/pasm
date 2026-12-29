CC        ?= gcc
YACC      ?= yacc
INSTALL   ?= install
PREFIX    ?= /usr/local
BINDIR    ?= $(PREFIX)/bin
MANDIR    ?= $(PREFIX)/share/man/man1
DESTDIR   ?=

COPTIONS  ?= -Wall -Wextra -Wstrict-prototypes -Wmissing-prototypes \
             -Wold-style-definition -Wshadow -Wformat=2 -Wpointer-arith \
             -Wundef -Wredundant-decls -Wwrite-strings -Wcast-qual 
#COPTIONS  += -g
LDOPTIONS ?=
WERROR    ?= 0

MACH      ?= i386
TARGETS   := 1802 6502 6800 6805 6809 68k 8051 8080 aarch64 arm avr csky i386 mips msp430 pdp11 pic riscv stm8 thumb xtensa z8

ifeq ($(filter all-targets list-targets test test-isa test-coverage install-all uninstall distclean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(MACH)/machdef.h),)
$(error Unknown target '$(MACH)'. Valid targets: $(TARGETS))
endif
endif

BUILDDIR  := build/$(MACH)
INCL      := -I$(BUILDDIR) -I. -I./$(MACH)
CFLAGS    := $(INCL) $(COPTIONS) -DYYDEBUG=1 -Dmach_$(MACH) -DMACH=$(MACH)
ifeq ($(WERROR),1)
CFLAGS    += -Werror
endif
YFLAGS    := -d -l
LDFLAGS   := $(LDOPTIONS)

HDRS      := \
	as.h \
	elf.h \
	emitter.h \
	error.h \
	obj.h \
	version.h

CORE_SRC  := \
	elf.c \
	emitter.c \
	error.c \
	keywords.c \
	macro.c \
	main.c \
	misc.c \
	obj.c \
	out.c \
	pseudo.c \
	reloc.c \
	scanner.c \
	symtab.c

CORE_OBJ  := $(addprefix $(BUILDDIR)/,$(CORE_SRC:.c=.o))
MACH_OBJ  := $(BUILDDIR)/mach.o
OBJS      := $(BUILDDIR)/parser.o $(CORE_OBJ) $(MACH_OBJ)

.PHONY: all all-targets list-targets test test-isa test-coverage install install-all uninstall clean distclean

all: pasm-$(MACH)

all-targets:
	@for m in $(TARGETS); do \
		echo "=== Building $$m ==="; \
		$(MAKE) --no-print-directory MACH=$$m || exit 1; \
	done

list-targets:
	@echo $(TARGETS)

test:
	@sh tests/smoke.sh
	@python3 tests/run_isa.py

test-isa:
	@python3 tests/run_isa.py

test-coverage:
	@python3 tests/run_isa.py --coverage

$(BUILDDIR):
	mkdir -p $(BUILDDIR)

pasm-$(MACH): $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILDDIR)/parser.y: grammar.y $(MACH)/tokens.inc $(MACH)/grammar.inc $(MACH)/machdef.h as.h $(MACH)/mach.h | $(BUILDDIR)
	$(CC) -E -x c -P -I./$(MACH) grammar.y > $@

$(BUILDDIR)/parser.c: $(BUILDDIR)/parser.y
	cd $(BUILDDIR) && $(YACC) $(YFLAGS) parser.y && mv y.tab.c parser.c

$(BUILDDIR)/y.tab.h: $(BUILDDIR)/parser.c

$(BUILDDIR)/parser.o: $(BUILDDIR)/parser.c $(BUILDDIR)/y.tab.h $(HDRS) $(MACH)/machdef.h $(MACH)/mach.h
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILDDIR)/keywords.o: keywords.c $(MACH)/keywords.inc $(BUILDDIR)/y.tab.h $(HDRS) $(MACH)/machdef.h $(MACH)/mach.h
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILDDIR)/%.o: %.c $(BUILDDIR)/y.tab.h $(HDRS) $(MACH)/machdef.h $(MACH)/mach.h
	$(CC) $(CFLAGS) -Wconversion -c $< -o $@

$(MACH_OBJ): $(MACH)/mach.c $(BUILDDIR)/y.tab.h $(HDRS) $(MACH)/machdef.h $(MACH)/mach.h
	$(CC) $(CFLAGS) -Wconversion -c $< -o $@

install: pasm-$(MACH)
	$(INSTALL) -d $(DESTDIR)$(BINDIR) $(DESTDIR)$(MANDIR)
	$(INSTALL) -m 755 pasm-$(MACH) $(DESTDIR)$(BINDIR)/pasm-$(MACH)
	$(INSTALL) -m 644 pasm.1 $(DESTDIR)$(MANDIR)/pasm.1

install-all: all-targets
	$(INSTALL) -d $(DESTDIR)$(BINDIR) $(DESTDIR)$(MANDIR)
	@for m in $(TARGETS); do \
		$(INSTALL) -m 755 pasm-$$m $(DESTDIR)$(BINDIR)/pasm-$$m || exit 1; \
	done
	$(INSTALL) -m 644 pasm.1 $(DESTDIR)$(MANDIR)/pasm.1

uninstall:
	@for m in $(TARGETS); do \
		rm -f $(DESTDIR)$(BINDIR)/pasm-$$m; \
	done
	rm -f $(DESTDIR)$(MANDIR)/pasm.1

clean:
	rm -rf $(BUILDDIR) pasm-$(MACH)

distclean:
	rm -rf build pasm pasm-* parser.[ocy] y.tab.h
