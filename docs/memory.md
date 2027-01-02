# Pointers and native storage

The [swap example](../examples/pointers.plek) takes the address of a scalar and the address of an array element. Run it with `./plekc run examples/pointers.plek`.

```c
let value = 42
let pointer: ptr<i32> = &value
unsafe {
    *pointer = 100
}
```

## Address and access

- A local `ptr<T>` permits writing. A `ptr<const T>` permits reading. In `let p = &x` the compiler infers the target type and respects the mutability of `x`. A `let const` pointer binding also restricts access to reads.
- `&x` addresses a scalar or record. `&a` addresses all elements of an array or view. `&a[i]` checks the index once and covers the suffix starting at that element. `&row.field` and `&rows[i].field` each cover one field. An address into a record array advances by the entire record size.
- `is_aligned(&rows[i].sample, 32)` and `is_null(&rows[i])` take temporary read-only borrows. The index is checked once, before the alignment argument. The borrow lasts through that argument and ends when the query returns. Pass the owner itself to test a possible null allocation, since `&p[0]` first requires an accessible element.
- `len(p)` counts accessible elements. `*p` selects element zero. Use `p[i]` to select an element, `p[i].field` to update a field, or `(*p).field` to read the first record's field. An empty view has no accessible element.
- Direct reads and writes through a pointer require an `unsafe { ... }` block at the point of access. Types, constness, bounds, arithmetic and lifetime checks remain active. Taking an address and passing a checked borrow are ordinary operations.

## Calls and lifetimes

```c
fn copy_first(dst: ptr<i32>, src: ptr<const i32>) {
    unsafe { *dst = *src }
}
```

