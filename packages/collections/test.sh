#!/bin/sh
# Compatibility entry point. The package checks live in tests/packages.plek.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
exec make -s -C "$root" test-packages CPLEK_PACKAGE=collections
