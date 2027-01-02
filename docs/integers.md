# Checked integers

Run `./plekc run examples/wide.plek` to sum three byte counts in a `view u64`. The [example](../examples/wide.plek) prints `12884901889`.

| Bits | Signed | Unsigned | Element bytes |
| --- | --- | --- | --- |
| 8 | `i8` | `u8` | 1 |
| 16 | `i16` | `u16` | 2 |
| 32 | `i32` | `u32` | 4 |
| 64 | `i64` | `u64` | 8 |

An unsigned N-bit type covers 0 through 2ⁿ − 1. Its signed counterpart covers −2ⁿ⁻¹ through 2ⁿ⁻¹ − 1. Integer literals accept decimal, binary and hexadecimal digits. A binding, parameter, return or typed operand supplies the context. An unconstrained literal defaults to `i32`. Make a type explicit with a conversion when inference would be ambiguous.

```c
let limit: u64 = 18_446_744_073_709_551_615
let offset: i64 = -9_223_372_036_854_775_808
let high = limit / 4_294_967_296
let count = u32(high)
```

- Arithmetic and bitwise AND, OR and XOR require the same type on both sides. Shift counts can have a different integer type. A conversion such as `u32(high)` succeeds only if it preserves the value. No conversion silently drops high bits or changes the sign.
- The result of `+`, `-`, `*`, `/` or `%` has the operands' type. Division truncates toward zero. A nonzero remainder has the dividend's sign. Dividing the signed minimum by −1 overflows. Its remainder by −1 is zero. Both operations check zero divisors.
- Comparisons use the declared signedness. Unary minus is checked, including unsigned underflow. Compound assignment evaluates an index once, checks the operation and stores only on success.
- `print` writes every digit. Functions, contracts, record copies, arrays, views, pointers and heap growth preserve all 64 bits. Array indices, `len`, loop bounds and allocation byte counts still use `i32`. Check the value before narrowing a large count.
- Known errors fail during compilation, including in an unreachable branch. For values known only at runtime, the program stops before writing an invalid result. Overflow reports E0201 and a zero divisor reports E0202.

## Expressions inside conversions

A checked conversion applies to the result of the expression. If an arithmetic expression starts with a literal and reaches a typed operand, the operand supplies the calculation type. For example, with `i: i32`, `u8(255 - i)` subtracts in `i32` and then checks whether the answer fits a byte. A negative `i` can cause a conversion error. In contrast, with `n: u8`, `i64(1 + n)` can overflow at the addition before widening. D2 identifies the failing operation as `=` or `+` respectively.

```c
let i: i32 = 3
let byte_value = u8(255 - i)
let centered = fp32(128 - i)
let truncated = fp32(1 / i)
let fractional = fp32(1) / fp32(i)
```

Here `truncated` is `0.0` because integer division ran first. `fractional` is about `0.33333334`. Typed operands still have to agree. A real literal cannot participate in integer subtraction without an explicit conversion.

The native compiler looks past a prefix of literals, parentheses and arithmetic operators to a typed name, explicit cast, call, length or layout query. It does not evaluate calls or indices to learn their types. A shift count never selects the width of the shifted value. If no such operand supplies a type, the conversion keeps its literal context, including `u64(18446744073709551615)`, `u64(1 << 63)` and `fp32(1 / 2)`. For more complex expressions, make the calculation type explicit on an operand.

## Literal bases

