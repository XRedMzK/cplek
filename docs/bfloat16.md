# Compact neural network weights

[Run the example](../examples/bfloat16.plek) with `./plekc run examples/bfloat16.plek`. Four weights use 8 bytes. The first weight rounds from `0.751` to `0.75`. For input `[2.0, 1.0]` the two outputs are `1.25` and `0.0`. The example keeps both arrays to demonstrate conversion. An application can load 16-bit words directly and keep just the compact weights.

```c
#import from [standard] *
#import from "../lib/bfloat16.plek" *
#import from "../lib/vector.plek" *

fn main() {
    let weights: BFloat16[2] = {bf16_from_bits(0x3f40), bf16_from_bits(0x3e80)}
    let input: fp32[2] = {2.0, 1.0}
    print(dot_bf16(input, weights))
}
```

This dot product is `1.75`. The [bfloat16 module](../lib/bfloat16.plek) defines a two-byte record with one sign bit, eight exponent bits and seven fraction bits. It has the same exponent bias as `fp32`. The [bit-field layout](layout.md#bit-fields) is visible in `./plekc api lib/bfloat16.plek --format=json`. The module checks these positions with [static assertions](contracts.md#static-assertions) when imported. All conversions are ordinary C Plek code. The module needs no special processor support.

## Conversion rules

| Function | Contract |
| --- | --- |
| `bf16_from_bits(bits)` and `bf16_bits(value)` | Convert between `u16` and `BFloat16` without changing any bit, including signaling NaN payloads. |
| `bf16_to_fp32(value)` | Place the original word in the high half of the `fp32` encoding and clear its low 16 bits. |
| `bf16_from_fp32(value)` | Round finite values to nearest, breaking ties toward the encoding with an even low bit. Overflow becomes signed infinity. Both zero signs and infinities survive. |
| `bf16_encode(input, mut out)` and `bf16_decode(input, mut out)` | Convert equally sized views. Unequal lengths fail the precondition before the first write. Empty views are valid. |

Narrowing a NaN preserves the sign and the top seven fraction bits, then sets the quiet bit. This keeps `0x7f800001` a NaN even though the entire input payload lies in the discarded bits. Use the raw word functions to preserve signaling encodings.

Gradual underflow retains subnormal values down to 2⁻¹³³. The exact midpoint between zero and that value rounds to zero. This choice follows the subnormal behavior described in the [RISC-V BF16 specification](https://docs.riscv.org/reference/isa/v20250508/unpriv/bfloat16.html). Other systems can differ. [Cloud TPU conversions](https://docs.cloud.google.com/tpu/docs/bfloat16) flush subnormals to zero. When transferring a model, check the conversion rule used by its producer.

## Arithmetic and errors

A [study of bfloat16 in deep learning](https://arxiv.org/abs/1905.12322) explores the trade-off between precision and storage. C Plek makes the choice explicit at each weight conversion. In the [vector module](../lib/vector.plek), `dot_bf16(input, weights)` expands one weight at a time. Products and left-to-right additions use `fp32`, starting from positive zero. The input and weights must have equal lengths. The loop is scalar. Only the stored weights take half as much space as `fp32`. Accuracy and execution time depend on the workload.

`dense_relu_bf16(input, weights, bias, mut out)` takes row-major weights and `fp32` inputs, biases and outputs. The [shape and activation rules](floats.md#vector-operations) match `dense_relu_fp32`. On `Err(ShapeError)` the output stays untouched. The functions borrow caller storage for the call and allocate no heap memory.

## Fixed-size model

Run `./plekc run examples/model.plek` for [two consecutive layers](../examples/model.plek). The first matrix contains 4 × 3 weights and the second contains 2 × 4. The two slices share a single 64-byte-aligned array. The compiler checks that the 20 source values match the declared shape. Their bfloat16 representation occupies 40 bytes. This count excludes the fp32 source, activations, biases and any alignment padding.

The input `[3, -2, 1]` produces hidden activations `[2, 3, 0, 1]`. The program prints `40`, `1.0` and `2.5` on separate lines. Change the private dimensions to see the array length or byte-budget check fail. For example, set `HIDDEN` to 5 in a copy beside the original. Running `./plekc check examples/copy.plek --format=json --diagnostics=D2` reports 25 required entries and 20 supplied, with the original formula for `WEIGHTS` and all five named dimensions. Use `./plekc api examples/model.plek --format=json` to inspect the public byte count and the original expression.

Run `make test-bfloat16` for the [independent checks](../tests/bfloat16_tests.plek). Every high word is combined with six low words covering exact values, neighbors and halfway cases. Twelve boundary words are also paired with every possible low word. The reference compares distances with integer arithmetic. The suite also checks slice boundaries, NaNs, a sum that loses precision with a 16-bit accumulator, and 257 pairs of inference scores.
