# Native Linux x86-64 seed

The bundled `linux-x86_64` is a native compiler built from [5d48cb2](https://github.com/XRedMzK/cplek/tree/5d48cb254286adf571ae3fe4cf1db4b546ecf360) after [#108](https://github.com/XRedMzK/cplek/pull/108). This intermediate revision supports [fixed arrays sized by their byte stride](../../docs/bootstrap.md). The next revision needs that feature to hold 4 MiB of output in one `u8` array. The seed retains its predecessor's version string. Identify it by the [SHA-256 digest](SHA256SUMS).

## Reproduce the upgrade

Start from a checkout containing the source revision. Its previous seed is the compiler from the [v0.8.0 release](https://github.com/XRedMzK/cplek/releases/tag/v0.8.0). The [previous guide](https://github.com/XRedMzK/cplek/blob/5d48cb254286adf571ae3fe4cf1db4b546ecf360/bootstrap/seed/README.md) traces its source. Verify the starting compiler independently before executing it.

```sh
set -eu
rev=5d48cb254286adf571ae3fe4cf1db4b546ecf360
mkdir -p build/seed11
git show "$rev":bootstrap/seed/linux-x86_64 > build/seed11/previous
git show "$rev":bootstrap/plekc.plek > build/seed11/source.plek
printf '%s  %s\n' c712620064e9cfd7e9a6fca276d8a0bf4d2cf2d6c1ca47c73faffed2d0316c67 build/seed11/previous | sha256sum -c -
chmod +x build/seed11/previous
PATH=/nonexistent build/seed11/previous < build/seed11/source.plek > build/seed11/stage0
chmod +x build/seed11/stage0
PATH=/nonexistent build/seed11/stage0 < build/seed11/source.plek > build/seed11/rebuilt
printf '%s  %s\n' 82a5cf1facde4fd398862f42d7ad1ed7204eb95098c0b45f21aae65dc6827380 build/seed11/rebuilt | sha256sum -c -
cmp bootstrap/seed/linux-x86_64 build/seed11/rebuilt
sha256sum -c bootstrap/seed/SHA256SUMS
```

For a second starting point, extract `plekc` from the verified [v0.10.0 release](https://github.com/XRedMzK/cplek/releases/tag/v0.10.0). Its digest is `c6bcbd6fc6aaabe4d742f497efbfdb2662c5826861153861f6bff7cd1462a40c`. Use that executable in place of `build/seed11/previous` for the first compilation. Both routes converge on the same bundled seed. Use that intermediate compiler to build current sources.

An identical rebuild demonstrates reproducibility with the chosen starting compiler. For every upgrade, record its source revision and previous verified seed, reproduce the binary, pin its digest and run the complete suite.
