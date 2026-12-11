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
