# Checked decimal input

Use [`lib/input.plek`](../lib/input.plek) when a caller must handle input errors. Every function returns `i32 or ParseError`. The [result checker](results.md) requires both alternatives or forwarding to a compatible return type.

```c
#import from [standard] *
#import from "../lib/input.plek" *

fn main() {
    let line: i32[80] = 0
    while true {
        switch read_i32(0, mut line) {
            case Ok(n) { print(n) }
            case Err(error) {
                if error.kind == InputError.EndOfFile { return }
                print(error.kind)
                print(error.offset)
            }
        }
    }
}
```

Run the [example](../examples/checked-input.plek) with a bad line between two valid numbers.

```sh
printf '%s\n' '-1' '2147483648' '+42' | ./plekc run examples/checked-input.plek
```

The first line prints `-1`. The second prints `InputError.Overflow` and `9` on separate lines. The last prints `42`. End of file terminates the loop.

## Contracts

| Entry point | Input | Unit of `ParseError.offset` |
| --- | --- | --- |
| `parse_i32_bytes(input: view u8)` | ASCII decimal in a borrowed byte slice | Bytes from the start of the slice |
| `checked_i32(input: str)` | Decimal in an immutable string | Unicode scalars |
| `checked_i32_view(input: view i32)` | Decimal in a borrowed scalar slice | Elements from the start of the slice |
| `read_i32(fd: i32, out: mut view i32)` | One UTF-8 line from an open descriptor, using caller storage | Complete Unicode scalars in the line |

The grammar is one optional ASCII sign followed by one or more ASCII digits. Leading zeros are accepted. Whitespace, separators and prefixes are rejected. Parsing uses constant auxiliary space. No operation retains a view or stores a last error. Each result owns its payload by value.

`ParseError` carries `kind: InputError` and a zero-based `offset`. `Empty` means no digits or sign were supplied. `Digit` points to the first invalid character, or the end of a lone sign. `Overflow` points to the digit that would exceed the signed 32-bit range. A raw byte outside ASCII is a digit error.

The line reader distinguishes `EndOfFile` from an empty line and a valid `-1`. It handles LF, CRLF and a final line without a newline. `BufferFull`, `InvalidUtf8` and `TruncatedUtf8` report the number of complete scalars stored before failure. The [reader](text.md) drains the line and leaves the next one available. It checks encoding and capacity before decimal syntax. Operating system read failures such as an invalid descriptor still trap with E0304. Callers must coordinate access to shared descriptors.

## Parsing a stream incrementally

[`lib/decimal.plek`](../lib/decimal.plek) has the common decimal state machine. Start with `decimal_start()`. Feed a byte converted to `i32` or a scalar to `decimal_push(state, code)`. On `Ok(next)` replace the state. An error leaves the previous state intact. Use `decimal_finish(state)` at the boundary of the input. The accumulator stays nonpositive so the parser can represent `-2147483648` without a wider intermediate. The test suite checks [all 65,536 two-byte sequences](../tests/input_tests.plek) against a separate grammar and covers the full range boundaries.

The older [text API](text.md) still returns its original status records. Keep `decimal.plek` alongside `text.plek` when copying modules. The new `input.plek` imports both. Their signatures are [checked in CI](api.md).
