# Native Linux x86-64 seed

`linux-x86_64` is the 50,772-byte static `plekc-native` executable from [v0.5.0](https://github.com/XRedMzK/cplek/releases/tag/v0.5.0). It reads C Plek from stdin and writes a Linux executable to stdout. Make verifies [its SHA-256 digest](SHA256SUMS) before running it. This keeps a checkout buildable offline.

To compare the seed against a trusted copy, verify the release archive with its published SHA256SUMS and compare the extracted `plekc-native` with this file. To reproduce the binary from its [C Plek source](https://github.com/XRedMzK/cplek/blob/v0.5.0/bootstrap/plekc.plek), use a checkout with the release tag.

```sh
set -e
mkdir -p build
git show v0.5.0:bootstrap/plekc.plek > build/seed-source.plek
PATH=/nonexistent bootstrap/seed/linux-x86_64 < build/seed-source.plek > build/seed-rebuilt
cmp bootstrap/seed/linux-x86_64 build/seed-rebuilt
```

A matching rebuild establishes reproducibility with that starting binary. Trust in the first compiler still comes from the independently obtained release or the seed you choose with `make SEED=/path/to/trusted/compiler`. For an upgrade, identify the exact source revision and previous verified seed, reproduce the new binary, record the digest and run the complete suite before introducing syntax that needs the new seed.
