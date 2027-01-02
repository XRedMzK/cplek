# Testing C Plek with C Plek

Run `make test` from the repository root on Linux x86-64. The native seed, compiler stages and test executables all run with `PATH=/nonexistent`. A private working directory isolates per-test output.

| Command | Coverage |
| --- | --- |
| `make bootstrap` | Verify the seed and compare stages 1, 2 and 3. |
| `make list-suites` | List the suite names registered in the native compiler test runner. |
| `make test-suite SUITE=constants` | Run a single named suite with its own inputs and schema. |
| `make test-native` | Compile and run independent programs, malformed inputs, JSON reports and a changed compiler. |
| `make test-sort` | Check all eight sorts with default diagnostics and D2 under a 1 MiB stack. Also runs under `make test-native`. |
| `make test-vector` | Compare ordered SIMD and scalar arithmetic for both widths. |
| `make test-bfloat16` | Check [all 65,536 encodings](bfloat16_tests.plek), rounding boundaries, subviews and inference in default and D2 builds. |
| `make test-format` | Check [format patterns, argument types and output capacity](format_tests.plek). |
| `make test-cstr` | Exercise [NUL-terminated buffers](cstr_tests.plek) across the Unicode scalar range. |
| `make test-packages` | Run both contributed [package suites](packages.plek), demos, invalid input checks and a postcondition mutation. Also runs under `make test-native`. |
| `make test-limits` | Test recursion under a 1 MiB stack limit and [allocation failures and cleanup](small-heap.plek) under a 32 MiB address-space limit. Force [partial writes](file-limit.plek) with a kernel file-size limit. |
| `make test SEED=/path/to/plekc` | Repeat with another trusted native seed. |
| `make update-diagnostics` | Regenerate six native JSON reports and validate them. |
| `make check-api` | Compare the text, decimal, input, sorting, vector, bfloat16, formatting, cstr and io snapshots with their reviewed baselines using [the native checker](../tools/api-check.plek). |

## Running a single compiler suite

```sh
make -s list-suites
make -s test-suite SUITE=contracts
make -s test-suite SUITE=diagnostics
```

Names are exact. `make test-suite` fails for an empty or unknown name. The runner also fails if the selected suite executes zero checks. The summary for a selected suite excludes shared setup checks. `make test` and `make test-native` always run the full set, including the independent library and package targets, even if `SUITE` is set.

Register a compiler suite once in [native.plek](native.plek) with a name and a function of type `fn()`. Put any additional setup in the suite itself so it can run alone. The regular CI run checks the list, a successful selection and invalid selections.

## Coverage

The runners [native.plek](native.plek), [small-stack.plek](small-stack.plek), [small-heap.plek](small-heap.plek) and [update.plek](update.plek) import their own dependencies. Make builds each entry file directly. [Module tests](modules.plek) cover nested imports, aliasing, independent file scopes, cycles, deterministic builds and cross-file diagnostic positions.

The [floating-point tests](floats.plek) exercise direct rounding at both widths, special values, storage, casts and diagnostics. The [vector tests](vector_tests.plek) compile the values printed by a separate program, check the exact bits for all 2,302 finite exponent fields across both formats, and verify dense layers with unchanged output on shape errors.

The [sorting tests](sort_tests.plek) use a rank calculation independent of every implementation. They cover all 3,280 arrays of up to seven ternary values, tagged equal keys, signed limits, pseudorandom data, short scratch, slice sentinels and two 65,536-item stress cases. The [tool tests](sort_cli.plek) check invalid input, exact error offsets, stream termination, growth and reversed output.

[Bit-field tests](bit_fields.plek) check storage classes, signed limits, adjacent field updates, invalid writes and D2 evidence. They also check explicit positions. The [packed-word tests](packed_words.plek) exhaust the 8-bit and 16-bit carriers, including unused bits.

The [nested record tests](nested.plek) exercise deep projections, checked size limits and by-value contracts. The [function value tests](functions.plek) cover nested signatures, target selection, cross-module dispatch, argument snapshots, transitive borrows and mandatory result handling.

The [foreign call tests](ffi.plek) require glibc and `/lib64/ld-linux-x86-64.so.2` on the test host. The runner writes its own independent test library in the private directory and passes the search path only to that child. It checks all six integer and eight floating-point argument registers, bank rollback, mixed and nested records, callback rounding, stack slots, alignment, narrow returns, by-value record spills and hidden result pointers. It also checks callbacks with deliberately changed register values, nested calls, depth limits, cross-module diagnostics and a real `qsort` call. The small-stack suite verifies that callback frames share the original budget. Bootstrap and ordinary programs keep the two-segment static ELF check.

The [UTF-8 suite](utf8_tests.plek) compares every valid scalar against an independent encoder and parses its JSON strings. Invalid input beyond the first buffer must leave the descriptor untouched. The file limit also checks byte counts for a partial multibyte character.

