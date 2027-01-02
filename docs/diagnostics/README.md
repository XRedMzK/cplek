# Native diagnostics

Use `check` to validate a source file. Each command below intentionally fails with status 1, one JSON object on stderr and empty stdout.

```sh
./plekc check examples/overflow.plek --format=json --diagnostics=D2
./plekc --format=json --diagnostics=D2 < examples/overflow.plek
```

The first command reports the source path. The second uses `<stdin>`. On success, `check` or `build` writes `ok` or `{"ok":true}` to stdout. Without a command or file, a successful compilation writes binary ELF to stdout, even with JSON diagnostics. Redirect it to a new file. Use `check` with no file to validate stdin.

The default format is English text. `--format=json` selects JSON and defaults to D1. Options accept either `=` or a space before the value, in either order. Invalid options return 2. Run `./plekc --help` for usage. The compiler currently reports the first error per invocation.

The [source range rules](source-ranges.md) use one-based Unicode scalar positions. The end is exclusive and uses the original spelling, including escapes. A tab counts as one scalar. An initial UTF-8 BOM is skipped.

## JSON contract

| Level | Fields | Examples |
| --- | --- | --- |
| D0 | Stable `code`, `error` and location | [Mismatch](examples/type-mismatch-D0.json), [overflow](examples/overflow-D0.json) |
| D1 | Adds an English message and applicable expected and received fields | [Mismatch](examples/type-mismatch-D1.json), [overflow](examples/overflow-D1.json) |
| D2 | Adds arithmetic facts, operand declarations or bounds where applicable | [Mismatch](examples/type-mismatch-D2.json), [overflow](examples/overflow-D2.json) |

For [the overflowing addition](../../examples/overflow.plek), the operator is on line 4 at column 19. The `sources` entries point to the declarations of `a` and `b` on lines 2 and 3. Their `operand` indices refer to `[250, 10]`. The exact `result` is 260. Representing it needs 9 unsigned bits. The destination `u8` allows 0 through 255, so `write_blocked` is true.

