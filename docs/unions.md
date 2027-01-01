# Tagged unions

Use a `union` when exactly one of several alternatives is active and each alternative can carry a different type. [Run the complete example](../examples/unions.plek) with `./plekc run examples/unions.plek`.

```c
record Failure { line: i32, reason: str }
union Reply { Pending, Ok: i64, Err: Failure }

fn show(reply: Reply) {
    switch reply {
        case Reply.Pending { print("waiting") }
        case Reply.Ok(value) { print(value) }
        case Reply.Err(error) { print(error.reason) }
    }
}
```

Construct a whole value with `Reply.Pending`, `Reply.Ok(42)` or `Reply.Err(Failure { line: 7, reason: "bad input" })`. Write a new whole value to change the active alternative. A constructor evaluates its payload once. The declaration must have at least one alternative. An alternative may carry a scalar, an [enum](enums.md), a record or another previously declared union. Views and pointers cannot escape into a payload.

## Reading a value

A [switch](reviewable-code.md#exhaustive-switch) evaluates its selector once. Give each alternative a separate block. The compiler rejects duplicate alternatives, a missing arm and a catch-all `default`. This lets a newly added alternative identify every caller that needs a decision. A payload needs a binding or an explicit `(_)` discard. An empty alternative takes no parentheses.

A binding is an immutable copy local to its arm. Replacing the source value or freeing the source buffer leaves the copy intact. Copies of strings share the immutable string data. No direct field read, write or address is available, even inside `unsafe`. The pure predicate `is_variant(reply, Reply.Ok)` tests the tag, including in `requires` and `ensures`. It never gives direct access to the payload.

```c
fn deliver(value: i64) -> Reply
    ensures is_variant(result, Reply.Ok)
{
    return Reply.Ok(value)
}
```

Native function arguments and results are values. Arrays, [views and scoped pointers](memory.md) refer to whole union elements. A fixed array or heap buffer must have an explicit fill value. A resize takes an initial value for the new elements.

## Inspecting shared storage

C Plek uses [overlapping member storage](https://en.cppreference.com/c/language/union) with an explicit active tag. The [Zig tagged union reference](https://ziglang.org/documentation/master/#Tagged-union) and [Rust pattern bindings](https://doc.rust-lang.org/book/ch06-02-match.html) illustrate related ways to select the active value.

The native Linux x86-64 layout has a four-byte `i32` tag at offset 0. Tags start at zero and follow declaration order. The shared payload starts at the alignment of the union, the larger of four and the largest member alignment. Its capacity is the largest payload size, rounded up to that alignment. An all-empty union occupies four bytes. Padding and unused bytes are initialized. `sizeof` and `alignof` work as for other native values.

For `Reply` above, both payloads start at byte 8. The whole value occupies 16 bytes with alignment 8. Inspect the actual tags, sizes and offsets with `./plekc api examples/unions.plek --format=json`. The [API checker](api.md) flags a change in ordering or payload type for review. The tag is part of the native representation. Foreign signatures and `repr(C)` fields reject this type.

The [tests](../tests/unions.plek) cover nested payloads, copying before a later argument mutates a global, scoped storage, checked access, relocation and [diagnostic evidence](diagnostics/README.md#union-diagnostics).
