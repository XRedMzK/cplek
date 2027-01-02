# Checked formatting

[The format module](../lib/format.plek) builds text in a caller-owned `mut view i32`. Run `./plekc run examples/format.plek` to print `{λ = 002a, ready = true}`.

```c
#import from [standard] *
#import from "../lib/format.plek" *

fn main() {
    let output: i32[64] = 0
    switch format_into(mut output, "{{{} = {:04x}, ready = {}}}",
        FormatValue.Text("λ"), FormatValue.Unsigned(42), FormatValue.Bool(true)) {
        case Ok(n) { print(text_from(output[0..n])) }
        case Err(e) {
            print("format error at offset")
            print(e.offset)
            exit_process(1)
        }
    }
}
```

`format_into` returns the number of Unicode scalars written. It leaves the rest of the buffer intact. The optional `text_from` step copies the filled slice into immutable string storage. There is no implicit terminator.

To measure a pattern first, call `format_length(pattern, ...args)`. It returns `i64 or FormatError`, so two large fields can exceed the range of a single view. Measurement skips padding without allocating or walking a string of that length. Both functions accept [typed variadic arguments](variadic.md) and support forwarding an existing slice of `FormatValue`.

## Fields

Fields consume arguments in order. Only the pattern has special syntax. Braces inside a text argument are copied verbatim.

| Pattern | Value | Output |
| --- | --- | --- |
| `{}` | `FormatValue.Text("λ")` | `λ` |
| `{}` | `FormatValue.Bool(false)` | `false` |
| `{:d}` | `FormatValue.Signed(-42)` | `-42` |
| `{:08x}` | `FormatValue.Unsigned(42)` | `0000002a` |
| `{:06b}` | `FormatValue.Signed(-5)` | `-00101` |
| `[{:3}]` | `FormatValue.Text("λ")` | `[  λ]` |
| `{{}}` | No argument | `{}` |

- `{}` selects the default spelling. Integers use decimal. After `:` give a width, a base or both. The integer bases are `d` (decimal), `x` (lowercase hexadecimal) and `b` (binary).
- A positive decimal width up to 2,147,483,647 right-aligns the field with spaces. Width counts Unicode scalars including a minus sign. A longer value is preserved in full. Display columns and UTF-8 bytes may have different counts.
- A leading zero before a positive width requests integer padding with zeroes after any minus sign. Negative integers always print their sign and magnitude.
- The module supports `str`, `bool`, `i64` and `u64` through their respective variants. Explicitly widen smaller integers. The module does no escaping for JSON, HTML or any other output format.

## Failure contract

The first pass validates the pattern and arguments from left to right. It checks each field's syntax before looking for a value. Extra arguments are reported after the final field. Capacity is checked last. Only a successful pass allows writing. Every error leaves the destination unchanged.

`FormatError.offset` counts scalars from zero in the pattern. `argument` is the zero-based field index, or `-1` if there is no corresponding field. `required` and `available` are `-1` except on a capacity failure.

| `kind` | Evidence |
| --- | --- |
| `Syntax` | Unexpected scalar or opening brace of an unfinished field. A stray closing brace has argument `-1`. |
| `Width` | First overflowing digit or a zero flag without a positive width. |
| `Missing` | Opening brace and index of a field without a value. |
| `Extra` | End of pattern and index of the first unused argument. |
| `Type` | Opening brace and index of a text or boolean value with an integer option. |
| `Capacity` | End of pattern, total required length as `i64` and available view length. |

[The number sorter](../tools/number-sort.plek) uses [enum names](enums.md) and integers to write diagnostic JSON. For arbitrary text use a [JSON string writer](io.md#utf-8-and-json-strings) to escape the value. [The test suite](../tests/format_tests.plek) covers every 16-bit word in three bases, both 64-bit limits, Unicode positions, exact and short subviews and oversized widths. Run `make test-format` for default and D2 builds on a 1 MiB stack. See the [API snapshot](../api/format.api) for public signatures.