For two independent variables, use `copy_first(&mut a, &b)`. For existing pointers, use `copy_first(mut dst, src)`. A typed pointer can also supply a matching [checked view](reviewable-code.md#checked-views-in-the-standalone-compiler). A writable borrow must be exclusive for the call. The compiler tracks the original storage through aliases, including indirect calls that reach a global by name.

Borrowed pointers are scoped, non-null addresses. Each binding keeps its original target. The compiler rejects copying or rebinding a pointer, returning it, storing it in a record or global, or creating it from an integer. A callee can forward a borrow during the call. A contract can test a pointer parameter's length. The native representation carries an address and an element count, plus a source descriptor for D2. This layout is internal to the compiler.

## Checks

| Code | Example |
| --- | --- |
| E0102 | The target types differ. |
| E0106 | A write uses a read-only pointer. |
| E0123 | A call borrows the same storage twice with a writer. |
| E0127 | A pointer escapes its scope or the address is invalid. |
| E0128 | Direct pointer access occurs outside an unsafe block. |
| E0204 | The requested index lies outside the visible extent. |

Known out-of-bounds indices fail during compilation. A dynamic failure occurs before evaluating the right side of the assignment. With `--format=json --diagnostics=D2`, the report includes the index, the visible length and the original declaration, even through views and modules. The [native tests](../tests/memory.plek) exercise these rules.

Design references include the C draft's [object lifetime and indirection rules, sections 6.2.4 and 6.5.3.2](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf) and [Clang's bounds safety design](https://clang.llvm.org/docs/BoundsSafety/BoundsSafety.html).

## Owning a heap buffer

Import `<st-memory>` in the file that manages storage. Run the [heap example](../examples/heap.plek) with `./plekc run examples/heap.plek`. It prints `21`.

```c
#import from [standard] *
#import from <st-memory> *

fn main() {
    let data: ptr<i32> = malloc(6 * sizeof(i32))
    if is_null(data) { exit_process(1) }
    unsafe {
        data[5] = 42
        print(data[5])
        free(data)
    }
}
```

`malloc(bytes)` creates a local owner. The pointer annotation selects the element type. The byte count must be a nonnegative `i32` divisible by `sizeof(T)`. Arithmetic in a size expression uses the normal overflow checks. A zero-byte request or a failed mapping produces a null owner with length zero. Test `is_null(p)` before using the buffer. A null owner can be released once. Reading, writing or borrowing its storage fails with E0207.

The [Linux x86-64 implementation](https://man7.org/linux/man-pages/man2/mmap.2.html) uses a private, anonymous, read/write mapping and releases it with `munmap`. It has no dependency on libc. Each successful mapping starts on a page boundary. `is_aligned(p, bytes)` tests the actual address. It returns false for a null owner and for a boundary that is not a positive power of two.

| Heap element | `sizeof(T)` in bytes | Default initialization |
| --- | --- | --- |
| `i8`, `u8`, `bool` | 1 | Zero or false |
| `i16`, `u16` | 2 | Zero |
| `i32`, `u32`, `fp32` | 4 | Zero |
| `i64`, `u64`, `fp64` | 8 | Zero |
| [Enum](enums.md) | 4 | Explicit variant required |
| `str`, `char` | 4 | Explicit value required |
| [Tagged union](unions.md) | Aligned tag and one shared payload slot | Explicit alternative required |
| Native record | 4 per field, 8 for 64-bit integers, plus alignment padding | Explicit value required |
| `repr(C)` record | [System V field sizes and padding](layout.md) | Explicit value required |

Use `malloc(bytes, initial)` for a fill value. The compiler evaluates it once and copies it into each element. For example, `malloc(2 * sizeof(Row), Row { id: 1 })` creates two independent records. Strings and characters occupy an internal reference to immutable data. Array elements on the stack, in global storage and on the heap use the same stride. Local slots and individual record fields may include padding.

### Ownership and cleanup

- Each owner releases its mapping when execution leaves its block. Cleanup runs in reverse declaration order, including on `return`, `break` and `continue`. Process termination lets Linux reclaim the address space.
- An explicit `unsafe { free(p) }` releases storage early. A borrowed pointer or view cannot release its caller's memory. A live local address into the buffer prevents release until that address leaves scope.
- An unconditional use after release or repeated release can fail at compile time. After a control-flow join the generated code checks the owner's state before access. Both paths support [D2 evidence](diagnostics/README.md#memory-diagnostics).
- The [limited-memory test](../tests/small-heap.plek) runs under a 32 MiB address-space limit. It forces a failed 64 MiB request, recovers with a smaller request and exercises repeated 4 MiB mappings on early exits.

### Shared storage

`let p: ptr<u64> = shared_malloc(8 * sizeof(u64), 0)` creates a fixed-size anonymous [shared mapping](https://man7.org/linux/man-pages/man2/mmap.2.html). It follows the same byte count, fill, alignment, null and lifetime rules as `malloc`. Allocate it **before** [forking workers](atomics.md#concurrent-workers). Each process receives its own descriptor for the same storage. A release or scope exit unmaps the storage only in the calling process. A regular `malloc` allocation stays private across a fork.

Supported elements are integers, floats, `bool` and `repr(C)` records of these types, including nested records. This excludes strings and other references to process-local state. The compiler rejects `realloc` on a shared owner with E0129, even when the owner is null. A single process cannot change all processes' descriptors.

The caller must coordinate conflicting accesses across processes. Initialize shared state before starting workers, use [atomic operations](atomics.md) on concurrently updated counters and publish ordinary data with a release store and a matching acquire load. The local borrow checker cannot see another process.

## Growing an allocation

`realloc(mut p, bytes)` changes an owner's capacity and returns a `bool`. Use it in an `unsafe` block. The [growing input example](../examples/grow.plek) doubles its allocation as it reads. It passes only the used prefix to a function taking a `view u8`.

```sh
printf '1234\n' | ./plekc run examples/grow.plek
```

The program prints the byte count `5` and the LF count `1`. Its initial capacity is four elements.

| Outcome | Owner after the call |
| --- | --- |
| Successful growth | The existing prefix is preserved. New elements are initialized, including after a shrink within the same page. |
| Successful shrink | The owner keeps the leading elements up to the new length. |
| Zero requested bytes | The mapping is released and the owner becomes a live null owner. A later positive request can allocate again. |
| Kernel refuses a positive request | The result is false. The same address, length and contents remain available for retry or release. |

Use the same element sizes and initializer rules as `malloc`. For `realloc(mut rows, bytes, rows[0])`, the size and fill are evaluated once, in order, and the compiler copies the record before the mapping can move. A bad byte count produces E0210. A live borrow, an outstanding assignment to the same buffer or a nested resize of that buffer produces E0123. A read-only pointer and a borrowed parameter cannot resize storage.

Linux [`mremap`](https://man7.org/linux/man-pages/man2/mremap.2.html) may move a mapping during growth. The compiler updates the owner after success. The [resize tests](../tests/programs/resize.plek) exercise records, strings, numbers, shrink and regrowth. The [memory-limit suite](../tests/small-heap.plek) compares every visible element with a fixed array through a deterministic sequence of capacity changes.

## Volatile access

Mark a binding `volatile` when every evaluated read and write of that object must remain observable. Use an explicit scalar type or a fixed array of integers, `bool`, `fp32` or `fp64`. The qualifier follows `var` or `let`. Its use is contextual, so an ordinary variable named `volatile` still works.

```c
var volatile status: u32 = 0

fn sample() -> u32 {
    let previous = status
    status += 1
    return previous
}
```

Calling `sample` performs two loads and one store if the addition succeeds. Overflow prevents the store. A compound assignment evaluates its destination index once. A skipped short-circuit operand performs no access. Each evaluated scalar access uses one operation of the declared width. Initializing storage before its lifetime begins is separate. Checked arithmetic, bounds and scalar types have their usual meaning. Volatile reads cannot establish a compile-time constant. The compiler rejects `const volatile` and attempts to drop the qualifier by creating an ordinary pointer or view (E0141).

For individual accesses to existing storage, import `<st-memory>`. Use `volatile_load(&item)` and `volatile_store(&mut item, value)`. An item can be a scalar, a record field, or an indexed element. An entire array or view denotes element zero. An empty view fails with E0204. Stored pointers use `unsafe { volatile_store(mut p, value) }` and `unsafe { let x = volatile_load(p) }`. Usual owner, lifetime, access mode and index checks apply. The address is evaluated before the value and the owner stays borrowed through the operation.

These operations preserve the order and count of volatile accesses within one execution thread. They provide no synchronization or mutual exclusion. See [the distinction between volatile and atomic access](https://llvm.org/docs/LangRef.html#volatile-memory-accesses). The current implementation operates on ordinary typed memory and exposes no arbitrary physical addresses.

Run [the example](../examples/volatile.plek) with `./plekc run examples/volatile.plek`. The [native tests](../tests/volatile_tests.plek) inspect emitted bytes for repeated loads and stores, signed extension and access widths.
