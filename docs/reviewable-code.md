# Code that a person can review

An agent should be able to change a program and show a reviewer exactly which data can change, which behavior is promised and which facts justify a transformation. This note distinguishes implemented syntax from proposals. See the [native subset](bootstrap.md) for what a particular compiler accepts.

## Iteration and storage

The standalone compiler supports the following program.

```c
fn main() {
    let data: i32[8] = 0
    for i in 0..len(data) {
        if i == 2 { continue }
        data[i] = i
        if i == 5 { break }
    }
}
```

### Initializing arrays

Use one value to fill every slot, or give exactly one expression per element in braces. A trailing comma is optional. [The dense layer](../examples/dense.plek) uses both forms.

```c
let weights: fp32[4] = {
    0.75, 0.25,
    -0.75, 0.25,
}
let bias: fp32[2] = -0.5
```

The compiler evaluates a local list from left to right and copies each value before evaluating the next one. This includes records and tagged unions. In `{rows[0], update_rows(), rows[0]}` the first element keeps its original value. A global list uses the same restricted initializers as global fields. A list can initialize a fixed array at its declaration. It cannot be returned as an independent array value.

The braces follow [C array initialization (N3096, section 6.7.10)](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3096.pdf#page=156). C Plek specifies the evaluation order and requires a complete list. In `let a: u8[2] = {7}` the missing second element triggers [E0145](diagnostics/README.md#array-initializers). To fill both slots, write `let a: u8[2] = 7`.

A single initializer fills the entire array. In `let data: i32[5] = next()` the function runs once, even if it has side effects. The compiler checks the expression against the element type before binding the name. `let bytes: u8[3] = 256` fails with E0201. `let bytes: u8[3] = i32(1)` fails with E0102. Use an explicit checked conversion if the source type differs.

Local arrays have fixed size and run their initializer every time execution reaches the declaration. Each call owns its own storage. `len` counts elements. A range evaluates its two i32 bounds once, from left to right, before introducing the read-only index. The end is exclusive. An equal or smaller upper bound yields zero iterations. A `continue` in a counted loop advances the index. In a `while` loop it rechecks the condition. A `break` exits the nearest loop or `switch`. A `continue` always targets the nearest loop. [Executable cases](../tests/programs/iteration.plek) include the last representable upper bound and a side-effecting compound assignment.

### Post-test loops

`do` runs the body before the first test. The [digit counter](../examples/do-while.plek) handles zero in one iteration.

```c
fn decimal_digits(value: u64) -> i32 {
    let digits = 0
    do {
        digits += 1
        value /= 10
    } while value != 0
    return digits
}
```

As in a [C post-test loop](https://en.cppreference.com/c/language/do), a true condition starts another iteration. The condition must be `bool`. The body has its own scope, so a binding declared inside the braces is unavailable in the test. `continue` runs the test, including when it comes from a nested switch. `break` and `return` skip the test. The compiler checks the condition even when every path through the body returns.

Use `while` if the loop can legitimately run zero times. Use `do` when skipping the first step would require a special case. [Native tests](../tests/post_test.plek) count condition calls and check the return paths in nested loops.

## Exhaustive switch

Use a [switch](../examples/switch.plek) for a closed set of choices. The selector runs exactly once. Each arm has its own scope. Multiple labels can share a block.

```c
enum State { Idle, Ready, Running, Done }

fn status(state: State) -> str {
    switch state {
        case State.Idle, State.Ready { return "waiting" }
        case State.Running { return "in progress" }
        case State.Done { return "finished" }
    }
}
```

- A selector can be a [tagged union](unions.md), an [enum](enums.md), a `bool` or any native integer. Union switches require a separate arm for each alternative. Use qualified variants, boolean literals or integer literals that fit its type. Signed literals and decimal, binary and hexadecimal spellings work. Duplicate values are errors even across spellings.
- Cover every possible input. For scalar selectors a final `default { ... }` covers any remaining values. It is required for integer selectors unless all 256 values of an eight-bit type have explicit cases. An already exhaustive list makes `default` unreachable. Up to 4,096 labels can be active across nested switches.
- Ending an arm resumes execution after the switch. `break` can end the arm early. Inside a loop, `continue` leaves the switch and advances that loop. Each exit releases owners in the scopes it leaves. Every arm is checked, even with a constant selector.
- A function can end with an exhaustive switch that returns on every path. An arm that reaches its end or uses `break` needs a path to a subsequent return in a value-returning function.
- Prefer listing all variants when a new state needs an explicit decision. Adding a state then produces [E0135](diagnostics/README.md#switch-diagnostics) with the missing names at every affected switch.

The syntax draws on [C switch labels](https://en.cppreference.com/c/language/switch) and the [Rust exhaustiveness check](https://rustc-dev-guide.rust-lang.org/pat-exhaustive-checking.html). C Plek requires blocks and has no implicit fallthrough. The [native tests](../tests/selection.plek) generate a complete dispatch function for each byte type.

## Checked views in the standalone compiler

```c
fn fill(out: mut view i32, value: i32) {
    for i in 0..len(out) {
        out[i] = value
    }
}

fn main() {
    let data: i32[8] = 0
    fill(mut data[2..6], 7)
}
```

[Checked views](https://github.com/XRedMzK/cplek/issues/55) carry a length. Read-only access is the default. Mutation must be explicit in both the parameter and argument. A view can be forwarded to another call but cannot be stored, returned or captured. The element type must match exactly, including integer width, signedness and record identity. Fixed arrays accept integers, floating-point values, booleans, [enums](enums.md), function values, records and tagged unions. Globals accept [constant expressions](constants.md), literals, qualified variants, function references and constructors. A local fill can also compute its value at runtime. The element width and all floating-point bits are preserved, including negative zero. See the [native checks](../tests/arrays.plek). A view can also borrow a typed heap buffer. The [sorting example](../examples/views.plek) mutates a subrange without copying it.

- A whole array or view can be passed by name. A slice requires both bounds and checks `0 <= start <= end <= len(array)`. Empty slices are valid, including at the end of the array.
- A call that borrows the same array multiple times can only read it. This applies even to disjoint slices. E0122 identifies invalid views. E0123 identifies conflicting access.
- For a global array, the compiler follows direct and transitive calls, including recursive cycles. A function receiving an exclusive borrow cannot access the backing array by its global name. A read-only borrow allows other reads.
- Contracts can use `len` on a view. An `ensures` clause cannot inspect a mutable view's elements because their original contents have no saved snapshot.
- A detailed E0204 report on a dynamic array index includes the attempted index, visible length and original backing declaration. The native tests also check forwarding and an empty slice.

## Records

```c
record Symbol {
    name: i32
    kind: u8
    fixed: bool
}

var symbols: Symbol[8] = Symbol { name: 0, kind: 0, fixed: false }

fn main() {
    symbols[2] = Symbol { name: 101, kind: 3, fixed: true }
}
```

[Record construction](../examples/records.plek) requires every field exactly once. Import `[standard]` for the boolean fields in this example. Separate fields with commas or newlines. Write `let item = Symbol { name: 101, kind: 3, fixed: true }` to infer the record type. An explicit type requires a value of that declared type. Two declarations with identical fields still define distinct types.

The compiler checks field types and rejects missing fields with E0126, naming the field and pointing to its declaration. It evaluates all initializer expressions once, in source order, before replacing the destination. An array initializer copies the completed record into each slot. Reusing a table slot through a complete assignment cannot retain an omitted flag.

### Records by value

```c
fn freeze(item: Symbol) -> Symbol
    ensures result.fixed && result.name == item.name
{
    item.fixed = true
    return item
}
```

In `let saved = freeze(symbols[2])`, the function receives a copy. Changing `item` leaves `symbols[2]` intact. The call returns an independent value. Read a field directly with `freeze(symbols[2]).fixed`. A postcondition sees the original argument and the returned value. Arguments are evaluated left to right, so a later argument can change a global without changing an earlier copy. The [executable tests](../tests/programs/record-values.plek) cover these guarantees with recursion, views and array elements.

Native records align scalar fields to four bytes or to eight for `i64` and `u64`. The record size includes tail padding to keep array elements aligned. String and character cells refer to immutable process-lifetime data. The compiler reserves space for local copies and return storage in stack frames checked against the byte budget. Global initializers still require explicit constructors with literal fields. A [view of records](../tests/programs/typed-views.plek) borrows consecutive complete rows. Assigning a row copies its value. See [field layout](layout.md) for native records and `repr(C)`.

### Nested fields

Declare an inner type before its container. In [the source range example](../examples/nested.plek), `Span` contains two `Point` values. A `Job` stores a tagged `Reply` that can carry a `Span`.

```c
record Point { line: u32, column: u32 }
record Span { start: Point, end: Point }

fn advance(range: Span) -> Span
    requires range.end.column < 4294967295
    ensures result.end.column == range.end.column + 1
{
    range.end.column += 1
    return range
}
```

`range.end = range.start` copies the whole point. `&range.end.column` borrows one scalar. The root record remains the unit for checking conflicting borrows. `switch job.reply` checks every alternative before the code can read a payload. A field cannot contain an instance of its enclosing record by value. Recursive storage needs an indirection with a defined lifetime.

## Public API check

[`plekc api`](api.md) prints a deterministic snapshot of exported signatures, field names, mutability, `requires` and `ensures` clauses. CI runs `make check-api` to compare the text, decimal, input, sort, vector, bfloat16, format and cstr modules against their reviewed baselines. Changing `requires n >= 0` to `requires n > 0` excludes a previously valid call. Replacing `ensures result > 0` with `ensures result >= 0` permits a result that callers could previously rule out. The native tool flags both cases and requests review when it cannot classify a change.

## Fallible input

[Checked input](input.md) returns `i32 or ParseError`. Callers handle both alternatives or forward the result. A valid `-1`, invalid syntax, overflow and end of file stay distinct.

## Other proposals

- [Executable examples](https://github.com/XRedMzK/cplek/issues/62) should accompany contracts. Both `clamp(5, 3) == 3` and `clamp(1, 3) == 1` matter. A function that always returns the upper bound satisfies `ensures result <= max` but fails the second example.
- [`plekc explain`](https://github.com/XRedMzK/cplek/issues/63) should map a decision to its source range and proof conditions. Report when a range makes a check redundant or when an unsigned division by eight became a shift. Only claim optimizations that the compiler actually performed.
