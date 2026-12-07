# sbom-governance-demo-build

A deliberately small build environment for trying
[sbom-meta-governance](https://github.com/teddynyambe/sbom-meta-governance).

`uthp-hello` is a few lines of C, built with `make`. It hands a one-line script to **bash**,
so bash is a real runtime dependency, and bash is built somewhere else: at the site that runs
the Yocto build. This project's knowledge graph therefore has to obtain bash's SBOM from that
site by federated query.

```
uthp-hello 1.0.0  ──depends on──►  bash 5.2.x  ──►  base-files, libc6, libtinfo5, ...
(built here)                        (SBOM received from the build server, signature verified)
```

## Build

```bash
make                 # build/uthp-hello
./build/uthp-hello   # uthp-hello 1.0.0 running under bash ...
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
smg changes          # uthp-hello 1.0.0 -> 1.1.0

make install
smg drift            # none

echo 1.2.0 > VERSION && make
smg drift            # built 1.2.0, installed 1.1.0
```

When bash is rebuilt at a new version on the producer site, `smg changes` here shows
`bash 5.2.21 -> 5.2.37` under `peer/<site>/bash` within the refresh interval.

## Licence

MIT. See [LICENSE](LICENSE).
