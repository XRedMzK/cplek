#!/bin/sh
# Run text library tests and demo checks using only a standalone seed.
# Requirements: Linux x86-64 and a POSIX shell. No C compiler or Python is used.
set -eu

dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=$(CDPATH= cd -- "$dir/../.." && pwd)
seed=${SEED:-"$root/build/plekc-native"}
seed=$(readlink -f "$seed")

work=$(mktemp -d "${TMPDIR:-/tmp}/cplek-text-test.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT

cat "$dir/text.plek" "$dir/test.plek" > "$work/test.plek"
(cd "$work" && PATH=/nonexistent "$seed" < test.plek > test-bin)
chmod 700 "$work/test-bin"
out=$(cd "$work" && env PATH=/nonexistent ./test-bin)
case "$out" in
    "text tests OK, checks: "*) ;;
    *) echo "unexpected test output: $out" >&2; exit 1 ;;
esac
echo "$out"

cat "$dir/text.plek" "$dir/demo.plek" > "$work/demo.plek"
(cd "$work" && PATH=/nonexistent "$seed" < demo.plek > demo)
chmod 700 "$work/demo"

got=$(printf '  hello \n' | env PATH=/nonexistent "$work/demo")
want=$(printf '5\n202068656c6c6f200a\nICBoZWxsbyAK')
if [ "$got" != "$want" ]; then
    echo "demo hello mismatch:" >&2
    printf '%s\n' "$got" >&2
    exit 1
fi

got=$(printf '\360\237\214\261' | env PATH=/nonexistent "$work/demo")
want=$(printf '1\nf09f8cb1\n8J+MsQ==')
if [ "$got" != "$want" ]; then
    echo "demo unicode mismatch:" >&2
    printf '%s\n' "$got" >&2
    exit 1
fi

if printf '\377' | env PATH=/nonexistent "$work/demo" > "$work/bad.out" 2> "$work/bad.err"; then
    echo "demo accepted invalid UTF-8" >&2
    exit 1
fi
if [ -s "$work/bad.out" ] || [ "$(cat "$work/bad.err")" != "invalid UTF-8" ]; then
    echo "unexpected invalid UTF-8 diagnostics" >&2
    exit 1
fi

echo "text demo checks OK (seed: $seed)"
