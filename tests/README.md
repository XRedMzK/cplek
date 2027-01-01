# Testing C Plek with C Plek

Use Linux x86-64, GNU Make, a POSIX shell and common Linux utilities including `cmp`, `mktemp` and `timeout`. The Makefile builds [the standalone compiler](../bootstrap/plekc.plek), concatenates the test sources for each entry point and compiles them to native executables. Each suite runs in a fresh temporary directory. The [runner](support.plek) opens files, launches each child, checks results and fails with a nonzero exit code. File and process operations are part of the standalone [st-system module](../docs/bootstrap.md#linux-file-and-process-operations).

| Command | Coverage |
| --- | --- |
| `make test-native SEED=/absolute/path/to/plekc-native` | Rebuild and test the standalone compiler without a C toolchain. Use a trusted v0.4.0 or v0.5.0 seed. |
| `make test-native` | Start from the full compiler and run the same standalone suite. |
| `make test-full` | Test the full CLI, both of its backends and diagnostics. Requires a C23 compiler and Clang. |
| `make test` | Run both suites. CI repeats this with Clang 21, GCC 15 and sanitizers on the full compiler. |
| `make update-diagnostics` | Regenerate the six documented reports. Review the diff before committing it. |

## Where to add a test

- [native.plek](native.plek) checks the fixed point, a modified compiler, independent programs, runtime failures and malformed inputs. Use [programs/](programs/) for readable, reusable examples.
- [compiler.plek](compiler.plek) checks the CLI, imports, expression evaluation, Unicode, buffers and error locations. [arithmetic.plek](arithmetic.plek) and [contracts.plek](contracts.plek) cover numeric and contract semantics.
- [backend.plek](backend.plek) compares the C and direct native backends of the full compiler. It also checks output preservation, reproducibility and rejection of unsupported features.
- [diagnostics.plek](diagnostics.plek) tests documented examples and mutates reports. [json.plek](json.plek) reads the diagnostic JSON dialect, including arbitrary-length integer tokens. [schema.plek](schema.plek) interprets the project's schema vocabulary. Extend the reader or evaluator when the diagnostic format grows.

For a new standalone case, add a group inside `language_tests` or call a new test function from `main` in [native.plek](native.plek).

```c
begin("integer division truncates toward zero")
program("#import from [standard] *\nfn main() { print(-7 / 3) }", "-2\n")
```

The group count describes related scenarios. The assertion count includes individual byte and ELF field comparisons. A failure identifies the group, check number and failed condition. Unexpected child exits also include stderr. To inspect the exact source the compiler saw, open `build/test-native.plek` or `build/test-full.plek`.
