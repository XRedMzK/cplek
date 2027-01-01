# Atomic memory operations

Import `<st-memory>`. Use an `atomic` binding to require atomic accesses throughout its lifetime. Try [the complete example](../examples/atomics.plek) with `./plekc run examples/atomics.plek`.

```c
#import from [standard] *
#import from <st-memory> *

var atomic tickets: u64 align(64) = 0

fn main() {
    let first = atomic_fetch_add(&mut tickets, 1, relaxed)
    let observed = atomic_compare_exchange(&mut tickets, 1, 10, acq_rel, acquire)
    print(first)
    print(observed == 1)
    print(atomic_load(&tickets))
}
```

This prints `0`, `true` and `10`. A fetch returns the old value. A strong compare-exchange returns the observed value on either outcome. It writes the replacement exactly when that value equals the expected argument. Compare against the same saved expected value to detect success.

## Operands and effects

- Declare `var atomic` globals and `let atomic` locals with an explicit integer or boolean type. Arrays use per-element operations. Ordinary reads, assignments, pointer bindings, borrowed views and volatile accesses would bypass the requirement and are rejected with E0142. `len` reads only array metadata. The qualifier appears in public signatures.
- The same operations work on naturally aligned ordinary storage, including scalar fields and indexed buffers. Use `&x` for reads, `&mut x` for writes. For a stored pointer `p` use `unsafe { let old = atomic_exchange(mut p, 1) }`. The usual permission, bound, exclusivity and lifetime checks apply. The address and arguments evaluate once, from left to right. There is no implicit allocation.
- Initialization finishes before sharing. All concurrent conflicting accesses must be atomic, or the caller must order them through synchronization. A cast or unqualified view cannot make a data race valid. For foreign storage the caller must also guarantee the declared alignment and lifetime.
- These operations have effects and cannot appear in a function contract. [Volatile accesses](memory.md#volatile-access) preserve observable accesses within a thread and do not establish synchronization.

| Call | Effect and result | Accepted order |
| --- | --- | --- |
| `atomic_load(&x)` | Read and return `x` | `relaxed`, `acquire`, `seq_cst` |
| `atomic_store(&mut x, v)` | Write `v`, return void | `relaxed`, `release`, `seq_cst` |
| `atomic_exchange(&mut x, v)` | Replace, return previous | All |
| `atomic_compare_exchange(&mut x, expected, desired)` | Strong conditional replacement, return observed | All on success, load orders on failure |
| `atomic_fetch_add`, `atomic_fetch_sub` | Checked integer update, return previous | All |
| `atomic_fetch_and`, `atomic_fetch_or`, `atomic_fetch_xor` | Bitwise integer update, return previous | All |
| `atomic_fence()` | Apply an ordering constraint, return void | All |

## Memory order

The optional final operand is a compile-time order name. Omitting it selects `seq_cst`. E0143 identifies the rejected order and lists the permitted choices.

| Order | Guarantee |
| --- | --- |
| `relaxed` | Atomic access and per-object modification order. A relaxed fence has no effect. |
| `acquire` | Later accesses stay after the acquisition. A load that observes a release publishes the earlier writes to the reader. |
| `release` | Earlier accesses stay before publication. |
| `acq_rel` | Acquire and release on a read-modify-write or fence. |
| `seq_cst` | The applicable acquire and release effects plus a single total order of sequentially consistent operations. |

For a compare-exchange, append either a success order or a success and failure order. The failure order defaults to the success order with any release effect removed. For `release` this means `relaxed`, for `acq_rel` it means `acquire`. An explicit failure order may be `relaxed` in all cases, `acquire` with `acquire`, `acq_rel` or `seq_cst` success, and `seq_cst` only with `seq_cst` success. There is no spurious failure. See the [atomic built-in order constraints](https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html).

## Native implementation

For ordinary cacheable Linux x86-64 memory the [x86 mapping](https://www.cl.cam.ac.uk/~pes20/cpp/cpp0xmappings.html) uses a width-specific load, a normal store for relaxed or release, and a memory exchange for sequentially consistent stores. A sequentially consistent fence emits `mfence`. Weaker fences require no extra machine instruction on this target. The emitter retains source order. Exchange and locked compare-exchange may be stronger than the requested minimum.

Integer fetches use a compare-exchange loop. Contention retries only the calculation using a fresh observed value. Addition and subtraction share checked arithmetic with normal expressions. An out-of-range result reports E0201 before any store by that operation. D2 includes the observed value, operand, exact result, target range and `write_blocked`. No retry bound or fairness is guaranteed.

The [tests](../tests/atomic_tests.plek) cover all pairs of signed and unsigned bytes, wider limits, all compare-exchange order pairs, emitted instruction widths, errors and owner lifetime. The native compiler and generated operations do not require a separate atomic library.