Use `0x` or `0X` for hexadecimal and `0b` or `0B` for binary. Both cases of A through F work in hexadecimal. The prefix choices follow [C integer constants](https://en.cppreference.com/w/c/language/integer_constant.html). In C Plek a leading zero alone keeps decimal notation, so `09` means nine. An underscore separates two digits of the selected base. A missing digit, a misplaced separator or an invalid digit reports E0004. A minus sign is a separate token.

```c
let mask: u8 = 0b1111_0000
let low: i64 = -0x8000_0000_0000_0000
let high: u64 = 0xFFFF_FFFF_FFFF_FFFF
```

The mathematical value must fit its type. For example, `0xff` fits a `u8` and overflows an `i8`. The base supplies no implicit type or sign change. The same rules apply to [globals and locals](../examples/literals.plek), array lengths, indices, function arguments, contracts and record fields. Zero-filled arrays accept zero in all three bases.

D2 reports `0x1_00` assigned to a `u8` as E0201 with `literal` equal to `"0x1_00"`, `radix` equal to 16, `operands` equal to `[256]` and `required_bits` equal to 9. The original token preserves spelling and separators. The result and operands are exact decimal JSON numbers even for values wider than 64 bits.

## Bitwise operations

Run `./plekc run examples/bits.plek`. The [example](../examples/bits.plek) packs red, green and blue into a `u32`, extracts each channel and changes individual flags. The output is `1193046`, `18`, `52`, `86` and `9`.

```c
let pixel: u32 = 0x12_34_56
let green = u8((pixel >> 8) & 0xFF)
let flags: u8 = 0b0010
flags |= 0b1000
flags ^= 0b0001
flags &= ~0b0010
```

| Expression | Result |
| --- | --- |
| `~x` | Invert exactly the bits of `x`. |
| `x & y` | Keep bits set in both operands. |
| `x \| y` | Keep bits set in either operand. |
| `x ^ y` | Keep bits set in exactly one operand. |
| `x << n` | Shift left by `n`, insert zeros and discard high bits outside the type. |
| `x >> n` | Shift right by `n`. Insert zeros for unsigned values and repeat the sign bit for signed values. |

The result keeps the left operand's width and signedness. Signed integers use two's complement. Shifts select bits, so left shift may discard high bits even though multiplication checks overflow. For example, `u8(128) << 1` is zero. Signed right shift rounds toward negative infinity. Thus `-9 >> 3` is −2 and `-9 / 8` is −1. The signed and unsigned right shifts follow the [Rust operator reference](https://doc.rust-lang.org/reference/expressions/operator-expr.html#arithmetic-and-logical-binary-operators).

For an N-bit value the count must be an integer from zero through N − 1. Its full value is checked before executing the instruction, even when it is wider than the shifted operand. A known invalid count reports [E0213](diagnostics/README.md#invalid-shift-counts) at compile time. Dynamic failures stop execution before the store. A bare count defaults to `i32`. Index expressions in `&=`, `|=`, `^=`, `<<=` and `>>=` are evaluated once, before the right side.

## Operator precedence

The following groups run from tightest to loosest. Binary operators of equal precedence associate to the left. Parentheses override grouping. Bitwise operators bind more tightly than comparisons, as in the [Python precedence table](https://docs.python.org/3/reference/expressions.html#operator-precedence). In `flags & mask != 0` the mask is applied first.

1. Prefix `~`, `!`, unary `-` and pointer dereference `*`
2. `*`, `/`, `%`
3. `+`, `-`
4. `<<`, `>>`
5. `&`
6. `^`
7. `|`
8. `<`, `<=`, `>`, `>=`
9. `==`, `!=`
10. `&&`
11. `||`

`&` at the start of a pointer binding or argument still takes an address. `!`, `&&` and `||` operate on booleans. The binary logical operators short-circuit. Both sides of an integer bitwise operation are evaluated.

## Overflow evidence

To test the generated code, save the following as `product.plek` and run `./plekc run product.plek --format=json --diagnostics=D2`. Then change `var` to `var const` and use `check` to test constant evaluation.

```c
var x: u64 = 18446744073709551615
fn main() {
    let squared = x * x
}
```

Both reports contain two operands equal to `18446744073709551615`, a result of `340282366920938463426481119284349108225` and `required_bits` of 128. Preserve JSON integers exactly when consuming [D2](diagnostics/README.md). A signed result includes the sign bit in its required width.

The pinned compiler can represent each operand as two 32-bit words. Its evaluator checks the mathematical result using decimal digits. The runtime captures each operand once and reconstructs failed results with two 64-bit registers. See the [Intel instruction reference](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) for the full-width multiply and divide operations. The [native differential tests](../tests/wide.plek) compare these independent paths and use fixed decimal answers for overflows.
