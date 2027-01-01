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
- `len(p)` counts accessible elements. `*p` selects element zero. Use `p[i]` to select an element, `p[i].field` to update a field, or `(*p).field` to read the first record's field. An empty view has no accessible element.
- Direct reads and writes through a pointer require an `unsafe { ... }` block at the point of access. Types, constness, bounds, arithmetic and lifetime checks remain active. Taking an address and passing a checked borrow are ordinary operations.

## Calls and lifetimes

```c
fn copy_first(dst: ptr<i32>, src: ptr<const i32>) {
    unsafe { *dst = *src }
}
```

For two independent variables, use `copy_first(&mut a, &b)`. For existing pointers, use `copy_first(mut dst, src)`. A pointer to `i32` can also supply a [checked view](reviewable-code.md#checked-views-in-the-standalone-compiler). A writable borrow must be exclusive for the call. The compiler tracks the original storage through aliases, including indirect calls that reach a global by name.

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
