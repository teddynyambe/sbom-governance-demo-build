# make            build build/uthp-hello
# make install    install it under $(PREFIX) (default ~/.local): this is the "operating environment"
# make uninstall  remove it again
# make clean      remove the build output
VERSION := $(shell cat VERSION)
PREFIX  ?= $(HOME)/.local
CC      ?= cc

build/uthp-hello: src/main.c VERSION
	mkdir -p build
	$(CC) -O2 -Wall -DVERSION='"$(VERSION)"' -o $@ src/main.c

install: build/uthp-hello
	install -d $(PREFIX)/bin $(PREFIX)/share/uthp-hello
	install -m 755 build/uthp-hello $(PREFIX)/bin/uthp-hello
	cp VERSION $(PREFIX)/share/uthp-hello/VERSION

uninstall:
	rm -f $(PREFIX)/bin/uthp-hello
	rm -rf $(PREFIX)/share/uthp-hello

clean:
	rm -rf build

.PHONY: install uninstall clean
