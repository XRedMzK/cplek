# C Plek development notes

Record a small example and its impact when a language feature makes the compiler or its tests harder to write. These notes describe observations. Proposed syntax still needs a design review. See also [the original feedback](https://github.com/XRedMzK/cplek/issues/15).

## Native compiler feedback after v0.8.0

This snapshot tracks the [v0.8.0 release](https://github.com/XRedMzK/cplek/releases/tag/v0.8.0). Each row describes a gap and a way to verify a future implementation.

| Area | Current boundary | What to verify |
| --- | --- | --- |
| Pointers in records and return values | Scoped pointers cannot be stored in fields or returned. | Distinguish transfer of ownership from borrowing. Reject references to expired locals and borrowed fields that outlive the owner. Check release on every exit. |
| Pointer arithmetic | A checked address such as `&a[i]` covers a suffix. There is no general offset or pointer difference operation. | Define element units, bounds, one-past addresses and a common allocation for subtraction. Keep bounds and provenance visible to diagnostics. |
| C ABI and FFI | No foreign calls or exports. | Check System V layouts, register and stack arguments, returns, callbacks and ownership with an independent caller. Keep the bootstrap self-contained. |
| Generics | Each concrete collection needs a separate implementation. | Instantiate one checked algorithm for integers and records. Point mismatches to both the type argument and the offending operation. |
| `Result<T,E>` and `Option<T>` | The text module returns status records. Callers can ignore a status. | Require exhaustive handling of absence and failure. See [#61](https://github.com/XRedMzK/cplek/issues/61). |
| Threads and atomics | Programs run on a single thread without atomic operations. | Specify sharing, ordering and lifetime across threads before testing synchronization and races. |
| Numeric types | Native integers stop at 32 bits. `fp32` and `fp64` are absent. | Check wide signed and unsigned boundaries, conversions and D2 results. Define floating-point rounding, NaNs, signed zero, infinities and formatting separately. |
| Portability | The emitter and system modules target Linux x86-64. | Separate portable module contracts from operating-system calls and target layout. Run the same observable behavior tests on each supported target. |

## C# feature backlog

The baseline is [C Plek v0.8.0](https://github.com/XRedMzK/cplek/releases/tag/v0.8.0). Generics, enums, closures and pattern matching also appear in the [C](#c-feature-backlog), [Rust](#rust-feature-backlog) or [Python](#python-feature-backlog) lists. They should share a design and tests.

### Types and object model

| C# capability | C Plek in v0.8.0 | Priority |
| --- | --- | --- |
| Classes | Missing | High |
| Interfaces | Missing | High |
| Inheritance | Missing | Medium |
| Polymorphism | Missing | High |
| Properties | Missing | High |
| Indexers | Missing | Medium |
| Events | Missing | Medium |
| Enums | Missing | High |
| Tuples | Missing | High |
| Nested types | Missing | Medium |
| Operator overloading | Missing | High |
| Extension methods | Missing | Medium |
| Delegates | Missing | High |
| Generics | Missing | Critical |

### Syntax and expressions

| C# capability | C Plek in v0.8.0 |
| --- | --- |
| `switch` expressions | Missing |
| Pattern matching | Missing |
| `foreach` | Missing |
| `yield return` | Missing |
| `async` / `await` | Missing |
| Lambda expressions | Missing |
| Closures | Missing |
| Default parameters | Missing |
| Named arguments | Missing |
| `params` | Missing |
| String interpolation | Missing |
| Null-conditional access `?.` | Missing |
| Null coalescing `??` | Missing |
| `using` declarations | Missing |

### Examples to evaluate

These examples are C# design references. C Plek syntax is open.

- [ ] **String interpolation.** For `name = "Vlad"` and `age = 21`, `$"Name: {name}, age: {age}"` should produce `Name: Vlad, age: 21`. Check formatting types, escaped braces, Unicode, allocation failure and single evaluation of each expression.
- [ ] **Pattern matching.** Use `value switch { 0 => "Zero", 1 => "One", _ => "Other" }` as a reference. Check coverage, unreachable arms, the common result type and handling of every variant in a typed outcome.
- [ ] **Lambda expressions.** In `values.Where(x => x > 10)`, check the parameter and predicate types, preserve element order and prevent captures from outliving borrowed data. Specify when the predicate runs.

### Memory and resource management

| C# capability | C Plek in v0.8.0 |
| --- | --- |
| Garbage collector (GC) | Missing |
| Managed heap | No general managed heap. Typed buffers have explicit owners. |
| `IDisposable` | Missing |
| `using` / `IDisposable` | Missing |
| Finalizers | Missing |
| `WeakReference` | Missing |
| `Memory<T>` | Missing |
| `Span<T>` | Partial through `mut view i32` |
| `ReadOnlySpan<T>` | Partial through `view i32` |
| `ArrayPool<T>` | Missing |
| `stackalloc` | No dedicated operation. Local arrays have a fixed size. |

- [ ] **Pluggable memory strategies.** Keep explicit ownership and automatic scope cleanup available without a mandatory collector. Define how a program selects an allocator, arena, pool or optional tracing collector, and how the strategy appears in an API contract. Check that a program using only local arrays does not acquire a collector dependency. Compare the [.NET garbage collection model](https://learn.microsoft.com/en-us/dotnet/standard/garbage-collection/).
- [ ] **Views and retained memory.** Keep [contiguous spans](https://learn.microsoft.com/en-us/dotnet/api/system.span-1) cheap. A local array of five integers passed as a mutable view should allow writing 42 to the first element without copying. For retained memory, specify the [owner, consumer and duration of the borrow](https://learn.microsoft.com/en-us/dotnet/standard/memory-and-spans/memory-t-usage-guidelines). Prove that a view cannot outlive a stack frame or a returned lease.
- [ ] **Deterministic resource cleanup.** Generalize owner cleanup to files, sockets and mutex guards. Check reverse order and exactly one release on normal exit, `return`, `break`, `continue` and partial initialization. Make failures observable, including a failed file close. Use [IDisposable](https://learn.microsoft.com/en-us/dotnet/api/system.idisposable) as a reference.
- [ ] **Reusable arrays.** Explore a native [buffer pool](https://learn.microsoft.com/en-us/dotnet/api/system.buffers.arraypool-1) with a checked lease, separate logical length and capacity, and an explicit clearing policy. Test repeated rentals, double returns, stale views, leaks and retained bytes. Count allocations and measure peak live memory against direct allocation.

## C feature backlog

Track the capabilities available to C Plek programs. The baseline is the [v0.6.0 native compiler](https://github.com/XRedMzK/cplek/blob/v0.6.0/docs/bootstrap.md). Keep the compiler, runtime and tests native to C Plek. C interoperability must remain optional for programs and independent of the bootstrap.

| C capability | C Plek in v0.6.0 | Priority | Work to verify | Native status and evidence in v0.22.0 |
| --- | --- | --- | --- | --- |
| Pointers | Missing | Critical | Specify typed pointers, mutability, nullability, lifetimes and valid access. Test bounds and escaping references. | Scoped [checked addresses](tests/memory.plek). Open work covers pointer differences, offsets and transfer of ownership. |
| `malloc` / `free` | Missing | Critical | Provide native allocation and release with explicit ownership. Test allocation failure, size overflow, alignment, double release and use after release. | [Allocation, resize and release](tests/memory.plek) with [low-memory tests](tests/small-heap.plek). Typed element counts remain open. |
| `struct` | Partial via [`record`](docs/reviewable-code.md#records) | High | Support nested records, arguments and returns by value. Specify field layout and copying. | [Nested records](tests/nested.plek) with [native and System V layouts](tests/layout_tests.plek). |
| `union` | Missing | High | Define shared storage, active members, access rules and layout. | [Tagged alternatives](tests/unions.plek). Untagged C storage is still open. |
| `enum` | Missing | High | Define named variants, discriminants, conversions and exhaustive handling. | [Nominal enums](tests/enums.plek) and [computed codes](tests/constants.plek). Recoverable integer conversion remains open. |
| Function pointers | Missing | High | Type-check indirect calls and callbacks against their signatures. | [Native indirect calls](tests/functions.plek) and [synchronous callbacks](tests/ffi.plek). |
| Variadic functions | Missing | Medium | Define argument types, counts and calling conventions. | [Typed packs and foreign varargs](tests/variadic.plek). |
| Bitfields | Missing | Medium | Specify bit order, width, layout and checked writes. | [Packed fields and explicit positions](tests/bit_fields.plek). |
| `goto` | Missing | Low | Define label scope and reject jumps that bypass initialization or cleanup. | Open. Define control flow across scopes with owned resources. |
| `switch` / `case` | Missing | Medium | Check duplicate cases, defaults, exhaustiveness and fallthrough. | [Exhaustive selection](tests/selection.plek) with scoped arms. |
| `do` / `while` | Missing | Low | Test the mandatory first iteration, `break` and `continue`. | [Post-test loops](tests/post_test.plek). |
| Macros | Missing | High | Specify expansion, name capture and diagnostics that retain the invocation site. | Open. Constants cover numeric definitions. Expansion with arguments still needs a design. |
| `volatile` | Missing | High | Specify observable accesses and test the emitted loads and stores. | [Checked volatile access](tests/volatile_tests.plek). Volatile view parameters remain open. |
| Atomics | Missing | High | Define memory ordering and test load, store and read-modify-write operations. | [Typed operations](tests/atomic_tests.plek) and [shared mappings across processes](tests/workers.plek). Native threads remain open. |
| SIMD | Missing | High | Specify lane types and compare results and errors against scalar operations. | [Ordered fp32 and fp64 dot products](tests/simd.plek). Explicit lane types remain open. |
| Inline assembly | Missing | High | Require explicit operands, clobbers and memory effects. Inspect generated instructions. | Open. No user-facing instruction interface. |
| Alignment control | Missing | High | Specify alignment for storage and fields. Test layout, padding and invalid requests. | [Type, field and binding alignment](tests/alignment.plek), including [constant expressions](tests/constants.plek). |
| C ABI / FFI | Missing | Critical | Start with Linux x86-64 System V. Verify arguments, returns, layouts, callbacks and ownership across the boundary. Keep foreign libraries out of the compiler build. | [Linux x86-64 imports and callbacks](tests/ffi.plek). Native library exports and additional targets remain open. |

Since this baseline, [scoped pointers](docs/memory.md) support checked addresses of scalars, records, fields and array elements. General pointer arithmetic and raw foreign addresses remain open. The string arena retains its allocations for the entire process lifetime. The native emitter's internal instructions and stack alignment are implementation details.

## Rust feature backlog

The baseline is [C Plek v0.6.0](https://github.com/XRedMzK/cplek/releases/tag/v0.6.0). These tables track capabilities and priorities. Surface syntax remains open. Shared items such as FFI, SIMD and atomics refer to the same implementation work as the [C backlog](#c-feature-backlog). Macro priorities are specific to each list.

### Types and language features

| Rust capability | C Plek in v0.6.0 | Priority |
| --- | --- | --- |
| Generics | Missing | Critical |
| Traits | Missing | High |
| Enums with associated data | Missing | High |
| Pattern matching | Missing | High |
| `Option<T>` | Missing | Critical |
| `Result<T, E>` | Missing, see [checked outcomes](https://github.com/XRedMzK/cplek/issues/61) | Critical |
| Closures | Missing | High |
| Iterators | Missing, `for` handles integer ranges | High |
| Associated types | Missing | Medium |
| Const generics | Missing | Medium |
| Type inference | Partial for local bindings and contextual literals | High |
| Modules | Limited to built-in imports, see [source modules](https://github.com/XRedMzK/cplek/issues/58) | Critical |
| Macros | Missing | Medium |

### Ownership and memory management

This group has no assigned priorities. The [view rules](docs/reviewable-code.md#checked-views-in-the-standalone-compiler) describe the checks currently enforced.

| Rust capability | C Plek in v0.6.0 |
| --- | --- |
| Ownership | Partial through borrowed views |
| Borrow checker | Partial checks for conflicting view arguments and global access |
| Lifetimes | Limited checks that keep views from escaping their calls |
| Mutable and immutable references | Partial through `mut view i32` and `view i32` |
| Smart pointers | Missing |
| `Box` / `Rc` / `Arc` | Missing |
| RAII | Missing |
| `Drop` / destructors | Missing |
| Custom allocators | Missing |
| Pinning | Missing |
| Interior mutability | Missing |
| Atomic reference counting | Missing |

### Systems programming and concurrency

| Rust capability | C Plek in v0.6.0 | Priority |
| --- | --- | --- |
| Unsafe blocks | Missing | High |
| Raw pointers | Missing | Critical |
| C FFI | Missing | Critical |
| Inline assembly | Missing | High |
| SIMD | Missing | High |
| Atomics | Missing | High |
| Multithreading | Missing | Critical |
| `async` / `await` | Missing | Medium |
| Memory ordering | Missing | High |
| `no_std` | Partial in spirit. Programs can omit the standard import. There is no separate build profile. | Medium |
| Cross-compilation | Missing | High |

## Python feature backlog

Use [C Plek v0.6.0](https://github.com/XRedMzK/cplek/releases/tag/v0.6.0) as the baseline. The Python examples describe behavior to consider for native C Plek. Keep static checking, explicit effects and precise source diagnostics as design constraints.

### Expressions and calls

| Python capability | C Plek in v0.6.0 | Priority |
| --- | --- | --- |
| List comprehensions | Missing | High |
| Dictionary comprehensions | Missing | Medium |
| Slicing | Partial through `view` with explicit start and end bounds | High |
| Multiple assignment | Missing | Medium |
| Tuple unpacking | Missing | High |
| Keyword arguments | Missing | Medium |
| Default arguments | Missing | Medium |
| Named arguments | Missing | Medium |
| Variadic arguments | Missing | Medium |
| Decorators | Missing | Low |
| Generators | Missing | High |
| `with` context managers | Missing | High |
| F-strings | Missing | High |
| Pattern matching | Missing | High |

### Collections and numeric types

This group has no assigned priorities.

| Capability | C Plek in v0.6.0 |
| --- | --- |
| Dynamic lists | Missing |
| Dictionaries / hash maps | Experimental bounded `i32` map in [PR #49](https://github.com/XRedMzK/cplek/pull/49), outside the release |
| Sets | Missing |
| Tuples | Missing |
| Dynamic arrays | Missing |
| Deques | Missing |
| Arbitrary-precision integers | Missing |
| Complex numbers | Missing |
| Decimal arithmetic | Missing |
| Immutable collections | Missing |
| Dynamic objects | Missing |

### Function model

Use this Python signature as a design and testing example.

```python
def process(data, limit=100, *, strict=True):
    ...
```

- [ ] **Default arguments.** Allow `process(data)` to use both defaults. Define when default expressions are evaluated and how their types are checked.
- [ ] **Named and keyword arguments.** Allow `process(data, limit=10)`. Diagnose unknown names, missing values and duplicate arguments at the call site.
- [ ] **Keyword-only parameters.** Accept `process(data, strict=False)` and reject `process(data, 100, False)` because `strict` requires a name.
- [x] **Higher-order functions.** [Native function values](docs/functions.md) support checked indirect calls, nested signatures, arrays, record fields and checked returns.
- [ ] **Narrow the set of indirect callees.** A writable global loan currently considers every address-taken function of the same type. Track possible targets per binding and explain each path to a conflicting access before relaxing this conservative rule.
- [ ] **Closures.** Specify capture, mutation and lifetime rules. Reject a capture that would outlive borrowed storage.
- [ ] **Decorators.** Preserve signatures, source locations and contracts through checked wrappers.
- [ ] **Generators.** Define suspension, resumption, early termination and cleanup of captured resources.

## Standard library

- [x] **Compact weights.** The [bfloat16 module](docs/bfloat16.md) stores two bytes per weight. The [tests](tests/bfloat16_tests.plek) cover every encoding and distinguish source-ordered `fp32` accumulation from lower or higher precision.
- [ ] **Mixed-precision layer reuse.** Adding `dense_relu_bf16` required a third copy of the row loop. Factor out the traversal once typed abstraction can specialize the weight reader. Keep the existing shape errors, no-write guarantee and observable rounding order. Check emitted code for extra allocations and indirect calls.

- [x] **Native sorting library.** [Eight algorithms](docs/sort.md) handle mutable `i32` views. The [native tests](tests/sort_tests.plek) check permutations, stability, bounded recursion and scratch requirements.
- [ ] **Sort typed data directly.** The keyed variants can reorder integer row indices. Sorting the actual records still needs a generic mutable view, a checked comparator and a policy for copying large values.
- [x] **Checked formatting.** [number-sort](tools/number-sort.plek) now uses [format_into](docs/format.md) for diagnostic messages. The module validates the whole call before modifying caller storage.
- [x] **Standard error output.** The [sorter](tools/number-sort.plek) gets its error names from [enum_name](docs/enums.md) and sends UTF-8 to stderr. [The text writers](docs/io.md#utf-8-and-json-strings) also quote JSON strings and preserve partial byte counts.
- [ ] **Composing checked calls.** Writing a diagnostic in the sorter requires a nested switch for a formatting error and another for a stream error. Design concise, explicit propagation that retains the distinct error types and cannot silently discard either failure.
- [ ] **Formatting literals.** Writing `FormatValue.Signed(i64(line))` for every field adds noise. Check literal patterns and argument types at compile time, preserve their original positions in D2 and keep a recoverable path for runtime patterns. Reuse the decimal printer for floating-point fields.

## Writing the compiler

- [x] **Layout guards.** The [bfloat16 module](lib/bfloat16.plek) now checks field offsets and widths at compile time. [Native tests](tests/static_assertions.plek) compare the ELF bytes with and without successful assertions.
- [x] **Reuse static expressions in declarations.** [The shared evaluator](docs/constants.md) checks integer, boolean and enum initializers and integer dimensions. API text shows effective values and JSON retains source ranges.

- [x] **Checked bit-fields.** [Packed fields](docs/layout.md#bit-fields) keep their declared types and reject writes that exceed their width. The tests include a right-hand side that updates another field in the same byte.
- [ ] **Name collisions across scopes.** Global tables `width` and `visited` forced unrelated locals in the bit-field code and the dimension reporter to be renamed. Distinguish genuine duplicate declarations from intentional shadowing and include both locations in any warning.

- [x] **System V variadic imports.** The compiler promotes unnamed arguments and records each call's register count. [Tests](tests/ffi.plek) cover nested calls, spills and record layout.
- [x] **Native C string buffers.** [The snprintf example](examples/ffi-variadic.plek) now calls [cstr_into](docs/ffi.md#nul-terminated-utf-8). It validates the full input before writing UTF-8 bytes and the terminator.
- [ ] **Reusable text storage.** [The Unicode test](tests/cstr_tests.plek) runs in two processes because repeated `text_from` allocations live until exit. Provide scoped string storage with clear lifetime errors and keep immutable strings valid during nested calls. Test the full scalar range repeatedly in one process.

- [x] **Native variadic functions.** [Typed argument lists](docs/variadic.md) work with values, read-only spreads, contracts and function pointers. The tests verify type evidence and alignment through indirect calls.
- [x] **Complete array lists.** [The dense example](examples/dense.plek) shows each weight row in source order. E0145 reports the first missing or extra element.
- [x] **Cast context in expressions.** The [conversion tests](tests/conversions.plek) check `u8(255 - i)` and `fp32(128 - k)` with `i32` variables, including both operand orders. [The conversion rules](docs/integers.md#expressions-inside-conversions) preserve checked arithmetic before conversion.
- [x] **Repeated values in array initializers.** [The variadic example](examples/variadic.plek) fills five elements with `let data: i32[5] = 7`. A computed local initializer runs once per declaration.
- [x] **Inline borrows in pointer queries.** `is_aligned(&e, 64)` and `is_null(&rows[i])` accept [temporary read-only addresses](docs/memory.md#address-and-access). The [alignment tests](tests/alignment.plek) verify evaluation order, D2 bounds, conflicting calls and a resize immediately after the query.

- [x] **Ordered SIMD dot products.** [The packed loop](docs/optimization.md#ordered-dot-products) preserves the precision and order of the library's scalar additions and handles incomplete groups.
- [ ] **Loop representation.** Matching a fixed token sequence makes an extra pair of parentheses prevent SIMD selection. Capture typed loop operations, argument provenance and effects once. Preserve source ranges and reject changes to the evaluation order.

- [x] **Inspectable optimizations.** [`plekc explain`](docs/optimization.md) reports applied shifts and elided bounds checks with proof conditions and ELF offsets.
- [ ] **Report storage.** Optimization records need space only for `explain`. A growable array of records owned by a compiler session would avoid a fixed global capacity and keep the normal build independent of the report size.

- [x] **Concurrent process tests.** [Four workers](examples/workers.plek) share aligned storage. Tests check retry behavior, release/acquire publication and the byte left after an overflowing update.
- [ ] **Worker lifetimes.** In `examples/workers.plek` the parent must remember every PID and clean up on partial failure. Design a scoped task group with checked completion, a bounded wait instead of a polling loop, and distinct exit, signal and system error results.
- [ ] **Native threads.** Before allowing parallel access to a single address space, isolate stack budgets, call depth, diagnostics and runtime scratch storage per thread. Check which values can cross a thread boundary and prevent a borrowed buffer from expiring before its last user joins.

- [x] **Native atomics.** [Integer and boolean operations](docs/atomics.md) enforce valid ordering combinations and preserve checked arithmetic under updates.
- [ ] **Typed ordering choices.** Memory orders currently accept contextual names. A typed compile-time parameter would let a library wrapper expose an order without duplicating branches. Diagnose invalid instantiations with both the caller and the operation site.

- [x] **Observable access.** [Volatile bindings and explicit loads and stores](docs/memory.md#volatile-access) have independent machine instruction checks for all four widths.
- [ ] **Volatile parameters.** A named volatile array cannot be passed to a helper as an ordinary view because the access guarantee would disappear. Design a qualified pointer or view that keeps the qualifier through forwarding. Include it in `plekc api`.
- [x] **Negative test diagnostics.** `must_reject` prints the actual diagnostic and the input when a different error masks the expected code.

- [x] **Storage alignment.** [Explicit requests](docs/layout.md#explicit-alignment) now cover local and global storage, record types and fields. The [ABI probes](tests/ffi.plek) check padding-only chunks and aligned stack arguments.
- [x] **Constant alignment expressions.** A named boundary or layout query can be reused in `align` and `is_aligned`. D2 reports the request and its direct references. [Tests](tests/constants.plek) cover nested dependencies and cycles.

- [x] **Floating-point calls and callbacks.** [System V probes](tests/ffi.plek) cover nested `repr(C)` fields crossing a register boundary, spills in either bank and restoration of the rounding environment.
- [ ] **Inspect the foreign calling convention.** `plekc api` shows field offsets, but checking whether a callback returns a mixed pair in RAX and XMM0 still involves manual classification. Expose parameter and return locations for each target, including hidden destinations and stack offsets.

- [x] **Native decimal output.** The compiler links a private C Plek formatter on demand. [Regression tests](tests/vector_tests.plek) cover both widths, including large integer values whose discarded digits need zero padding.
- [ ] **Embedded source.** The formatter needs one `runtime_line` call per line in the standalone compiler. Support a readable, statically embedded source module and keep the seed rebuild independent of the working directory. Preserve file names in diagnostics.
- [ ] **Generic numeric modules.** The two [dense layer implementations](lib/vector.plek) need the same shape checks, dot product and ReLU. Share one implementation with an explicit accumulation width and test that each operation still rounds in that width.

- [x] **Native binary32 and binary64.** [Float tests](tests/floats.plek) cover direct rounding, gradual underflow, exact bit inspection and checked conversions.
- [ ] **Carry floating-point facts through expressions.** A known `u8(256.0)` already fails in an unreachable branch. The equivalent `u8(128.0 * 2.0)` currently needs execution. Once the pinned seed supports both widths, use the same rounding model to evaluate these expressions at compile time.
- [ ] **Width selection in complex expressions.** Inference can see a neighboring scalar but cannot always see through a field path or returned function. Report where an unconstrained decimal defaulted to `fp64` and suggest an explicit width.

- [x] **Recoverable descriptor errors.** [The I/O module](docs/io.md) returns typed errors with operation, positive errno and byte progress. The original byte calls and `read_i32` keep their existing behavior.
- [ ] **Selective imports.** The input tests could not use `bytes` or `size` as local names because `[support] *` already exports them. A local `take` in `tests/variadic.plek` also collided with the imported JSON parser. Provide explicit import lists or qualified names and test collisions across direct imports.

- [x] **Checked outcomes.** [The compiler](docs/results.md) rejects missed `Ok` or `Err` arms and tracks local results across joins, early returns, loop exits and forwarding.
- [ ] **Flow diagnostics.** A lost result on just one arm of an `if` points to the binding and the scope exit. Record a witness path so the user can see which arm missed the obligation without tracing both sides manually.
- [ ] **Sparse flow tracking.** The current compiler reserves two 129 × 4,097 boolean tables for branch joins. Benchmark a list of live obligations against this baseline before lifting source and nesting limits.

- [x] **Native tagged unions.** [The storage tests](tests/unions.plek) exercise nested alternatives, record payloads, checked binding and relocation. The active member is explicit. Untagged C-compatible unions still need a separate foreign layout and access policy.
- [x] **Nested aggregate fields.** [Nested records and tagged unions](tests/nested.plek) support deep reads, writes, borrowing, layout queries and value copies. Nested `repr(C)` records have an independent ABI test.
- [ ] **Report complete field paths.** A missing nested field now names the member and points to its declaration across modules. When both ends of a range have a `column` field, include `start.column` or `end.column` in D2 so an agent can patch the right constructor directly.
- [ ] **Reserved names.** A numeric helper named `convert` in the union tests failed even though the old type-object syntax is gone. Audit unused reserved words and include the actual keyword and a rename hint in diagnostics.

- [x] **Post-test loops.** The [digit counter](examples/do-while.plek) counts zero without a special branch. A `continue` reaches the trailing condition and drops any owners that leave scope.
- [ ] **Make loop exits clear.** In the first stream sorter, `break` inside an EOF switch arm exited only the switch. The outer loop read EOF forever. Diagnose a redundant final `break` inside a loop and consider a named loop exit.
- [x] **Literal context in casts.** `u32(1024 - i)` now takes its calculation type from `i: i32`. The sorter no longer needs to force that literal to `i32`.
- [ ] **Typed control-flow state in the compiler.** `loop_next` currently encodes three states in an integer. Zero means no loop, a negative value means a pending test and a positive value is a code offset. When the seed accepts enums, replace these sentinels with a named state and test the transition on nested loops and switches.
- [x] **Exhaustive selection.** [Switch statements](docs/reviewable-code.md#exhaustive-switch) check every label. The [byte tests](tests/selection.plek) exercise each of 256 destinations per type.
- [ ] **Inspect dispatch costs.** The generated 256-way test emits a linear chain of comparisons. Measure sparse and dense inputs before choosing jump tables or balanced comparisons. Expose the choice and preserve the single evaluation rule in [`plekc explain`](https://github.com/XRedMzK/cplek/issues/63).
- [x] **Named scalar states.** [Enums](docs/enums.md) give each state a distinct type and checked code. API snapshots expose implicit renumbering.
- [ ] **Recoverable tag parsing.** In `State(read_byte())` an unknown code currently stops the program. A parser needs to retain the offending code and keep reading. Add a fallible conversion with exhaustive handling alongside [typed errors](https://github.com/XRedMzK/cplek/issues/61).

- [x] **Typed arrays and slices.** [Typed views](tests/programs/typed-views.plek) let the input example store one byte per byte and let functions borrow a record table. Previously the same byte stream occupied four times the payload space in an i32 buffer.
- [x] **Byte-oriented I/O.** `read_some`, `read_exact`, `write_some` and `write_all` borrow `u8` views. [Native tests](tests/io_tests.plek) cover empty and sliced buffers, partial counts, simulated EINTR and EOF. [The file limit test](tests/file-limit.plek) verifies a kernel short write.

- [x] **Native heap allocations.** The [memory module](docs/memory.md#owning-a-heap-buffer) allocates, initializes and releases typed buffers. Tests force failed mappings and validate cleanup on control transfers.
- [x] **Growing input.** [The input example](examples/grow.plek) grows with `realloc` and passes a checked prefix to an ordinary function. A failed resize preserves the original buffer.
- [ ] **Reusable capacity management.** A growth policy currently lives inside the caller because a borrowed pointer cannot resize the owner's allocation. Design an explicit owner parameter or a growable collection with a checked reserve operation. Track byte and element limits separately.
- [ ] **Allocation units.** Repeating `malloc(n * sizeof(T))` lets the type in the size expression drift from the pointer annotation. Consider a typed element-count interface alongside the byte-level operation. Test mismatched counts and overflow before mapping.
- [x] **Narrow elements and layout.** [Record layout](docs/layout.md) specifies native slots and an explicit System V scalar representation. `alignof` and `offsetof` report byte units. Tests cover signed extension, short array strides, address alignment and field snapshots.
- [x] **Native foreign imports.** [System V calls](docs/ffi.md) support explicit library names, integer registers, stack arguments and borrowed pointers. [Independent tests](tests/ffi.plek) also check alignment and narrow returns.
- [ ] **Argument units in foreign calls.** In `bzero(&mut data[1], 2)` the length is a count of bytes. The pointer carries an element count that disappears at the boundary. Give wrappers a checked way to connect counts, strides and the remaining extent in both diagnostics and API snapshots.
- [x] **Foreign records.** [The ABI tests](tests/ffi.plek) exercise single and paired registers, spills, a hidden result pointer and by-value snapshots. `div` and `ldiv` provide independent results.
- [x] **Synchronous callbacks.** A named C Plek function can be passed to a [foreign caller](docs/ffi.md#synchronous-callbacks). Tests check preserved registers, nested imports, single-element pointer bounds and stack budgets.
- [ ] **Reusable function types.** In [the sorting example](examples/ffi-sort.plek) the element type appears twice in the callback signature and twice in the definition. Add aliases for repeated signatures such as `fn(i32, i32) -> bool`. Keep captures and lifetimes explicit.
- [ ] **Foreign exports.** Support building a library directly in C Plek. Verify its exported names and calling conventions with independent clients. Specify initialization, cleanup and foreign thread entry before supporting retained callbacks.
- [x] **Space for compiler diagnostics.** A packed `u8` image holds four times the output in the previous storage budget. The [driver tests](tests/driver.plek) exercise a larger D2 self-build and a rejected image that preserves the previous file.
- [ ] **Beyond the fixed image.** A resizable local owner cannot be shared across emission routines through global state. Define a scoped writer, keep its heap storage private and distinguish allocation failure from address-layout limits before raising the 4 MiB image ceiling.
- [x] **Layout in declarations.** `let packet: u8[4 * sizeof(Header)] = 0` uses the record stride. Fixed array lengths propagate through `let const`. E0150 reports a dependency on the unfinished record or buffer.
- [x] **Report a shape across declarations.** In [the two-layer example](examples/model.plek), changing `HIDDEN` to 5 now gives E0145 with the original length expression, counts 25 and 20 and all five distinct dimension sources. [A mutation test](tests/constants.plek) verifies the dependency path.

- [x] **Stale integer facts through aliases.** After `let p = &x` a write through `*p` can change the divisor `x`. The compiler now drops the old fact and retains runtime checks. [Regression](tests/programs/pointers.plek)
- [ ] **Recover precision after a borrow.** The compiler stops recording constant values for a local once a writable address is taken. Recover facts after its last alias leaves scope and the variable receives a new value.
- [ ] **Expression and statement boundaries.** In `let saved = *left` followed by `*left = *right`, the next line's star can look like multiplication. The parser recognizes direct stores at a newline. A general rule for continuing expressions would simplify new assignment forms.

- [x] **Fallible results.** [The input module](docs/input.md) carries a checked `i32 or ParseError` for byte slices, strings and lines. The [API checker](tools/api-check.plek) now uses the checked scalar-view parser.
- [ ] **Reusable collection algorithms.** Generic functions should allow one search implementation across numeric types and records. Specify equality, iteration and memory ownership before promising a generic API.
- [x] **Reviewable declarations.** [API snapshots](docs/api.md) expose parameter names and types, record fields, view mutability and ordered contracts. CI compares the text library against a reviewed baseline and the PR base.
- [ ] **Auditable capabilities.** Keep one machine-readable registry of supported language features and verify examples against the native compiler. Extend API snapshots to report escaping, effects and failure modes. Distinguish inferred facts from unverified allocation and thread-safety guarantees.
- [ ] **Unicode command arguments.** The compiler decodes raw `arg_bytes` itself. The API checker currently needs ASCII paths. Expose a shared UTF-8 argument reader with checked invalid-input and capacity errors.

- [x] **Native borrowed buffers and sorting.** [The sorting example](examples/views.plek) operates on a checked mutable view of a local array. The compiler rejects escaping views and conflicting borrows, including indirect access to globals.
- [ ] **Record the origin of a view.** The compiler carries an extra argument slot for D2 so diagnostics can point through nested views to the original declaration. A typed descriptor would keep the base, length and optional origin together.
- [x] **Native loop control.** Counted ranges, `break` and `continue` are available in the standalone compiler. The [review guide](docs/reviewable-code.md) covers iteration and proposed contracts for the next features.
- [x] **Input and text construction.** The [text module](docs/text.md) reads lines, builds text and parses signed decimals with per-call status records. See [#57](https://github.com/XRedMzK/cplek/issues/57).
- [ ] **Shared scalar access.** The decimal parser switches between `code_at(input, i)` and `codes[i]` on every digit. A read-only scalar view over a `str` would let both entry points share one loop without a dummy array, a conversion or a copy.
- [ ] **Exhaustive loops.** The compiler requires a trailing return even when every exit from `while true` returns a value. The line reader has an unreachable EOF fallback. Track reachable `break` statements when checking function exits.
- [x] **Native source ranges.** Duplicate declarations now report both names. A regression caught the difference between a symbol index and its token index. Escaped text retains its source width.
- [x] **Runaway recursion.** [The infinite recursion example](tests/programs/endless.plek) used to exit with signal 11 on all three paths. E0205 reports the function at the 4,096-call limit. E0206 covers large frames with a separate byte budget. Moving diagnostic formatting off the normal path reduced the space each recursive call uses.
- [x] **Agreement on constant arithmetic.** A zero divisor in a dead branch used to pass the standalone compiler. [Shared rejections](tests/rejections.plek) run in the native regression suite. Dynamic failures are tested with genuinely unknown operands.
- [x] **Checking arithmetic in the compiler.** The [integer evaluator](docs/integers.md) represents operands with a two-word record. It computes the full product with decimal digits. The runtime reconstructs failures from the original operands with two machine words.
- [ ] **Checked arithmetic as values.** Recoverable overflow would let the compiler evaluate common cases without allocating decimal scratch space. Compare a checked result API against the existing evaluator and time a full bootstrap before switching.
- [ ] **Signed formatting.** `write_signed` in the wide-number suite extracts negative digits so the minimum `i64` never needs a positive signed magnitude. Provide shared parsing and formatting routines for every width, including `u64` values above the signed limit.
- [x] **Language of diagnostics.** Native diagnostics use English and stable identifiers.
- [x] **Bitwise operators and checked shifts.** [The bit suite](tests/bits.plek) covers every pair of bytes, sign extension, static and dynamic count errors and indexed compound assignments.
- [ ] **Portable bit primitives.** The compiler splits constants into 64 individual bits so that its previous seed can still build it. Once the pinned seed supports bitwise operations, benchmark a word-based evaluator. Keep an independent arithmetic reference in the tests.
- [ ] **Formatting masks.** The [RGB example](examples/bits.plek) can read `0x12_34_56` and only print `1193046` directly. Add width-aware binary and hexadecimal formatting for reviewing bytes and masks, including zero padding.
- [x] **Boolean operators.** A range check now fits in `index >= 0 && index < length`. [The first regression](tests/programs/logic.plek) guards buffer access. [The second](tests/programs/guarded.plek) checks guarded division and exact evaluation order on all three code paths.
- [ ] **Names and scope.** Adding a function called `condition` broke an existing parameter of `guard` in a different function. I renamed the new function to `contract_check`. Consider separate namespaces for calls and local values, or at least show both declarations in E0103.
- [x] **Record arguments and results.** [Passing records by value](docs/reviewable-code.md#records-by-value) lets a parser return a status and a value together. Postconditions can inspect the original fields after the body updates its copy.
- [ ] **Compiler data structures.** [The symbol table example](examples/records.plek) groups named fields and rejects incomplete construction. The compiler now uses records for source files and arithmetic evidence. Move the parallel symbol arrays to records too.
- [ ] **Record temporaries.** A call such as `consume(make_item())` reserves separate frame storage for the returned value and its argument copy. Reuse storage when there is no alias or subsequent read. Keep argument evaluation order and the entry snapshot for postconditions verifiable.
- [ ] **Literal readability.** The lexer spells a quote as 34 and a backslash as 92. A checked conversion between a Unicode scalar and `char` would let code compare named characters directly. The ELF emitter now has a packed byte buffer and the language accepts [hexadecimal and binary literals](docs/integers.md#literal-bases).
- [x] **Bootstrapping new features.** Pin the native seed and [document the upgrade process](bootstrap/seed/README.md).
- [x] **Storage by byte size.** Large fixed arrays now use the same byte budget as the surrounding storage. The [layout suite](tests/layout_tests.plek) checks the first rejected length at every scalar stride.
- [x] **Conversion context.** The [layout test](tests/layout_tests.plek) can pass `u32(268435456 / stride + extra)` directly. `u64(18446744073709551615)` keeps the full unsigned width.
- [ ] **Numeric context.** The standalone parser emits code as it parses. An untyped literal on the left of a comparison can require a later operand's type. A typed intermediate representation would avoid relying on lookahead and enable compile-time checks.
- [x] **Unrelated statements changing a literal's type.** A local `let x = 256` could overflow just because the next statement was `return n` for a parameter of type `u8`. The native parser now looks ahead only across arithmetic and comparison operators.
- [ ] **Argument parsing.** Comparing an option with `"--format=json"` currently takes a hand-written loop over `code_at`. Define value equality and splitting for `str` so CLI tools can share this logic.

- [ ] **Error handling in file tools.** A failed `write_to` exits immediately. A recoverable write error would let the driver remove incomplete staging files and always return a structured report. A file metadata operation would also avoid opening the destination for reading just to compare its identity.

## Writing native tests

- [x] **Contract failures as data.** Calling `dot_bf16` with unequal lengths originally printed only E0401 under `--format=json`. The [contract suite](tests/contract_reports.plek) now checks the original clause, actual caller and both observed lengths at D2, including short-circuit cases.
- [x] **Selecting diagnostic examples.** `make -s list-suites` and `make -s test-suite SUITE=diagnostics` use the [native runner](tests/native.plek). Unknown or empty selections fail. CI also checks selection without reducing full coverage.

- [x] **Native timing and differential checks.** [The benchmark](tools/vector-bench.plek) uses the monotonic clock and validates every result against scalar code. [CI](tests/vector_reference.plek) exercises both widths in default and D2 builds.
- [ ] **Reusing numeric helpers.** The vector benchmark duplicates its timing loop for `fp32` and `fp64`. It also needs a private insertion sort for seven `i64` samples because the sort module only supports `i32`. These are small, concrete targets for checked generics.
- [ ] **Explicit scalar reference.** The test oracle uses `while` to stay outside the packed-loop matcher. Specify a per-function way to disable a named transformation, visible in the report, so the reference remains independent as the optimizer evolves.

- [x] **Package entry points.** The [package runner](tests/packages.plek) exercises the arena text and bounded collections modules, including negative contract tests. Each demo imports its library directly. The original shell commands now launch the native checks.
- [ ] **Numeric token readers.** A frequency counter had to reject `1-2` and oversized decimal input manually. Factor a streaming integer reader out of the demo and share its range tests with the text module. Preserve the separator for the next field and return the error location with the value.

- [x] **Independent checks for diagnostic examples.** Changing a fixture used to hide missing arithmetic facts. The native test and refresh tool now check the public CLI, exact numbers and declaration sites independently of the files they compare.

- [x] **Byte strings and UTF-8.** [The test harness](tests/support.plek) now writes text with the same bounded UTF-8 writer as the sorting tool. Checked byte slices preserve embedded zeros. The test decoder and reference encoder stay independent.
- [ ] **Process arguments.** Calls to `argument` accumulate process-wide state until `execute`. Passing a list directly would make the ownership and lifetime of the arguments clear.
- [x] **Test imports.** The test runners build directly from their entry files using [source modules](docs/modules.md). The compiler checks repeated imports, cycles and conflicting declarations. See [#58](https://github.com/XRedMzK/cplek/issues/58).
- [ ] **Failure messages.** `check` can report a group and assertion number. Source-location intrinsics would let the runner identify the offending line even after another check is inserted.
- [ ] **Embedded programs.** Multiline regression inputs in `tests/native.plek` require many newline and quote escapes. A raw string syntax with an explicit indentation rule would make compiler tests easier to review.
- [x] **Native indexed assignment.** `count[id] += 1` evaluates the index exactly once and checks bounds before the right side.
- [x] **Diagnostics for the developer.** A duplicate imported name reports the files and ranges of both declarations. The lexer keeps a separate end position for each source.
- [ ] **Choosing imported names.** Importing `hex_digit` from the test JSON parser also reserved `cursor`, `count` and `key` inside the ABI fixture. The driver and the fixture writer each import a list of modules with `*`. Add explicit selections or qualified access so two libraries with the same exported name can coexist in one file.
- [ ] **Test data and large numbers.** The diagnostic reader compares decimal representations of up to 256-bit results. Supporting wider integers and a shared JSON reader would reduce the amount of test-only code.
