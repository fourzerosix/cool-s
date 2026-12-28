# cool-s Makefile
#
#   make                 build ./cool-s
#   make install         install to PREFIX (default /usr/local)
#   make uninstall       remove it again
#   make check           quick smoke test, needs nothing but a compiler
#   make test            full test suite (pip install pytest pyte)
#   make fuzz            every effect at odd sizes under address/undefined sanitizers
#   make site            build the website into public/ (pandoc, pip install ziglang)
#   make media           re-render README images (pip install pillow)
#   make dist            source tarball
#   make bump V=X.Y.Z    change the version everywhere
#   make release-check   is this tree ready to be released?

CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
LDLIBS  := -lm
PREFIX  ?= /usr/local
BINDIR  := $(PREFIX)/bin
MANDIR  := $(PREFIX)/share/man/man6
PYTHON  ?= python3
VERSION := $(shell cat VERSION)

.PHONY: all install uninstall clean check test fuzz site media dist bump release-check

all: cool-s

cool-s: src/cool-s.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $< $(LDFLAGS) $(LDLIBS)

install: cool-s
	install -d "$(DESTDIR)$(BINDIR)" "$(DESTDIR)$(MANDIR)"
	install -m 755 cool-s "$(DESTDIR)$(BINDIR)/cool-s"
	install -m 644 man/cool-s.6 "$(DESTDIR)$(MANDIR)/cool-s.6"
	@echo "Installed to $(DESTDIR)$(BINDIR)/cool-s"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/cool-s" "$(DESTDIR)$(MANDIR)/cool-s.6" "$(DESTDIR)$(MANDIR)/cool-s.6.gz"

clean:
	rm -rf cool-s cool-s-*.tar.gz build dist public *.egg-info

check: cool-s
	@test "$$(./cool-s --version)" = "cool-s $(VERSION)" && echo "PASS: version"
	@test "$$(./cool-s -f --plain -s 2 | wc -l)" -eq 20 && echo "PASS: draws an S"
	@./cool-s --help > /dev/null && ./cool-s --list > /dev/null && echo "PASS: help and list"
	@! ./cool-s --nope 2> /dev/null && echo "PASS: rejects nonsense"

test:
	$(PYTHON) -m pytest -q

fuzz:
	$(CC) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -o fuzz.out tests/fuzz.c -lm
	./fuzz.out; s=$$?; rm -rf fuzz.out fuzz.out.dSYM; exit $$s

site:
	bash site/build.sh public

media:
	$(PYTHON) scripts/render_media.py

dist:
	git archive --format=tar.gz --prefix=cool-s-$(VERSION)/ -o cool-s-$(VERSION).tar.gz HEAD

bump:
	$(PYTHON) scripts/bump_version.py "$(V)"

release-check: check
	@git diff --quiet HEAD || { echo "FAIL: uncommitted changes"; exit 1; }
	@! git rev-parse -q --verify "refs/tags/v$(VERSION)" > /dev/null || { echo "FAIL: tag v$(VERSION) already exists, run make bump"; exit 1; }
	@$(PYTHON) scripts/bump_version.py --check
	@echo "Ready: gh release create v$(VERSION) --generate-notes"