The [I/O suite](io_tests.plek) checks byte slices, permission errors, early EOF and calls interrupted before and after a short transfer. The [file limit test](file-limit.plek) compares the actual file contents with the reported prefix after EFBIG.

The [constant expression suite](constants.plek) compares 256 table entries per integer type against native arithmetic with runtime inputs. The inputs cover every `i8` and `u8` value, plus 128 values at either end of each wider type. The suite runs the generated programs in default and D2 modes. It also checks layout dependencies, cycle paths, API output and the [two-layer example](../examples/model.plek).

The [static assertion tests](static_assertions.plek) compare executable bytes in ordinary and D2 builds. They generate 64 independent layout checks and verify failed assertions inside imports, dead branches and unused functions. A rejected build must preserve an existing output file.

The [conversion tests](conversions.plek) check both operand orders, casts after integer and floating-point operations, effects in calls and indices, shift counts and D2 errors at the operation or the conversion.

The [contract tests](contract_reports.plek) check the failing clause and active call or return through the public JSON flags. They cover separate files, indirect calls, recursion, a reused foreign callback, aligned locals, multiple returns and errors inside the predicate.

The [file driver tests](driver.plek) exercise executable output, source protection, argument forwarding, exit status, runtime arithmetic reports and a self-rebuild with D2 enabled. A second D2 compiler exceeds 1 MiB and rebuilds the exact original compiler. An image over the 4 MiB limit must fail before replacing an existing file.

The [snapshot tests](api_tests.plek) exercise text and JSON exports, visibility, deterministic formatting, contract changes and review reports. The [text library tests](text_tests.plek) cover line recovery, malformed UTF-8 and signed decimal boundaries.

Run `make test-vector` to compare the library with an [independent scalar implementation](../tools/scalar-vector.plek). [Reference cases](vector_reference.plek) check result bits across both widths, shifted starts, subnormals, zeros, infinities, NaNs, separately rounded products and dense ReLU outputs. The default and D2 binaries run under a 1 MiB stack. The [benchmark](../tools/vector-bench.plek) checks every result, and CI verifies that only the library loops select SIMD.

[Variadic tests](variadic.plek) check list construction, record snapshots, forwarding, invalid lifetimes and complete D2 source locations. A generated 4,096-argument call checks the count and packed stride.

[SIMD tests](simd.plek) verify every byte of the reported packed loops in a D2 build, including unaligned reads and scalar additions. They exercise all tail lengths and check that a weaker precondition still gives a bounds error.

[Optimization tests](explain.plek) compare the raw shift bytes in a fresh build against the offset returned by `plekc explain`. They keep unproven indices, signed rounding, zero divisors and side effects under independent checks.

[Worker tests](workers.plek) run four Linux child processes against shared counters in default and D2 builds. They check publication before waiting, retry counts, child statuses, private mappings and the exact byte left after an overflowing update. The test environment must allow `fork`, `wait4` and anonymous shared mappings.

[Atomic tests](atomic_tests.plek) cover all pairs of signed and unsigned bytes, the 25 compare-exchange order pairs, wider limits, blocked writes and native instruction sequences. [Volatile tests](volatile_tests.plek) check access order, type and permission failures, and machine instructions for each scalar width. [Alignment tests](alignment.plek) exercise actual addresses from one byte to one page, recursive frames, nested payloads, array strides and heap resizing. [Layout tests](layout_tests.plek) check every field offset, alignment and stride in 256 combinations of integer widths. They check the largest permitted fixed array and the first rejected size for 1, 2, 4 and 8 byte elements, plus a padded record with a count that would overflow an unchecked size calculation. [Bitwise tests](bits.plek) compare every pair of signed and unsigned bytes against arithmetic formulas, cover every legal byte shift and check wider values both at compile time and on the CPU. [Literal tests](literals.plek) generate both non-decimal spellings for every byte and check exact D2 values beyond 64 bits. [Integer tests](wide.plek) compare constant arithmetic with native execution and check exact D2 overflow data up to 128 bits. The [native suite](native.plek) compiles [programs](programs/) and inspects output, exit codes, locations and ELF headers. [Negative cases](rejections.plek) require a specific code and empty stdout. [Diagnostic tests](diagnostics.plek) mutate reports and validate the [JSON schema](../docs/diagnostics/error.schema.json) using [the parser](json.plek) and [validator](schema.plek).

Every diagnostic level is selected by passing flags to the public `./plekc` binary. The suite also runs the exact stdin command `./plekc --format=json --diagnostics=D2`. Both the tests and `make update-diagnostics` assert the expected arithmetic facts and binding locations independently before comparing or refreshing fixtures.

Add a small independent program or a targeted check. For a negative test, verify a stable diagnostic identifier. For execution errors, verify that earlier side effects occurred exactly once and later operations were skipped. The runner reports the group and failing assertion number.
