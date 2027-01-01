# Typed variadic functions

The final parameter `name: ...T` accepts zero or more values of one type. The function sees a read-only `view T`. Use `len`, indexing and slices as usual. The compiler checks the element type of each argument.

```c
fn sum(base: i32, values: ...i32) -> i32 {
    let total = base
    for i in 0..len(values) { total += values[i] }
    return total
}
```

`sum(10)` returns 10. `sum(10, 20, 12)` returns 42. Run `./plekc run examples/variadic.plek` to see both, then the result of forwarding three elements through a function value.

## Values and forwarding

The caller evaluates arguments once from left to right. It copies each trailing value into aligned temporary storage in the caller's checked frame before evaluating the next one. This includes [records](layout.md), tagged unions, enums, function values, strings, characters, booleans and numeric scalars. A string element holds an immutable string reference. A record argument keeps the field values observed at its evaluation, even if a later argument updates the original record. The frame budget includes all elements and padding.

To pass existing storage, use a single spread after the fixed arguments. This borrows the specified range directly.

```c
fn reduce(op: fn(i32, ...i32) -> i32, items: ...i32) -> i32 {
    return op(0, ...items)
}
```

`reduce(&sum, ...data[1..4])` passes three elements. A spread supplies the entire variable part. It accepts a matching array, view or live typed pointer with the usual [borrow and bounds rules](memory.md). The same storage cannot also be passed for writing. The named parameter cannot be written through, returned as a view or captured beyond the call. A list of pointer or view descriptors is invalid. The choice of an explicit spread follows the idea of [forwarding an existing slice in Go](https://go.dev/ref/spec#Passing_arguments_to_..._parameters). In C Plek the ellipsis precedes the source.

## Contracts and inspection

- `requires len(items) > 0` checks a nonempty argument list at entry. Contracts may inspect elements under the same rules as read-only views. The receiver can also return a [checked outcome](results.md) for missing values.
- `fn(...i32) -> i32` and `fn(view i32) -> i32` are distinct function types. Calling the second requires a buffer. Calling the first can construct an argument list. `plekc api` retains this distinction.
- E0144 identifies misplaced ellipses, missing elements and mixed lists and spreads. E0102 identifies an element of the wrong type. D2 adds the argument index in the call, the index within the list and the named parameter declaration for a direct call. Both indices start at zero.
- For E0204, the original storage location is the call site for a freshly constructed list and the buffer declaration for a spread. Forwarding through another variadic function preserves that origin.

The [tests](../tests/variadic.plek) cover nested lists, a 4,096-element call, all intervals of a buffer, aligned record copies, function signatures, access permissions and diagnostic evidence.

For [System V variadic imports](ffi.md#variadic-imports), declare an unnamed `...` after the fixed parameters. Those calls have a separate ABI and require `unsafe`.
