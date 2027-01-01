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

- Both operands must have the same type. A conversion such as `u32(high)` succeeds only if it preserves the value. No conversion silently drops high bits or changes the sign.
- The result of `+`, `-`, `*`, `/` or `%` has the operands' type. Division truncates toward zero. A nonzero remainder has the dividend's sign. Dividing the signed minimum by −1 overflows. Its remainder by −1 is zero. Both operations check zero divisors.
- Comparisons use the declared signedness. Unary minus is checked, including unsigned underflow. Compound assignment evaluates an index once, checks the operation and stores only on success.
- `print` writes every digit. Functions, contracts, record copies, arrays, views, pointers and heap growth preserve all 64 bits. Array indices, `len`, loop bounds and allocation byte counts still use `i32`. Check the value before narrowing a large count.
- Known errors fail during compilation, including in an unreachable branch. For values known only at runtime, the program stops before writing an invalid result. Overflow reports E0201 and a zero divisor reports E0202.

## Literal bases

Use `0x` or `0X` for hexadecimal and `0b` or `0B` for binary. Both cases of A through F work in hexadecimal. The prefix choices follow [C integer constants](https://en.cppreference.com/w/c/language/integer_constant.html). In C Plek a leading zero alone keeps decimal notation, so `09` means nine. An underscore separates two digits of the selected base. A missing digit, a misplaced separator or an invalid digit reports E0004. A minus sign is a separate token.

```c
let mask: u8 = 0b1111_0000
let low: i64 = -0x8000_0000_0000_0000
let high: u64 = 0xFFFF_FFFF_FFFF_FFFF
```

The mathematical value must fit its type. For example, `0xff` fits a `u8` and overflows an `i8`. The base supplies no implicit type or sign change. The same rules apply to [globals and locals](../examples/literals.plek), array lengths, indices, function arguments, contracts and record fields. Zero-filled arrays accept zero in all three bases.

D2 reports `0x1_00` assigned to a `u8` as E0201 with `literal` equal to `"0x1_00"`, `radix` equal to 16, `operands` equal to `[256]` and `required_bits` equal to 9. The original token preserves spelling and separators. The result and operands are exact decimal JSON numbers even for values wider than 64 bits.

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
