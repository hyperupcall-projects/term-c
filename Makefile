# Plain make build; see README.md for the package managers.
VERSION = 0.1.0

CC ?= cc
AR ?= ar
CFLAGS ?= -O2 -g
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
INCLUDEDIR ?= $(PREFIX)/include
LIBDIR ?= $(PREFIX)/lib
BUILD ?= build/make

SRC = $(wildcard src/*.c)
OBJ = $(SRC:src/%.c=$(BUILD)/%.o)
ALL_CFLAGS = -std=c99 -Wall -Wextra -Iinclude $(CPPFLAGS) $(CFLAGS)

all: $(BUILD)/libtermc.a $(BUILD)/strip-ansi

$(BUILD)/%.o: src/%.c $(wildcard src/*.h) include/termc.h
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) -fPIC -fvisibility=hidden -DTERMC_BUILDING -c $< -o $@

$(BUILD)/libtermc.a: $(OBJ)
	rm -f $@
	$(AR) rcs $@ $^

$(BUILD)/strip-ansi: cli/strip-ansi.c $(BUILD)/libtermc.a
	$(CC) $(ALL_CFLAGS) $^ $(LDFLAGS) -o $@

$(BUILD)/test_%: tests/test_%.c tests/cases.h $(BUILD)/libtermc.a
	$(CC) $(ALL_CFLAGS) $< $(BUILD)/libtermc.a $(LDFLAGS) -o $@

check: $(BUILD)/test_termc $(BUILD)/test_parity $(BUILD)/test_regex
	$(BUILD)/test_termc
	$(BUILD)/test_parity tests/parity/cases.txt
	$(BUILD)/test_regex tests/parity/cases.txt
	$(BUILD)/test_regex tests/parity/cases.txt C.UTF-8 || [ $$? -eq 77 ]

install: all
	mkdir -p $(DESTDIR)$(BINDIR) $(DESTDIR)$(INCLUDEDIR) $(DESTDIR)$(LIBDIR)/pkgconfig
	install -m 755 $(BUILD)/strip-ansi $(DESTDIR)$(BINDIR)/
	install -m 644 include/termc.h $(DESTDIR)$(INCLUDEDIR)/
	install -m 644 $(BUILD)/libtermc.a $(DESTDIR)$(LIBDIR)/
	sed -e 's|@prefix@|$(PREFIX)|' -e 's|@libdir@|$(LIBDIR)|' -e 's|@includedir@|$(INCLUDEDIR)|' \
	    -e 's|@version@|$(VERSION)|' -e 's|@cflags@||' termc.pc.in \
	    > $(DESTDIR)$(LIBDIR)/pkgconfig/termc.pc

clean:
	rm -rf $(BUILD)

.PHONY: all check install clean