Use a JSON reader that preserves integer digits. The [64-bit checks](../integers.md#overflow-evidence) can produce an exact product with 128 bits. The [JSON specification, section 6](https://www.rfc-editor.org/rfc/rfc8259#section-6), discusses interoperability limits for readers using binary64. A conversion or out-of-range literal uses operator `=` and one operand. For an overflowing [binary or hexadecimal literal](../integers.md#literal-bases), `radix` is 2 or 16 and `literal` keeps the original digit token. A preceding minus is included in the numeric result. For a decimal literal with more than 1,024 significant digits, the compiler preserves the exact result and emits `required_bits_omitted` in place of the expensive bit count. Zero divisors have no result or bit count. Folded subexpressions do not claim a single source declaration.

## Compile-time assertions

An invalid evaluated length, alignment, width, offset or duplicate explicit enum code can include `constant_expression` at D2. It contains the formula, its value, its source range and references with declaration positions. The compiler visits dependent integer and boolean globals once each, including their original `initializer` text. Negative requests retain their sign.

E0150 reports a cycle among named constants or a dependency on an unfinished size. D2 includes a `cycle` array of names and declaration ranges, repeating the first declaration at the end. The primary range points to the reference that closes the cycle.

E0149 identifies a runtime operand in a [constant declaration expression](../constants.md). D2 adds `expression_start` with the enclosing expression's starting token.

[`static_assert`](../contracts.md#static-assertions) reports E0403 when a constant condition is false. D1 includes the expression and any user-supplied note. D2 adds the last evaluated comparison when present. E0148 reports an unsupported operand such as a runtime parameter. Ordinary type and arithmetic errors keep their specific codes.

## Runtime diagnostics

`build` and `run` carry the selected format and level into generated arithmetic and array checks. For example, save this program as `sum.plek` and execute `./plekc run sum.plek --format=json --diagnostics=D2`.

```c
fn add(a: u8, b: u8) -> u8 {
    return a + b
}

fn main() {
    let total = add(250, 10)
}
```

The check succeeds. Running the program reports E0201 at the plus sign in `add`. The two entries in `sources` now point to the parameters. D2 captures their original values once. The result and bit count are computed on the failing path. The program owns stdout, and `run` forwards its exit status.

For a duplicate name, `previous_declaration` identifies the original binding. For a D2 array or view index failure, `index`, `length` and `declaration` give the attempted index, visible length and original backing declaration. Empty slices have zero length. Some other runtime failures, including stream failures, still report plain text.

For [failed contracts](../contracts.md#locate-a-failed-check), D0 identifies the clause, D1 includes `function` and `contract`, and D2 adds the actual `call` for E0401 or `return_site` for E0402. The caller and the clause can be in different files. When available, [`last_comparison`](../contracts.md#inspect-the-evaluated-comparison) carries the operator location, operand type, exact values or floating-point bits and the comparison result.

## Invalid shift counts

E0213 (`INVALID_SHIFT_COUNT`) points to the operator, including the full span of a compound assignment. D2 gives the left `target` type, `operator`, `bit_width`, `count_type`, `shift_count`, inclusive `min_count` and `max_count`, and `write_blocked`. When both values are known, `operands` contains the left value and the count. If a static check fails with an unknown left value, it omits that pair. An invalid shift never has a `result`.

```c
var n: u64 = 4294967296
fn main() {
    let x: i32 = -9
    x <<= n
}
```

Run with `--format=json --diagnostics=D2`. The count is larger than 31 although its low 32 bits are zero. Changing `var` to `var const` moves the same failure to compile time. See [bitwise operations](../integers.md#bitwise-operations).

## Enum diagnostics

E0132 rejects malformed [enum declarations](../enums.md), including repeated codes and implicit increment overflow. Duplicate names use E0103. E0133 (`UNKNOWN_VARIANT`) points to a misspelled member. E0214 (`INVALID_DISCRIMINANT`) points to a conversion of an invalid `i32`, whether the compiler knew the code or the generated program checked it. At D2 both E0133 and E0214 include `enum`, `enum_declaration` and the complete ordered `variants` array of names and values. E0133 gives the attempted `variant`. E0214 gives the signed `discriminant`.

## Switch diagnostics

E0134 (`INVALID_SWITCH`) rejects an unsupported selector or a non-final default. E0135 (`NON_EXHAUSTIVE_SWITCH`) names the missing alternatives. D1 and D2 provide `selector_type` and an ordered `missing` array containing qualified names, boolean spellings or `"default"`. D2 adds the declaration and legal codes for enum selectors. E0136 (`DUPLICATE_CASE`) points to the repeated label with `previous_declaration` at D1 and D2. E0118 rejects an unreachable default.

## Union diagnostics

E0137 (`INVALID_UNION`) rejects empty declarations, recursive payloads and invalid `is_variant` operands. E0138 (`UNION_ACCESS`) covers direct member access, unbound payloads and catch-all branches. E0139 (`UNKNOWN_ALTERNATIVE`) identifies an unknown name. At D2, E0138, E0139 and incomplete [union switches](../unions.md) include `union`, `union_declaration` and `alternatives` in declaration order. Each alternative gives its name and tag. An alternative with a payload also has a type, offset and size. An attempted member name appears in `variant`.

## Checked results

E0140 (`UNHANDLED_RESULT`) points to the local binding or operation that lost a [checked result](../results.md). At D2, `handling_context` distinguishes an ignored call (`discard`), a `tag_test`, `scope_end`, `return`, `break` or `continue`. `handling_site` locates that exit or use. `union` gives the type pair, `union_declaration` locates the `or` token in the producing signature and `alternatives` describes both payloads. Missing arms use E0135 with `Ok` or `Err` in `missing`.

## Foreign call diagnostics

An [external call](../ffi.md) outside `unsafe` reports E0128. Unsupported declarations and callback mismatches report E0131 (`INVALID_FFI`). For incompatible callback signatures, D1 and D2 include `expected` and `received` in the same spelling used by `plekc api`. D2 also identifies the parameter of the foreign function in `expected_declaration` and the supplied C Plek function in `received_declaration`. When parameter types or mutability differ, `callback_parameter` is the zero-based index of the first mismatch. For a result type or arity mismatch there is no such index. A dynamic loader failure before entry is reported by the host.

## Memory diagnostics

When a fixed array alone exceeds the 256 MiB byte limit, E0121 points to the length. D2 includes `requested_elements`, `element_bytes`, `max_elements` and `byte_limit`. The stride includes record padding. The compiler checks the count before multiplication. E0305 covers a combined frame or global area that exceeds the budget. E0206 covers a valid frame that exceeds the runtime stack budget.

The [memory module](../memory.md) reports E0129 for invalid ownership, initialization, unsupported shared elements or resizing shared storage. Calling `fork_process` or `wait_process` outside `unsafe` reports E0128. E0207 identifies a null access, E0208 a use after release, E0209 a double release, E0210 an invalid byte count and E0211 a failed unmap. In D2 each E0207–E0211 report includes `allocation` with the owner's name, source location, element type and size. E0208 and E0209 also identify the executed `free` in `released_at`. E0210 includes the exact signed `requested_bytes`. D0 and D1 omit these fields. A normal bounds violation uses E0204.

## Maintaining the examples

Run `make update-diagnostics`, review the diff and run `make test`. The [native fixture tool](../../tests/diagnostics.plek) runs the public binary and verifies each requested [schema level](error.schema.json) and the example's facts before writing files. CI checks the examples against fresh output. For D2, the schema rejects E0201 reports that omit the arithmetic data.

## Floating-point diagnostics

E0215 (`FLOAT_LITERAL_RANGE`) reports a decimal literal that rounds to infinity. D2 includes its spelling with sign, target type, rounding rule and a decimal string describing the largest finite magnitude.

E0216 (`FLOAT_TO_INTEGER`) reports an invalid [floating-point conversion](../floats.md#conversions). The literal checker and generated code use the same fields at D2. `source_type` and `raw_bits` preserve the complete input, including a non-finite value. `target_type`, `lower_bound`, `upper_bound`, `rounding` and `store_performed` describe the rejected conversion. Interpret `raw_bits` as an unsigned integer of the source width. A JSON reader that converts all numbers to binary64 can lose low bits. When available, `sources` identifies the operand declaration.

## Alignment diagnostics

E0130 (`INVALID_LAYOUT`) identifies invalid [alignment requests](../layout.md#explicit-alignment). For a numeric request outside the permitted range or with multiple bits set, D2 adds `requested_alignment`, `minimum_alignment` and `maximum_alignment`, in bytes. For a field, D1 and D2 include its name. For example, `time: u64 align(4)` requires at least eight bytes of alignment on this target.

## Memory access diagnostics

E0141 (`INVALID_VOLATILE`) and E0142 (`INVALID_ATOMIC`) identify invalid storage types or accesses that lose a binding's guarantees. E0143 (`INVALID_MEMORY_ORDER`) reports an unsupported [order or order combination](../atomics.md#memory-order). D1 and D2 provide `expected` and `received`. Checked atomic addition and subtraction keep the normal E0201 fields at D2, including `operands`, the exact `result` and `write_blocked`.

## Variadic calls

E0144 (`INVALID_VARIADIC`) reports an invalid [typed variadic declaration or list](../variadic.md). A mismatched element reports E0102. D2 includes `argument_index` in the complete call and `variadic_index` in the trailing list, both zero-based. For direct calls, `parameter` gives the name and source location of the variadic declaration. A function value can have multiple compatible targets, so an indirect call has no single named parameter to report.

Unsupported trailing types in a [variadic import](../ffi.md#variadic-imports) report E0131. D1 and D2 identify the required value category and the received type. D2 also reports `argument_index` and `variadic_index`. For a rejected pointer target, the type refers to the pointee.

## Array initializers

E0145 (`ARRAY_LENGTH_MISMATCH`) identifies an incomplete or oversized [initializer list](../reviewable-code.md#initializing-arrays). The primary location is the closing brace for a short list and the first excess element for a long one. D2 gives the declaration in `array`, the zero-based `element_index` and both `expected_elements` and `received_elements`. The required `constant_expression` identifies the source of the length. In the [network example](../../examples/model.plek), changing `HIDDEN` from 4 to 5 shows how `WEIGHTS` became 25, while the list still has 20 entries. An element with the wrong type or a constant overflow keeps its own diagnostic code and includes this list context at D2.

## Bit-fields

E0146 (`INVALID_BIT_FIELD`) reports an invalid [bit-field declaration or address](../layout.md#bit-fields). D2 includes `requested_width`, `min_width` and `max_width` for a literal outside the allowed width range. A rejected explicit position includes `requested_bit_offset`, `first_free_bit` and `unit_bits` so the caller can distinguish overlap from a field crossing its aligned unit.

E0217 (`BIT_FIELD_RANGE`) identifies a value that fits the declared type but cannot fit the stored bit width. Known failures are rejected while compiling. Other writes are checked at runtime. D2 gives the field and its declaration, the declared `target` type, `bit_offset` within its immediate record, `bit_width`, `min`, `max`, `value` and `write_blocked: true`. For `delta: i8 bits(4)`, assigning −9 reports limits −8 and 7. A value that already overflows the declared integer type still reports E0201.

E0147 (`INVALID_BIT_RECORD`) reports an incompatible record for [`pack_bits` or `unpack_bits`](../layout.md#converting-a-record-to-an-unsigned-word). D2 identifies the rejected record type and size in bytes. For a supported size with an ordinary member the diagnostic also identifies that field. A word of the wrong signedness or width reports E0102.
