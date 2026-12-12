# make                build/ota-agent, a throwaway signing key and a signed sample update bundle
# make run            apply the sample bundle to a mock vehicle under build/vehicle
# make run-tampered   change the payload after signing: the agent refuses the bundle
# make run-unhealthy  make the health check fail: the agent keeps the active slot (rollback)
# make install        install under $(PREFIX) (default ~/.local): this is the "operating environment"
# make uninstall      remove it again
# make clean          remove the build output
VERSION := $(shell cat VERSION)
PREFIX  ?= $(HOME)/.local
CC      ?= cc
SHARE    = $(PREFIX)/share/ota-agent

# The sample bundle carries the telematics agent, which another site builds.
PAYLOAD_SRC     = ../telematics/telematics-agent
PAYLOAD_VERSION := $(shell cat $(PAYLOAD_SRC)/VERSION)
BUNDLE  = build/bundle
KEYS    = build/keys
AGENT   = OTA_HOOKS=hooks build/ota-agent
MOCK    = --root build/vehicle --key $(KEYS)/update-signing.pub

all: build/ota-agent $(BUNDLE)/manifest.sig

build/ota-agent: src/ota_agent.c VERSION
	mkdir -p build
	$(CC) -O2 -Wall -DVERSION='"$(VERSION)"' -DSHARE_DIR='"$(SHARE)"' -o $@ src/ota_agent.c

# A key pair for signing the sample bundle. It is made here, stays under build/ and is for
# the demonstration only. A real update key is kept offline, away from the build.
$(KEYS)/update-signing.key:
	mkdir -p $(KEYS)
	openssl ecparam -name prime256v1 -genkey -noout -out $@
	openssl ec -in $@ -pubout -out $(KEYS)/update-signing.pub 2>/dev/null

$(BUNDLE)/manifest.sig: $(KEYS)/update-signing.key $(PAYLOAD_SRC)/agent.py $(PAYLOAD_SRC)/VERSION
	rm -rf $(BUNDLE) && mkdir -p $(BUNDLE)
	tar -cf $(BUNDLE)/payload.tar -C $(PAYLOAD_SRC) agent.py requirements.txt VERSION
	printf 'component=telematics-agent\nversion=%s\npayload=payload.tar\nsha256=%s\n' \
	    "$(PAYLOAD_VERSION)" "$$(openssl dgst -sha256 -r $(BUNDLE)/payload.tar | cut -c1-64)" > $(BUNDLE)/manifest
	openssl dgst -sha256 -sign $(KEYS)/update-signing.key -out $@ $(BUNDLE)/manifest

run: all
	$(AGENT) apply $(BUNDLE) $(MOCK)
	$(AGENT) status $(MOCK)

run-tampered: all
	rm -rf build/tampered && cp -R $(BUNDLE) build/tampered
	echo "# added after signing" >> build/tampered/payload.tar
	-$(AGENT) apply build/tampered $(MOCK)

run-unhealthy: all
	-OTA_FAIL_HEALTHCHECK=1 $(AGENT) apply $(BUNDLE) $(MOCK)
	$(AGENT) status $(MOCK)

install: all
	install -d $(PREFIX)/bin $(SHARE)/hooks
	install -m 755 build/ota-agent $(PREFIX)/bin/ota-agent
	install -m 755 hooks/pre-install.sh hooks/post-install.sh $(SHARE)/hooks/
	install -m 644 $(KEYS)/update-signing.pub $(SHARE)/update-signing.pub
	cp VERSION $(SHARE)/VERSION

uninstall:
	rm -f $(PREFIX)/bin/ota-agent
	rm -rf $(SHARE)

clean:
	rm -rf build

.PHONY: all run run-tampered run-unhealthy install uninstall clean
