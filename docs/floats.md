# Floating-point values

Use `fp32` for IEEE binary32 and `fp64` for binary64. Both work in parameters, returns, contracts, function values, native records, tagged unions, arrays, views and typed heap storage. They occupy four and eight bytes respectively on Linux x86-64.

```c
#import from [standard] *

fn scale(x: fp32, gain: fp32) -> fp32
    requires is_finite(x) && is_finite(gain)
{
    return x * gain
}

fn main() {
    let weight: fp32 = 7.5e-1
    let score = scale(2.0, weight)
    print(score == 1.5)
    print(fp_bits(score))
}
```

## Reading numbers

Use digits on each side of the decimal point. An optional exponent uses `e` or `E`, an optional sign and at least one decimal digit. Underscores separate digits in each part. `1_000.0`, `1e3` and `10.0e+0_2` represent the same number. `0..n` remains a half-open range.

A fractional or exponent literal defaults to `fp64`. A type annotation, parameter, explicit conversion or adjacent operand can supply the width. Whole decimal literals can take a floating-point context. Integer bindings and floating-point bindings of different widths require an explicit conversion. Annotate boundaries and use `fp32(0.1)` to request a specific width when inference would be ambiguous.

Conversion rounds directly to the target width, nearest with ties to even. For example, `fp32(1.00000005960464477539062500001)` rounds above one. Converting that decimal through a stored `fp64` would lose the tiny excess above the midpoint. The compiler extracts the binary significand by integer division of a decimal rational. It keeps 800 significant digits and a nonzero-tail flag, exceeding the [768 digits needed to distinguish binary64 midpoints](https://www.math.cmu.edu/~wes/trellis/dec2flt-viewer/generation-0002/nodes/ParserAccumulatedRounding.html). A literal that rounds to infinity reports E0215. Very small numbers can round to signed zero.

## Operations

- `+`, `-`, `*`, `/` and `sqrt(x)` execute in the declared format using scalar SSE2. Each step rounds independently. Expressions retain source order and multiply-add pairs stay separate. Compound assignments follow the same rules. Unary minus flips the sign bit. Remainder and bitwise operators require integers.
- [IEEE arithmetic](https://docs.oracle.com/cd/E19957-01/806-3568/ncg_math.html) includes gradual underflow, positive and negative zero, infinities and NaNs. Arithmetic overflow produces an infinity. `1.0 / -0.0` gives negative infinity. `0.0 / 0.0` and `sqrt(-1.0)` produce NaN. Use `is_finite`, `is_infinite` and `is_nan` to check results or constrain inputs.
- The two zeros compare equal. With a NaN on either side, only `!=` is true. This includes comparisons of a NaN with itself. No arithmetic NaN payload is promised.
- `fp_bits(x)` returns a `u32` or `u64` of the same width. `fp32_from_bits` and `fp64_from_bits` preserve the exact bit pattern, including signed zeros and NaN payloads. Run [the bit example](../examples/fp-bits.plek) with `./plekc run examples/fp-bits.plek`.

## Conversions

Integer-to-float conversions and narrowing to `fp32` use nearest-even rounding. Widening finite `fp32` values to `fp64` is exact. A floating-point value converted to an integer truncates toward zero before a range check. `u8(255.9)` is 255 and `u8(-0.9)` is zero. NaNs, infinities and out-of-range truncated values fail with [E0216](diagnostics/README.md#floating-point-diagnostics). The compiler checks known literal values even in dead code. Arithmetic expressions retain the check at execution time.

See [Goldberg on representation and rounding](https://docs.oracle.com/cd/E19957-01/806-3568/ncg_goldberg.html), [the Intel instruction manuals](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) and the [native checks](../tests/floats.plek). The checks cover every exponent field, both signed zeros, midpoint rounding, subnormals, integer boundaries and stored values.
