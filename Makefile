# make            build build/yocto-hello
# make install    install it under $(PREFIX) (default ~/.local): this is the "operating environment"
# make uninstall  remove it again
# make clean      remove the build output
VERSION := $(shell cat VERSION)
PREFIX  ?= $(HOME)/.local
CC      ?= cc

build/yocto-hello: src/main.c VERSION
	mkdir -p build
	$(CC) -O2 -Wall -DVERSION='"$(VERSION)"' -o $@ src/main.c

install: build/yocto-hello
	install -d $(PREFIX)/bin $(PREFIX)/share/yocto-hello
	install -m 755 build/yocto-hello $(PREFIX)/bin/yocto-hello
	cp VERSION $(PREFIX)/share/yocto-hello/VERSION

uninstall:
	rm -f $(PREFIX)/bin/yocto-hello
	rm -rf $(PREFIX)/share/yocto-hello

clean:
	rm -rf build

.PHONY: install uninstall clean
