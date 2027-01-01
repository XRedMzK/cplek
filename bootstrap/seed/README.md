# Native Linux x86-64 seed

The bundled `linux-x86_64` is the fixed point of [revision aead9ea](https://github.com/XRedMzK/cplek/tree/aead9ea910decc47b827e0fc359054f1dc92b2f8). It implements the argument and string operations used by today's compiler. Make checks [its SHA-256 digest](SHA256SUMS) before each offline build.

## Reproduce the upgrade

The previous seed in that revision is the native `plekc-native` executable from [v0.5.0](https://github.com/XRedMzK/cplek/releases/tag/v0.5.0). To check the starting point independently, verify the release archive against its published SHA256SUMS and compare the extracted executable with `build/previous-seed` before using it. Its SHA-256 is `db21e956e56f67f3e93246c8c4b20fca20b15c8047d5387c7ba2a5d125af11fe`.

From a checkout containing that Git revision, build the compiler twice. The first build introduces the new emitter and the second uses it.

```sh
set -eu
rev=aead9ea910decc47b827e0fc359054f1dc92b2f8
mkdir -p build
git show "$rev":bootstrap/seed/linux-x86_64 > build/previous-seed
git show "$rev":bootstrap/plekc.plek > build/seed-source.plek
chmod +x build/previous-seed
PATH=/nonexistent build/previous-seed < build/seed-source.plek > build/seed-stage0
chmod +x build/seed-stage0
PATH=/nonexistent build/seed-stage0 < build/seed-source.plek > build/seed-rebuilt
cmp bootstrap/seed/linux-x86_64 build/seed-rebuilt
```

A matching rebuild establishes reproducibility with that starting binary. Trust in the first compiler comes from the independently obtained release or the seed you choose with `make SEED=/path/to/trusted/compiler`. For each upgrade, record its source revision and previous verified seed, reproduce the new binary, record the digest and run the complete suite.
