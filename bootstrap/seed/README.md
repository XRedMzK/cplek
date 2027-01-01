# Native Linux x86-64 seed

The bundled `linux-x86_64` matches the compiler in [v0.8.0](https://github.com/XRedMzK/cplek/releases/tag/v0.8.0) at [969208f](https://github.com/XRedMzK/cplek/tree/969208f474940f026771f8e405e2a25b142b642f). It supports passing and returning records by value. The current compiler uses this to carry both words of a checked integer through constant evaluation. Make checks [the digest](SHA256SUMS) before each offline build.

## Reproduce the upgrade

That revision pins [aead9ea](https://github.com/XRedMzK/cplek/tree/aead9ea910decc47b827e0fc359054f1dc92b2f8) as its starting point. Its [upgrade guide](https://github.com/XRedMzK/cplek/blob/v0.8.0/bootstrap/seed/README.md) traces the chain back to v0.5.0. The expected digest of `build/previous-seed` is `3752f95a736e3d1bed11c5b92455f75f592f9e0cd894bc08b7950ef72274ba73`. Compare the rebuilt binary below with `plekc` from the separately verified v0.8.0 archive.

From a checkout containing that Git revision, build the compiler twice. The first build introduces the new emitter and the second uses it.

```sh
set -eu
rev=969208f474940f026771f8e405e2a25b142b642f
mkdir -p build
git show "$rev":bootstrap/seed/linux-x86_64 > build/previous-seed
git show "$rev":bootstrap/plekc.plek > build/seed-source.plek
printf '%s  %s\n' 3752f95a736e3d1bed11c5b92455f75f592f9e0cd894bc08b7950ef72274ba73 build/previous-seed | sha256sum -c -
chmod +x build/previous-seed
PATH=/nonexistent build/previous-seed < build/seed-source.plek > build/seed-stage0
chmod +x build/seed-stage0
PATH=/nonexistent build/seed-stage0 < build/seed-source.plek > build/seed-rebuilt
cmp bootstrap/seed/linux-x86_64 build/seed-rebuilt
sha256sum -c bootstrap/seed/SHA256SUMS
```

A matching rebuild establishes reproducibility with that starting binary. Trust in the first compiler comes from the independently obtained release or the seed you choose with `make SEED=/path/to/trusted/compiler`. For each upgrade, record its source revision and previous verified seed, reproduce the new binary, record the digest and run the complete suite.
