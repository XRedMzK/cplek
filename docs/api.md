# Reviewing a public API

Run the same compiler over the public source before and after a change. CI checks reviewed baselines for [text](../api/text.api), [decimal parsing](../api/decimal.api), [checked input](../api/input.api), [sorting](../api/sort.api), [vectors](../api/vector.api), [bfloat16](../api/bfloat16.api), [formatting](../api/format.api), [NUL-terminated UTF-8](../api/cstr.api), [byte I/O](../api/io.api), [scalar encoding](../api/encoding.api) and [text output](../api/utf8.api).

```sh
make bootstrap
./plekc api lib/text.plek
./plekc api lib/text.plek --format=json
make check-api
```

`plekc api [FILE]` type-checks the entry file and its imports, including private bodies. A library can omit `main`. Stdin works for a single source file. On an error the compiler writes the regular [diagnostic](diagnostics/README.md) to stderr and exits with status 1 before printing a snapshot.

## What the snapshot contains

The compiler sorts exports by ASCII name. It includes public functions, enums, record fields in layout order and global declarations including their initializers. Function parameters retain their names, types and `mut view` permissions. Preconditions and postconditions retain evaluation order. Comments, whitespace, declaration order, private declarations and function bodies do not affect the output. Each source file has its own public API. The entry point and declarations from imported files are excluded under the [module visibility rules](modules.md).

For [constant expressions](constants.md), text signatures use the effective values. Plain integer literals retain their original base and digit separators. JSON adds a `constant_expressions` array in source order. Each entry contains a source range, `source`, `type` and `value`. An enum uses a qualified variant in the signature and its signed code in `value`. A JSON consumer should preserve full-width integer tokens, including `18446744073709551615`.

For [bit-fields](layout.md#choosing-a-bit-offset), the signature includes `bits(N)` and any explicit `at(P)` request. JSON adds the effective `bit_offset` and `bit_width` to each such field. Its `offset` and `size` still use bytes for the containing storage unit.

For [enum declarations](enums.md), the text signature lists every code in decimal, including implicit values. JSON adds `"representation":"i32"` and a `variants` array with `name` and `value` in declaration order. Changing a code or adding a variant triggers review because callers may rely on the current set of values.

A [tagged union](unions.md) signature retains its alternative order and payload types. `layout.representation` is `"tagged"`. Inspect `tag_type`, `tag_offset` and `alternatives` for the ordinal tags and shared payload offsets. Empty alternatives have only a name and a tag.

A [checked return](results.md) retains the full `T or E` pair in text. JSON also includes `outcome.must_handle` and `outcome.layout` so a caller can inspect both alternative payloads without parsing the signature.

For `./plekc api examples/contracts.plek` the text form is

```c
fn divide(a: u32, b: u32) -> u32
    requires b != 0
    ensures result <= a
```

Record signatures include an explicit `repr(C)` when present. In JSON, each record's [layout](layout.md) includes `target`, `representation`, total `size`, `alignment` and ordered `fields`. Each field carries its name, type, byte offset and value size. Subtracting two adjacent offsets can include padding. Use the field's own size for its data width.

In JSON the top-level `exports` array contains a `name`, `kind` and canonical `signature` for every declaration. Public [foreign calls](ffi.md) have kind `extern`. Their signatures include the library name. A library change triggers review. Functions defined in C Plek also have ordered `requires` and `ensures` arrays. Empty arrays indicate that no such clauses were declared.

```json
{"exports":[{"name":"divide","kind":"fn","signature":"fn divide(a: u32, b: u32) -> u32","requires":["b != 0"],"ensures":["result <= a"]}]}
```

## What requires a decision

`make check-api` writes each snapshot under `build/`, runs the [native comparison tool](../tools/api-check.plek) and compares the bytes against the corresponding baseline under `api/`. For other modules, keep both text snapshots and use `./build/api-check old.api new.api`. The comparison tool accepts ASCII file paths and UTF-8 snapshot contents. It returns 0 for an unchanged API, 1 for differences and 2 for usage or snapshot format errors.

| Change | Effect on a caller |
| --- | --- |
| `requires x >= 0` becomes `requires x > 0` | An input of zero is now rejected. |
| `ensures result > 0` becomes `ensures result >= 0` | A caller can no longer rely on a nonzero result. |
| A read-only view becomes writable | Existing callers must grant exclusive access. |

The tool compares clauses by position. It flags added preconditions, removed postconditions, changed declarations and removed exports as possible breaks. For simple integer inequalities it compares the inclusive endpoints for the same name or field. Other changes, including compound expressions and reordered clauses, require human review. The checker cannot prove behavioral equivalence, effects or thread safety. Keep executable tests for these promises.

When an API change is intentional, inspect the report and update the caller tests and migration notes. Copy the reviewed snapshot from `build/` to `api/` and rerun `make check-api`. CI requires the source to match this baseline. It also reports differences from the PR base, even if the PR updates both files. The maintainer can inspect this warning before enabling auto-merge.
