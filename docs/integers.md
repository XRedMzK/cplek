# Checked integers

Run `./plekc run examples/wide.plek` to sum three byte counts in a `view u64`. The [example](../examples/wide.plek) prints `12884901889`.

| Bits | Signed | Unsigned | Element bytes |
| --- | --- | --- | --- |
| 8 | `i8` | `u8` | 1 |
| 16 | `i16` | `u16` | 2 |
| 32 | `i32` | `u32` | 4 |
| 64 | `i64` | `u64` | 8 |

An unsigned N-bit type covers 0 through 2ⁿ − 1. Its signed counterpart covers −2ⁿ⁻¹ through 2ⁿ⁻¹ − 1. Numeric literals are decimal and accept underscores between digits. A binding, parameter, return or typed operand supplies the context. An unconstrained literal defaults to `i32`. Make a type explicit with a conversion when inference would be ambiguous.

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
