# Named states

Use an `enum` when a value has a closed set of names. A [job](../examples/enums.plek) can be idle, ready or done.

```c
enum State { Idle, Ready = 3, Done }

let state: State = State.Ready
print(state)
print(i32(state))
```

With the standard import the output is `State.Ready` and `3` on separate lines.

Use `enum_name(state)` to obtain `"Ready"` as an immutable `str` without the type prefix or a newline. Import `[standard]` or `<st-string>`. The argument is evaluated once. Names use static storage, even for a dynamic lookup. [The number sorter](../tools/number-sort.plek) uses the declared name of an input error in its JSON output. Renaming a variant also changes its spelling on the wire.

## Rules

- Declare the type before signatures and storage that use it. Separate variants with commas or newlines. Write `State.Ready` wherever a value is expected. Two enums can have a variant called `Ready`. Their values have distinct types even when their codes agree.
- The first implicit code is zero. Each later implicit code is the previous value plus one, following the [C enumeration convention](https://en.cppreference.com/c/language/enum). An explicit value is an [`i32` constant expression](constants.md#sizes-and-layout), including binary or hexadecimal literals. A later variant can use an earlier one, for example `enum Code { Base = 8, Next = i32(Code.Base) * 2 }`. A declaration requires at least one variant. Both names and codes must be unique. An implicit increment past `2147483647` fails. A compilation can declare up to 4,096 variants across all files.
- Compare values of one type with `==` or `!=`. For arithmetic or ordering, extract the code explicitly with `i32(state)`. Convert an `i32` back with `State(code)`. Only a declared code succeeds. The compiler checks known codes even in unreachable branches. A dynamic conversion checks its input before returning a value.
- Pass and return values by copy, use them in `requires` and `ensures` and store them in native records. Each tag occupies four bytes with four-byte alignment. Use `let states: State[8] = State.Idle` to initialize a fixed buffer. Every heap allocation and resize needs a fill value too. A zero code may be absent.
- `view State`, `mut view State` and scoped `ptr<State>` follow the usual [borrowing rules](memory.md). Foreign signatures and `repr(C)` fields reject enum types. Convert at the boundary with an explicit `i32` and check incoming codes.
- [API snapshots](api.md) publish the effective code next to every variant. Assign explicit codes for protocols where renumbering would break compatibility. [Diagnostic details](diagnostics/README.md#enum-diagnostics) include the original declaration, even across imports.

These enums hold a single tag. Use a [tagged union](unions.md) for payloads. Recoverable conversion failures remain in [the backlog](../TODO.md).
