# Bounded collections with contracts

Four bounded `i32` collections written in C Plek, compiled by both the full
compiler (`plekc`, C backend) and the standalone compiler (`plekc-native` from
this repository, which evaluates contracts at runtime). `--backend=native` of
the full compiler rejects contracts (`E0305`), so contract tests use
`plekc-native` or the C backend.

Each collection type supports **up to 64 independent instances** (referenced
by integer handles `1..64`) and **up to 1024 elements per instance**, stored in
fixed global slabs. No allocation calls, no fragmentation and no per-operation
memory growth.

Because functions cannot take buffers as parameters and `requires`/`ensures`
predicates cannot read globals, the API uses:

- **Integer handles** `h` (`1..64`) as instance references. Public functions
  declare `requires h >= 1` and `requires h <= 64`, so handle bounds are
  enforced by the language's contract mechanism at every call (E0401).
- **`col_last_error`** for recoverable capacity/content outcomes (stack full,
  queue empty, missing key, bad peek offset). Contract violations are distinct:
  they are rejected by `requires` with `E0401` and do not return normally.

## Usage

Concatenate `collections.plek` first with your program (it carries the single
`#import from [standard] *` line):

```sh
cat packages/collections/collections.plek your-program.plek > program.plek
./build/plekc-native < program.plek > program
chmod +x program && ./program
```

Run the tests and demo without C or Python using a standalone seed:

```sh
make bootstrap
packages/collections/test.sh
SEED=/absolute/path/to/plekc-native packages/collections/test.sh
```

The script checks 22,061 assertions, runs the demo end to end, verifies that
invalid handle/offset arguments fail with `E0401`, and checks on a temporarily
mutated copy that postconditions are live and fail with `E0402`.

## API

All `*_size` functions guarantee `0 <= result <= 1024` via `ensures`. All
`*_new` functions guarantee `-1 <= result <= 64` and return `-1` with
`col_last_error = 2` when all 64 instances exist.

| Collection | Functions | `col_last_error` cases |
| --- | --- | --- |
| Stack | `col_stack_new() -> i32`, `col_stack_push(s, v) -> bool`, `col_stack_pop(s) -> i32`, `col_stack_peek(s) -> i32`, `col_stack_size(s) -> i32` | `2` push on full (stack unchanged), `3` pop/peek on empty (returns `0`) |
| FIFO ring queue | `col_queue_new() -> i32`, `col_queue_push(q, v) -> bool`, `col_queue_pop(q) -> i32`, `col_queue_peek(q, offset) -> i32` (offset from front, 0-based), `col_queue_size(q) -> i32` | `2` push on full, `3` pop on empty, `5` peek offset `>= size` (returns `0`). `requires offset >= 0` on `col_queue_peek`. |
| Min-heap | `col_heap_new() -> i32`, `col_heap_push(h, key) -> bool`, `col_heap_pop(h) -> i32` (removes smallest), `col_heap_peek(h) -> i32`, `col_heap_size(h) -> i32`, `col_heap_valid(h) -> bool` (checks parent `<=` child invariant) | `2` push on full, `3` pop/peek on empty |
| Hash map `i32 -> i32` | `col_map_new() -> i32`, `col_map_put(m, k, v) -> bool` (insert or overwrite), `col_map_get(m, k) -> i32`, `col_map_has(m, k) -> bool`, `col_map_remove(m, k) -> bool`, `col_map_size(m) -> i32` | `2` table physically full of live keys/tombstones with no reusable slot (map unchanged), `4` get/remove missing key (`get` returns `0`). |

`col_last_error` is set to `0` on every successful mutating operation and on
successful reads that return a value. For value-returning reads on failure the
return value is `0`, which may equal a stored value — check `col_last_error` or
check `size`/`has` beforehand when stored `0` is meaningful.

## High-level stability contract

Per [docs/stability.md](../../docs/stability.md):

| Contract | Guarantee | Verification |
| --- | --- | --- |
| Behavior | Stack is LIFO; ring queue is FIFO with stable order across arbitrary wraparounds and failed full pushes; min-heap pops keys in non-decreasing order (including duplicates, negative keys, `INT32_MIN` and `INT32_MAX`); map `put` overwrites in place, `remove` does not disturb other keys and freed slots are reusable. | `test.plek` groups 1–4: 1024-element stack and map boundaries, 10,500 queue operations across wraparounds, 1024-key heap invariant checked after every insertion plus sorted extraction with sum preservation, map collision/tombstone/full-table reuse cycles. External differential runs against Python: 20,000 map `put`/`get`/`remove` ops (including 4,804 full-map rejections) matched `dict` with 0 mismatches; 40,000 heap push/pop ops matched `heapq` exactly. |
| Input and output types | Instance handles are `i32` (`1..64` valid); elements/keys/values and indices are `i32`. | All public entry points carry `requires` contracts for handle bounds and non-negative peek offsets. |
| Errors | Invalid handles and negative offsets never return from the function: they raise `E0401` before the body executes. Full/empty/missing-key outcomes are reported without partial mutation. | `test.plek` checks non-destructive full-table and full-queue/map states. `test.sh` runs 4 precondition-violation programs and one postcondition-mutation build and checks status 1 with `E0401`/`E0402`. |
| Memory | Library owns all fixed global slabs. No caller buffer pointers or references are retained. Instances are never moved or freed individually; a new instance handle never reuses an older one. Memory footprint is fixed (~2.8 MB of zero-initialized global arrays, zero executable payload growth with element count). | Fixed arrays declared at top of `collections.plek`; instance pool exhaustion tested in group 5 for all four kinds. |
| Thread safety | Not thread-safe: global mutable arrays and `col_last_error` are shared. | Documented limitation. |
| Compatibility | `collections.plek` must precede caller code when concatenated (it holds the `#import` line). Prefixes `col_` on every global/function name reduce collisions. Depends only on `i32` buffers, `bool`, functions, `if`/`while` and contracts — no floats, packages, `object` or `st-system`. | Identical `22,061` passing result under `plekc` (C backend) and standalone `plekc-native`. |

## Demo

`demo.plek` combines the min-heap and hash map to print distinct integers from
stdin in ascending order with their frequencies:

```sh
printf '5 2 5\n9 2 2 -3\n' | ./demo-program
# -3 1
# 2 3
# 5 2
# 9 1
```

Input tokens are separated by ASCII whitespace and must be valid `i32`
decimals; malformed tokens exit with status `2`, and exceeding 1024 input
numbers exits with status `3`.

## Language friction observed

1. **Buffer indexing with compound assignment.** `col_st_top[s] += 1` is
   rejected by both compilers — compound assignment only applies to plain
   variable names. Index-heavy collection code repeats `a[i] = a[i] + 1`.
2. **No `break` or bitwise operators in this subset.** Termination of linear
   probing and heap sift loops uses explicit boolean flags or bounded counters
   instead of `break`; hashing uses `%` arithmetic instead of bit masks.
3. **Local buffers are forbidden and buffers are not parameters.** Fixed-size
   per-instance slabs with handle indirection are clean, but generic element
   types or caller-owned buffers need either language support or global slab
   conventions. Contract predicates also cannot call `col_map_size` or read a
   buffer, so cross-parameter/container invariants (`size` matching internal
   count) must be documented and tested externally rather than written as
   `ensures` expressions.
4. **`--backend=native` on `plekc` lacks contracts.** Code using `requires` or
   `ensures` compiles via C (`plekc run`) and via the standalone `plekc-native`,
   but not via `plekc --backend=native` (`E0305`).
