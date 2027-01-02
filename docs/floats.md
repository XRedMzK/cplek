# Floating-point values

Use `fp32` for IEEE binary32 and `fp64` for binary64. Both work in parameters, returns, contracts, function values, native and [`repr(C)` records](layout.md), [System V calls and callbacks](ffi.md#integer-and-floating-point-registers), tagged unions, arrays, views and typed heap storage. They occupy four and eight bytes respectively on Linux x86-64.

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

- `+`, `-`, `*`, `/` and `sqrt(x)` execute in the declared format using SSE2, including [packed products](optimization.md#ordered-dot-products) for eligible loops. Each step rounds independently. Expressions retain source order and multiply-add pairs stay separate. Compound assignments follow the same rules. Unary minus flips the sign bit. Remainder and bitwise operators require integers.
- [IEEE arithmetic](https://docs.oracle.com/cd/E19957-01/806-3568/ncg_math.html) includes gradual underflow, positive and negative zero, infinities and NaNs. Arithmetic overflow produces an infinity. `1.0 / -0.0` gives negative infinity. `0.0 / 0.0` and `sqrt(-1.0)` produce NaN. Use `is_finite`, `is_infinite` and `is_nan` to check results or constrain inputs.
- The two zeros compare equal. With a NaN on either side, only `!=` is true. This includes comparisons of a NaN with itself. No arithmetic NaN payload is promised.
- `fp_bits(x)` returns a `u32` or `u64` of the same width. `fp32_from_bits` and `fp64_from_bits` preserve the exact bit pattern, including signed zeros and NaN payloads. Run [the bit example](../examples/fp-bits.plek) with `./plekc run examples/fp-bits.plek`.

## Conversions

Integer-to-float conversions and narrowing to `fp32` use nearest-even rounding. Widening finite `fp32` values to `fp64` is exact. A floating-point value converted to an integer truncates toward zero before a range check. `u8(255.9)` is 255 and `u8(-0.9)` is zero. NaNs, infinities and out-of-range truncated values fail with [E0216](diagnostics/README.md#floating-point-diagnostics). The compiler checks known literal values even in dead code. Arithmetic expressions retain the check at execution time.

See [Goldberg on representation and rounding](https://docs.oracle.com/cd/E19957-01/806-3568/ncg_goldberg.html), [the Intel instruction manuals](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) and the [native checks](../tests/floats.plek). The checks cover every exponent field, both signed zeros, midpoint rounding, subnormals, integer boundaries and stored values.

## Decimal output

`print` chooses the fewest significant decimal digits that round back to the same finite value at its original width. It chooses the nearer candidate when both round back, with an even last digit on a tie. Use `fp32(...)` when reading a printed binary32 value in a context that defaults to binary64.

The notation is fixed for decimal exponents from −4 to 15 and scientific otherwise. Fixed integral values include `.0`. Examples include `-0.0`, `0.1`, `1e-5` and `5e-324`. The special labels `inf`, `-inf` and `nan` are for display. They are not literals. Use `fp_bits` to preserve NaN payloads.

The native formatter uses the [rounding intervals described by Burger and Dybvig](https://legacy.cs.indiana.edu/~dyb/pubs/FP-Printing-PLDI96.pdf). It scales the value and the midpoints to its neighbors to exact integers with a shared decimal point. It then finds the coarsest decimal step that admits a value in this interval. At exact powers of two the lower gap can be smaller. The parity of the significand determines whether the endpoints belong to the interval.

The compiler builds the formatter once per executable that prints floats. Its C Plek source lives in a private unit within [the compiler](../bootstrap/plekc.plek). The formatter uses bounded stack arrays and normal C Plek checks. No external files, locale or foreign library are needed.

## Vector operations

Inspect the [ordered SIMD loop](optimization.md#ordered-dot-products) with `./plekc explain examples/dot.plek`. The existing dot products retain their preconditions. For two-byte weights and binary32 accumulation, see [bfloat16](bfloat16.md).

Run `./plekc run examples/neuron.plek` for a single weighted sum and `./plekc run examples/dense.plek` for two rows. Both examples print `1.25` and `0.0`. The [vector module](../lib/vector.plek) exports functions for both widths. See the [API snapshot](../api/vector.api).

- `dot_fp32(a, b)` requires equal lengths. Multiplication and accumulation use binary32 from left to right, starting with positive zero. The empty dot product is zero. `dot_fp64` uses binary64 throughout.
- `relu_fp32(x)` returns positive zero for nonpositive inputs. Positive inputs and NaNs pass through. The same rules apply to `relu_fp64`.
- `dense_relu_fp32(input, weights, bias, mut out)` takes row-major weights. Each row has `len(input)` elements. Each bias and output corresponds to one row. The layer adds the bias after the dot product, applies ReLU and returns `Ok(rows)`. For zero input columns each score depends only on the bias. `dense_relu_fp64` follows the same contract.
- The dense operations check the weight count in `i64` and then the output length. On failure, `Err(ShapeError)` identifies the buffer and the required and available element counts. Every output cell retains its previous value. The module borrows the buffers for the call and retains no references. There is no shared mutable state or heap allocation.
