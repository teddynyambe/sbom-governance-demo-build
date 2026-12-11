# sbom-governance-demo-build

A deliberately small build environment for trying
[sbom-meta-governance](https://github.com/teddynyambe/sbom-meta-governance).

`yocto-hello` is a few lines of C, built with `make`. It hands a one-line script to **bash**,
so bash is a real runtime dependency, and bash is built somewhere else: at the site that runs
the Yocto build. This project's knowledge graph therefore has to obtain bash's SBOM from that
site by federated query.

```
yocto-hello 1.0.0  ──depends on──►  bash 5.2.x  ──►  base-files, libc6, libtinfo5, ...
(built here)                        (SBOM received from the build server, signature verified)
```

## Build

```bash
make                 # build/yocto-hello
./build/yocto-hello   # yocto-hello 1.0.0 running under bash ...
make install         # installs to ~/.local (the "operating environment")
make uninstall
make clean
```

## Watch it with smg

`sbom-manifest.yaml` describes the project to the daemon: its name, where its version lives,
what `make` produces, where `make install` puts it, and the dependency on bash.

```yaml
dependencies:
  - name: bash
    from: daily-server     # the name of a peer added with `smg peer add`
```

Change `from:` to the name of your own producer site.

```bash
smg init --site laptop --adapter manifest --manifest $PWD/sbom-manifest.yaml
smg service install
smg status
smg ui
```

The full two-site walk-through is in the
[installation guide](https://github.com/teddynyambe/sbom-meta-governance/blob/main/docs/INSTALL.md).

## Things to try

```bash
echo 1.1.0 > VERSION && make
smg changes          # yocto-hello 1.0.0 -> 1.1.0

make install
smg drift            # none

echo 1.2.0 > VERSION && make
smg drift            # built 1.2.0, installed 1.1.0
```

When bash is rebuilt at a new version on the producer site, this project keeps depending on
the version it uses. Within the refresh interval `smg changes` shows the new version as an
offer, with any vulnerability the producer's build reported for it:

```
offer/<site>/bash    <site> now builds bash 5.1; in use here: 5.2.21 (not adopted). Reported: CVE-2022-3715 (high 7.8)
```

```bash
smg offers                                   # what is waiting for a decision
smg adopt bash                               # depend on the offered version
smg decline bash --reason "CVE-2022-3715"    # stay on the version in use
```

## Licence

MIT. See [LICENSE](LICENSE).

## A second example: C and Python in one build environment

[c-python/](c-python/) is one product made by two build systems:

- `libfastsum`, a C library (compiled by `cc` into `build/libfastsum.so`);
- `pysum`, a Python tool that calls the library through `ctypes` and uses one Python package
  (`tabulate`, pinned in `requirements.txt`). Its installed launcher is a bash script, so it
  also depends on bash, which comes from another site.

```bash
cd c-python
make            # the library, the tool and a virtual environment with the Python package
make run        # pysum 0.1.0 calling libfastsum 1.0.0
make install    # under ~/.local: the operating environment
```

Each half has its own `sbom-manifest.yaml`. The daemon watches both, plus the requirements
file, as one build environment by chaining three adapters:

```bash
smg init --site kali --san kali.demo --name fastsum \
    --adapter manifest --manifest $PWD/libfastsum/sbom-manifest.yaml \
    --adapter manifest --manifest $PWD/pysum/sbom-manifest.yaml \
    --adapter python-requirements --param dir=$PWD/pysum
```

`pysum`'s manifest names its dependencies without versions; the chain links them to the
versions the other adapters report. The full walk-through, including answering federated
queries from another site, is in the backend's `docs/THIRD-SITE.md`.
