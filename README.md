# sbom-governance-demo-build

Two small build environments for trying
[sbom-meta-governance](https://github.com/teddynyambe/sbom-meta-governance), taken from
heavy-vehicle software:

| Directory | Component | What it is | Built with |
|---|---|---|---|
| [ota-agent/](ota-agent/) | `ota-agent` | An over-the-air update agent: verifies a signed bundle, installs it into the inactive slot, runs bash hooks, rolls back if the health check fails | C (`cc`) |
| [telematics/](telematics/) | `libj1939dec` | A library that decodes SAE J1939 EEC1 messages (engine speed, torque) | C (`cc`) |
| [telematics/](telematics/) | `telematics-agent` | Reads EEC1 off a CAN bus with python-can and reports engine speed and torque, decoding through the C library | Python (zipapp + pip) |

Both are mock-ups: small enough to read in a few minutes, and neither is fit for a vehicle.
What they depend on is real: bash, openssl, python-can, and a platform image built with
Yocto at another site.

## How the three build environments depend on each other

Each box is one site with its own build environment and its own knowledge graph. An arrow
means "depends on", and every arrow that crosses a box is answered by a federated query for
a signed SBOM.

```mermaid
flowchart LR
  subgraph A["Platform supplier: Yocto build (site daily-server)"]
    bash["bash"]
    openssl["openssl"]
    py3can["python3-can"]
  end
  subgraph C["Telematics supplier: C + Python build (site kali-demo)"]
    agent["telematics-agent (Python)"]
    lib["libj1939dec (C)"]
    pycan["python-can (PyPI, pinned)"]
    agent --> lib
    agent --> pycan
  end
  subgraph B["Fleet integrator: C build (site mac)"]
    ota["ota-agent (C)"]
  end
  agent -->|launcher script| bash
  agent -->|runtime on the vehicle| py3can
  ota -->|install hooks| bash
  ota -->|signature check| openssl
  ota -->|delivers| agent
  A -.->|planned: recipes put both into the image| ota
  A -.-> agent
```

| Site | Role | Builds | Gets from another site |
|---|---|---|---|
| `daily-server` | platform supplier | the vehicle computer's OS image (bash, openssl, python3-can, ...) | nothing yet |
| `kali-demo` | telematics supplier | `libj1939dec`, `telematics-agent` | `bash`, `python3-can` from `daily-server` |
| `mac` | fleet integrator | `ota-agent` | `bash`, `openssl` from `daily-server`; `telematics-agent` from `kali-demo` |

The dashed arrows are the intended next step and are not built: Yocto recipes at the platform
supplier that put `ota-agent` and `telematics-agent` into the image. The platform supplier
would then also be a consumer, asking the other two sites for their SBOMs.

The site names are the ones written after `from:` in the manifests. Change them to the names
of your own peers.

## ota-agent

```bash
cd ota-agent
make                  # the agent, a throwaway signing key and a signed sample bundle
make run              # apply the bundle to a mock vehicle under build/vehicle
make run-tampered     # payload changed after signing: REFUSED
make run-unhealthy    # health check fails: ROLLED BACK, the active slot is kept
make install          # under ~/.local: the operating environment
```

```
bundle    telematics-agent 0.1.0
verified  manifest signature (openssl)
verified  payload digest 3743519415b7b3b0...
pre-install  bash 5.2.21(1)-release: preparing slot b for telematics-agent 0.1.0
installed telematics-agent 0.1.0 into slot b
post-install bash 5.2.21(1)-release: telematics-agent 0.1.0 in slot b is healthy
ACTIVE    slot b (telematics-agent 0.1.0)
```

What is real and what is mocked:

- **Real:** the signature and digest checks (`openssl`), the hooks (`bash`,
  [hooks/](ota-agent/hooks/)), the two slots and the rollback.
- **Mocked:** the vehicle is a directory, the bundle is read from disk and not pulled from an
  update server, the payload is the telematics agent's source files and not a release from
  the telematics supplier, and the signing key is made by `make` and kept beside the build.

The agent starts programs with an argument list and never passes anything from a bundle to a
shell. The hooks belong to the agent, not to the bundle.

Watch it with smg:

```bash
smg init --site mac --adapter manifest --manifest $PWD/sbom-manifest.yaml
smg service install
smg show ota-agent        # depends on bash, openssl, telematics-agent
```

## telematics

```bash
cd telematics
make                  # the C library, the Python agent and a virtual environment with python-can
make run              # decode the recorded bus log in samples/eec1.log
make install          # under ~/.local: the operating environment
```

```
telematics-agent 0.1.0, libj1939dec 1.0.0, python-can 4.2.2
source          samples/eec1.log
frames read     733
EEC1 messages   601
engine speed    min 642.0  mean 1220.2  max 1804.5 rpm
last torque     40 % (driver demand 45 %)
```

`samples/eec1.log` is a generated recording in `candump` format: twelve seconds of an engine
idling, accelerating and settling, with EEC1 (PGN 61444) every 20 ms among other messages.
`--follow` prints every EEC1 message.

On Linux the same log can be played onto a virtual CAN bus and read off it live:

```bash
sudo apt install can-utils
make vcan             # creates vcan0 (needs sudo)
make live             # canplayer sends the log to vcan0; the agent reads the bus
```

`python-can` is pinned in `requirements.txt` to 4.2.2, the version the platform image ships
as `python3-can`. The agent's manifest names both: the pin it is developed against, and the
image's package it will run on, whose SBOM comes from the platform supplier. That release of
python-can imports `pkg_resources`, so `setuptools` is pinned beside it.

Watch it with smg. Each half has its own `sbom-manifest.yaml`; three chained adapters report
them, plus the requirements file, as one build environment:

```bash
smg init --site kali-demo --san kali-demo.example.org --name telematics \
    --adapter manifest --manifest $PWD/libj1939dec/sbom-manifest.yaml \
    --adapter manifest --manifest $PWD/telematics-agent/sbom-manifest.yaml \
    --adapter python-requirements --param dir=$PWD/telematics-agent
smg service install
smg show telematics-agent     # depends on bash, libj1939dec, python-can, python3-can, setuptools
```

The manifest names `libj1939dec` and `python-can` without versions; the chain links them to
the versions the other adapters report.

## Things to try

```bash
# a local change, and drift between what is built and what is installed
cd telematics
echo 1.1.0 > libj1939dec/VERSION && make
smg changes          # libj1939dec 1.0.0 -> 1.1.0
smg drift            # built 1.1.0, installed 1.0.0
make install         # drift gone
```

When the platform supplier rebuilds bash at another version, neither site's dependency
changes. The new version appears as an offer, with any vulnerability the supplier's build
reported for it, and a person decides:

```
offer/daily-server/bash    daily-server now builds bash 5.1; in use here: 5.2.21 (not adopted). Reported: CVE-2022-3715 (high 7.8)
```

```bash
smg offers
smg adopt bash
smg decline bash --reason "CVE-2022-3715: this bash would run our update hooks"
```

The full walk-throughs are in the backend's
[INSTALL.md](https://github.com/teddynyambe/sbom-meta-governance/blob/main/docs/INSTALL.md),
[THIRD-SITE.md](https://github.com/teddynyambe/sbom-meta-governance/blob/main/docs/THIRD-SITE.md)
and [DEMO.md](https://github.com/teddynyambe/sbom-meta-governance/blob/main/docs/DEMO.md).

## Licence

MIT. See [LICENSE](LICENSE).
