# Constant expressions

Use `var const` to give a value a name, type and source location. The same checked arithmetic applies when the compiler initializes mutable globals, array fills and lists, record fields, bit-fields and union payloads.

```c
#import from [standard] *
#import from <st-memory> *

private var const CHANNELS: i32 = 3
var const ROW_BYTES: i32 = CHANNELS * sizeof(u16)
var const FITS: bool = ROW_BYTES <= 8
var masks: u8[2] = {u8((1 << CHANNELS) - 1), ~u8(0)}

static_assert(FITS)
fn main() { print(ROW_BYTES) }
```

This program prints `6`. The compiler stores the calculated values in the executable. It emits no runtime multiplication, shift or division for their initializers.

## What qualifies

Use [checked integers](integers.md), booleans, enum values, explicit conversions, `len` of a fixed array and [layout queries](layout.md). A reference must resolve to a known immutable scalar. Use `<st-memory>` for layout queries and `[standard]` or `<st-bool>` for booleans. Every operand is checked, including the skipped side of a logical operation. A mutable variable, function call or view length cannot supply a compile-time value. Floating-point, character and string globals still take literals.

Overflow, division by zero, invalid shifts and invalid enum codes retain their ordinary diagnostics. E0149 identifies an operand that needs runtime evaluation. At D2, `expression_start` points to the first token of its enclosing constant expression. A [static assertion](contracts.md#static-assertions) uses the same evaluator and retains E0148 for unsupported expressions.

## Declaration order

A file-scope `var const` with an explicit integer or boolean type can refer to another such constant below it in the same file. Each value is checked once and shared by later references. Storage and startup writes keep their source order. The [module rules](modules.md) apply to imported constants. A public constant can depend on a private one without exposing that name to importers.

```c
var const ELEMENTS: i32 = ROWS * COLS
private var const COLS: i32 = 8
private var const ROWS: i32 = 4
```

The compiler resolves a name when the first expression needs its value. Declare arrays, enum types, enum-valued bindings and record types before their first use. Local bindings still follow statement order. Nested evaluation shares the parser's limit of 128 levels. A cycle reports E0150 at the reference that closes the loop, even if it is in the skipped branch of a boolean expression.

## Reviewing changes

`plekc api` prints `var const ROW_BYTES: i32 = 6`. Changing `CHANNELS` to `4` changes that public signature even though the text of the public declaration stays the same. Use `plekc api FILE --format=json` to see the expression, range, type and value together.

[WG14 N3018](https://www.open-std.org/JTC1/sc22/wg14/www/docs/n3018.htm) discusses typed constant objects in C. C Plek uses its existing `var const` syntax and checks intermediate values against their declared types.
