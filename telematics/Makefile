# One build environment, two build systems: C (cc) and Python (zipapp + pip).
#
# make            build/libj1939dec.so, build/telematics-agent.pyz and a virtual environment with python-can
# make run        decode the recorded bus log in samples/
# make vcan       create the virtual CAN interface vcan0 (Linux, needs sudo)
# make live       replay the recorded log onto vcan0 and read it off the bus (Linux, needs can-utils)
# make install    install under $(PREFIX) (default ~/.local): this is the "operating environment"
# make uninstall  remove it again
# make clean      remove the build output
LIB_VERSION := $(shell cat libj1939dec/VERSION)
PY_VERSION  := $(shell cat telematics-agent/VERSION)
PREFIX ?= $(HOME)/.local
CC     ?= cc
PYTHON ?= python3
AGENT   = J1939DEC_LIB=build/libj1939dec.so build/venv/bin/python build/telematics-agent.pyz

all: build/libj1939dec.so build/telematics-agent.pyz build/venv

build/libj1939dec.so: libj1939dec/src/j1939dec.c libj1939dec/src/j1939dec.h libj1939dec/VERSION
	mkdir -p build
	$(CC) -O2 -Wall -fPIC -shared -DVERSION='"$(LIB_VERSION)"' -o $@ libj1939dec/src/j1939dec.c

build/telematics-agent.pyz: telematics-agent/agent.py telematics-agent/VERSION
	mkdir -p build/agent-src
	sed 's/@VERSION@/$(PY_VERSION)/' telematics-agent/agent.py > build/agent-src/__main__.py
	$(PYTHON) -m zipapp build/agent-src -o $@

build/venv: telematics-agent/requirements.txt
	$(PYTHON) -m venv build/venv
	build/venv/bin/pip install -q -r telematics-agent/requirements.txt
	touch build/venv

run: all
	$(AGENT) --log samples/eec1.log

vcan:
	sudo modprobe vcan
	ip link show vcan0 >/dev/null 2>&1 || sudo ip link add dev vcan0 type vcan
	sudo ip link set up vcan0

live: all
	@command -v canplayer >/dev/null || { echo "canplayer not found: sudo apt install can-utils"; exit 1; }
	@ip link show vcan0 >/dev/null 2>&1 || { echo "vcan0 not found: make vcan"; exit 1; }
	(sleep 1; canplayer -I samples/eec1.log) &
	$(AGENT) --channel vcan0 --seconds 8

install: all
	install -d $(PREFIX)/bin $(PREFIX)/lib $(PREFIX)/share/telematics-agent $(PREFIX)/share/libj1939dec
	install -m 644 build/libj1939dec.so $(PREFIX)/lib/libj1939dec.so
	cp libj1939dec/VERSION $(PREFIX)/share/libj1939dec/VERSION
	rm -rf $(PREFIX)/share/telematics-agent/venv
	$(PYTHON) -m venv $(PREFIX)/share/telematics-agent/venv
	$(PREFIX)/share/telematics-agent/venv/bin/pip install -q -r telematics-agent/requirements.txt
	install -m 644 build/telematics-agent.pyz $(PREFIX)/share/telematics-agent/telematics-agent.pyz
	cp telematics-agent/VERSION $(PREFIX)/share/telematics-agent/VERSION
	printf '#!/usr/bin/env bash\nJ1939DEC_LIB="$(PREFIX)/lib/libj1939dec.so" exec "$(PREFIX)/share/telematics-agent/venv/bin/python" "$(PREFIX)/share/telematics-agent/telematics-agent.pyz" "$$@"\n' > $(PREFIX)/bin/telematics-agent
	chmod 755 $(PREFIX)/bin/telematics-agent

uninstall:
	rm -f $(PREFIX)/bin/telematics-agent $(PREFIX)/lib/libj1939dec.so
	rm -rf $(PREFIX)/share/telematics-agent $(PREFIX)/share/libj1939dec

clean:
	rm -rf build

.PHONY: all run vcan live install uninstall clean
