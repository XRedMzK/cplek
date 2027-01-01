# Native function values

`fn(i32) -> i32` means a callable value taking one `i32` and returning one `i32`. Use `&name` to select a native function. When calling it, pass the arguments just as you would for the original function.

```c
fn half(n: i32) -> i32 { return n / 2 }
fn twice(n: i32) -> i32 { return n * 2 }

fn choose(shrink: bool) -> fn(i32) -> i32 {
    if shrink { return &half }
    return &twice
}

fn transform(out: mut view i32, f: fn(i32) -> i32) {
    for i in 0..len(out) { out[i] = f(out[i]) }
}
```

Run [the complete example](../examples/functions.plek) with `./plekc run examples/functions.plek`. It stores a function in a record, passes it to `transform` and calls a returned function directly with `choose(true)(data[1])`.

## What the type guarantees

- Parameter order, parameter types, borrow permissions and return type must match exactly. Parameter names are local to the definition. `fn()` takes no arguments and returns no value. A function can itself take or return a function. These signatures have the same purpose as [typed C function pointers](https://en.cppreference.com/c/language/pointer#Pointers_to_functions) and use a [function type syntax](https://doc.rust-lang.org/reference/types/function-pointer.html) with the parameters in call order.
- A native function value is always initialized. Its target is a named C Plek function other than `main`. It carries no local environment. A client can receive a reference to a private function through a public factory. The private name stays private.
- A call evaluates the target once, before the arguments, then evaluates arguments from left to right. The target's own `requires`, `ensures` and stack guards run on every call. The signature does not establish purity or prove a precondition. Contracts cannot make indirect calls.
- `fn(i32) -> i32 or ParseError` returns a [checked result](results.md). Its caller must handle both alternatives or forward the pair. A returned function can use this signature too. The `or` belongs to the innermost return type.
- Passing a global buffer to a mutable view still requires exclusive access. For an indirect call the compiler checks every native function whose address is taken with the same signature, including transitive calls. This can reject a safe program if an unrelated compatible function accesses that global. Prefer local buffers or pass the storage explicitly.

## Variadic function values

[Typed variadic signatures](variadic.md) use a final `...T`. A value of type `fn(i32, ...i32) -> i32` accepts a fixed integer followed by individual integers or one spread such as `...data[1..4]`. The signature retains the variadic marker even though the body reads a view.

## Storage

`let f = &twice` infers the signature. `f = &half` changes the binding. Use `let const` for an immutable binding. Equality compares targets of the same type. Integer casts, ordering and arithmetic are invalid.

Native records, unions, arrays, views and initialized heap buffers can hold function values. `let steps: fn(i32) -> i32[2] = &half` fills both entries. A global initializer needs a function declared earlier. On Linux x86-64 each function value occupies eight bytes. The field type and offset appear in [API snapshots](api.md). A `ptr<fn()>` borrows a storage slot holding a function value. Access to that slot follows the [pointer rules](memory.md).

A [foreign callback](ffi.md#synchronous-callbacks) crosses a different calling convention. Pass a named function with `&name` at the foreign call so the compiler can build its adapter. A stored native address cannot cross that boundary or appear in `repr(C)`.

The [tests](../tests/functions.plek) exercise nested signatures, target snapshots, checked results, bounds evidence through views, cross-module factories and incompatible mutable borrows.
