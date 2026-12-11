# One build environment, two build systems: C (cc) and Python (zipapp + pip).
#
# make            build/libfastsum.so, build/pysum.pyz and a virtual environment with the Python packages
# make run        run the built tool
# make install    install under $(PREFIX) (default ~/.local): this is the "operating environment"
# make uninstall  remove it again
# make clean      remove the build output
LIB_VERSION := $(shell cat libfastsum/VERSION)
PY_VERSION  := $(shell cat pysum/VERSION)
PREFIX ?= $(HOME)/.local
CC     ?= cc
PYTHON ?= python3

all: build/libfastsum.so build/pysum.pyz build/venv

build/libfastsum.so: libfastsum/src/fastsum.c libfastsum/src/fastsum.h libfastsum/VERSION
	mkdir -p build
	$(CC) -O2 -Wall -fPIC -shared -DVERSION='"$(LIB_VERSION)"' -o $@ libfastsum/src/fastsum.c

build/pysum.pyz: pysum/pysum.py pysum/VERSION
	mkdir -p build/pysum-src
	sed 's/@VERSION@/$(PY_VERSION)/' pysum/pysum.py > build/pysum-src/__main__.py
	$(PYTHON) -m zipapp build/pysum-src -o $@

build/venv: pysum/requirements.txt
	$(PYTHON) -m venv build/venv
	build/venv/bin/pip install -q -r pysum/requirements.txt
	touch build/venv

run: all
	FASTSUM_LIB=build/libfastsum.so build/venv/bin/python build/pysum.pyz 1 2 3.5

install: all
	install -d $(PREFIX)/bin $(PREFIX)/lib $(PREFIX)/share/pysum $(PREFIX)/share/libfastsum
	install -m 644 build/libfastsum.so $(PREFIX)/lib/libfastsum.so
	cp libfastsum/VERSION $(PREFIX)/share/libfastsum/VERSION
	rm -rf $(PREFIX)/share/pysum/venv
	$(PYTHON) -m venv $(PREFIX)/share/pysum/venv
	$(PREFIX)/share/pysum/venv/bin/pip install -q -r pysum/requirements.txt
	install -m 644 build/pysum.pyz $(PREFIX)/share/pysum/pysum.pyz
	cp pysum/VERSION $(PREFIX)/share/pysum/VERSION
	printf '#!/usr/bin/env bash\nFASTSUM_LIB="$(PREFIX)/lib/libfastsum.so" exec "$(PREFIX)/share/pysum/venv/bin/python" "$(PREFIX)/share/pysum/pysum.pyz" "$$@"\n' > $(PREFIX)/bin/pysum
	chmod 755 $(PREFIX)/bin/pysum

uninstall:
	rm -f $(PREFIX)/bin/pysum $(PREFIX)/lib/libfastsum.so
	rm -rf $(PREFIX)/share/pysum $(PREFIX)/share/libfastsum

clean:
	rm -rf build

.PHONY: all run install uninstall clean
