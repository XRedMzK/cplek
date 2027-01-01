#!/bin/sh
# Test bounded collections and their contracts with a standalone seed.
# Requires Linux x86-64 and POSIX shell; no C compiler or Python is used.
set -eu

dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=$(CDPATH= cd -- "$dir/../.." && pwd)
seed=${SEED:-"$root/build/plekc-native"}
seed=$(readlink -f "$seed")

work=$(mktemp -d "${TMPDIR:-/tmp}/cplek-col-test.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT

cat "$dir/collections.plek" "$dir/test.plek" > "$work/test.plek"
(cd "$work" && PATH=/nonexistent "$seed" < test.plek > test-bin)
chmod 700 "$work/test-bin"
out=$(cd "$work" && env PATH=/nonexistent ./test-bin)
if [ "$out" != "22061" ]; then
    echo "unexpected collection test result: $out" >&2
    exit 1
fi
echo "collections tests OK ($out assertions)"

cat "$dir/collections.plek" "$dir/demo.plek" > "$work/demo.plek"
(cd "$work" && PATH=/nonexistent "$seed" < demo.plek > demo)
chmod 700 "$work/demo"
got=$(printf '5 2 5\n9\t2 2 -3 -2147483648 5' | env PATH=/nonexistent "$work/demo")
want=$(printf -- '-2147483648 1\n-3 1\n2 3\n5 3\n9 1')
if [ "$got" != "$want" ]; then
    echo "demo mismatch:" >&2
    printf '%s\n' "$got" >&2
    exit 1
fi
echo "collections demo checks OK"

# Precondition violations must fail with status 1 and E0401 on stderr.
check_fail() {
    name=$1
    body=$2
    code=$3
    {
        cat "$dir/collections.plek"
        printf 'fn main() {\n%s\n}\n' "$body"
    } > "$work/neg.plek"
    (cd "$work" && PATH=/nonexistent "$seed" < neg.plek > neg-bin)
    chmod 700 "$work/neg-bin"
    if (cd "$work" && env PATH=/nonexistent ./neg-bin </dev/null > neg.out 2> neg.err); then
        echo "$name: expected failure, got exit 0" >&2
        exit 1
    fi
    if [ -s "$work/neg.out" ] || ! grep -q "$code" "$work/neg.err"; then
        echo "$name: expected $code on stderr" >&2
        cat "$work/neg.err" >&2
        exit 1
    fi
}

check_fail "stack handle zero" 'if col_stack_push(0, 1) { print(1) }' E0401
check_fail "stack handle above pool" 'print(col_stack_pop(65))' E0401
check_fail "queue negative offset" 'print(col_queue_peek(1, -1))' E0401
check_fail "map invalid handle" 'print(col_map_get(0, 3))' E0401

# Mutated source with a broken postcondition must fail with E0402.
sed 's/    return col_st_top\[s\]/    return 2000/' "$dir/collections.plek" > "$work/mut.plek"
if cmp -s "$dir/collections.plek" "$work/mut.plek"; then
    echo "postcondition mutation did not apply" >&2
    exit 1
fi
{
    cat "$work/mut.plek"
    printf 'fn main() {\nlet s = col_stack_new()\nprint(col_stack_size(s))\n}\n'
} > "$work/mut-main.plek"
(cd "$work" && PATH=/nonexistent "$seed" < mut-main.plek > mut-bin)
chmod 700 "$work/mut-bin"
if (cd "$work" && env PATH=/nonexistent ./mut-bin > mut.out 2> mut.err); then
    echo "mutated postcondition unexpectedly succeeded" >&2
    exit 1
fi
if ! grep -q E0402 "$work/mut.err"; then
    echo "expected E0402 from mutated postcondition" >&2
    cat "$work/mut.err" >&2
    exit 1
fi
echo "collection contract checks OK (E0401 and E0402 verified)"
