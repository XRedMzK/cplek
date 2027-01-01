# Native Linux x86-64 seed

The bundled `linux-x86_64` is a native compiler built from [7b877c9](https://github.com/XRedMzK/cplek/tree/7b877c96380406b6b381960a95505f07bbce432a) after [#133](https://github.com/XRedMzK/cplek/pull/133). This revision doubles the source and token budgets and supports the bitwise operations used in floating-point conversion. It retains the v0.14.0 version string. Identify the binary by its [digest](SHA256SUMS).

## Reproduce the upgrade

Start from a checkout containing the source revision. Its [previous seed](https://github.com/XRedMzK/cplek/blob/7b877c96380406b6b381960a95505f07bbce432a/bootstrap/seed/README.md) was built from 5d48cb2. Verify the starting compiler independently before executing it.

```sh
set -eu
rev=7b877c96380406b6b381960a95505f07bbce432a
mkdir -p build/seed15
git show "$rev":bootstrap/seed/linux-x86_64 > build/seed15/previous
git show "$rev":bootstrap/plekc.plek > build/seed15/source.plek
printf '%s  %s\n' 82a5cf1facde4fd398862f42d7ad1ed7204eb95098c0b45f21aae65dc6827380 build/seed15/previous | sha256sum -c -
chmod +x build/seed15/previous
PATH=/nonexistent build/seed15/previous < build/seed15/source.plek > build/seed15/stage0
chmod +x build/seed15/stage0
PATH=/nonexistent build/seed15/stage0 < build/seed15/source.plek > build/seed15/rebuilt
printf '%s  %s\n' 9976b2bca041ff904e0416417cb69e09975eec4a72f8df07031833012abb6508 build/seed15/rebuilt | sha256sum -c -
cmp bootstrap/seed/linux-x86_64 build/seed15/rebuilt
sha256sum -c bootstrap/seed/SHA256SUMS
```

For a second starting point, extract `plekc` from the verified [v0.14.0 release](https://github.com/XRedMzK/cplek/releases/tag/v0.14.0). Its compiler digest is `d099a8e0cd1dcd1313520bb8701ca6e16528f2c42cec993021af18858bf13c3e`. Use that executable in place of `build/seed15/previous` for the first compilation. Both routes converge on the same bundled seed.

An identical rebuild demonstrates reproducibility with the chosen starting compiler. For every upgrade, record its source revision and previous verified seed, reproduce the binary, pin its digest and run the complete suite.
