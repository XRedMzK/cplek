# Bounded collections with contracts

Four bounded `i32` collections run on the native C Plek compiler. Each
function checks its contracts at runtime.

Each collection type supports **up to 64 independent instances** (referenced
by integer handles `1..64`) and **up to 1024 elements per instance**, stored in
fixed global slabs. No allocation calls, no fragmentation and no per-operation
memory growth.

The package keeps its existing API for callers with integer handles.

- **Integer handles** (`1..64`) identify instances. `requires` checks the range at each call and reports E0401 on failure.
- **`col_last_error`** reports recoverable outcomes such as a full stack, empty queue, missing key or invalid peek offset. Read the status before the next operation.

## Usage

From a source file at the repository root, import the module by path.

```c
#import from [standard] *
#import from "packages/collections/collections.plek" *

fn main() {
    let s = col_stack_new()
    if col_stack_push(s, 42) { print(col_stack_pop(s)) }
}
```

```sh
make bootstrap
./plekc run packages/collections/test.plek
packages/collections/test.sh
```

 |The script checks 22,061 assertions, runs the demo end to end, verifies that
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
| Behavior | Stack is LIFO; ring queue is FIFO with stable order across arbitrary wraparounds and failed full pushes; min-heap pops keys in non-decreasing order (including duplicates, negative keys, `INT32_MIN` and `INT32_MAX`); map `put` overwrites in place, `remove` does not disturb other keys and freed slots are reusable. | `test.plek` groups 1–4 cover 1024-element stack and map boundaries, 10,500 queue operations across wraparounds, 1024-key heap invariant checked after every insertion plus sorted extraction with sum preservation, map collision/tombstone/full-table reuse cycles. External differential runs against Python: 20,000 map `put`/`get`/`remove` ops (including 4,804 full-map rejections) matched `dict` with 0 mismatches; 40,000 heap push/pop ops matched `heapq` exactly. |
| Input and output types | Instance handles are `i32` (`1..64` valid); elements/keys/values and indices are `i32`. | All public entry points carry `requires` contracts for handle bounds and non-negative peek offsets. |
| Errors | Invalid handles and negative offsets never return from the function: they raise `E0401` before the body executes. Full/empty/missing-key outcomes are reported without partial mutation. | `test.plek` checks non-destructive full-table and full-queue/map states. `test.sh` runs 4 precondition-violation programs and one postcondition-mutation build and checks status 1 with `E0401`/`E0402`. |
| Memory | Library owns all fixed global slabs. No caller buffer pointers or references are retained. Instances are never moved or freed individually; a new instance handle never reuses an older one. Memory footprint is fixed (~2.8 MB of zero-initialized global arrays, zero executable payload growth with element count). | Fixed arrays declared at top of `collections.plek`; instance pool exhaustion tested in group 5 for all four kinds. |
| Thread safety | Not thread-safe: global mutable arrays and `col_last_error` are shared. | Documented limitation. |
| Compatibility | The [test](test.plek) and [demo](demo.plek) import the library by sibling name. | The [native runner](../../tests/packages.plek) checks the exact assertion count, stdout, stderr and exit status in CI. |

## Demo

`demo.plek` combines the min-heap and hash map to print distinct integers from
stdin in ascending order with their frequencies.

```sh
printf '5 2 5\n9 2 2 -3\n' | ./plekc run packages/collections/demo.plek
# -3 1
# 2 3
# 5 2
# 9 1
```

Input tokens are separated by ASCII whitespace and must be valid `i32`
decimals. Malformed tokens exit with status `2`, and exceeding 1024 input
numbers exits with status `3`.

## Language friction observed

Typed views let functions borrow caller-owned buffers. Generic element types, typed failure outcomes and contracts that describe internal container state remain open. The package uses fixed slabs and shared error state. Indexed compound assignments and loop exits are available to new implementations.
