# Bootstrapping on Linux x86-64

## Direct code generation

The full compiler, `plekc`, is the initial seed. Building it from source requires a C23 compiler. Once built, it can generate static Linux x86-64 executables directly from the checked syntax tree. The following commands run without a C compiler, assembler or linker on the search path.

```sh
PATH=/nonexistent ./plekc build examples/bootstrap.plek --backend=native -o answer
./answer
PATH=/nonexistent ./plekc run examples/bootstrap.plek --backend=native
```

Both runs print `42`. The [native emitter](../src/native.c) writes ELF64 headers, machine instructions and Unicode scalar data directly. An RX segment holds code and literals. A separate RW segment contains zero-initialized globals. There is no ELF interpreter or dynamic library dependency. Programs use Linux system calls for byte streams and process exit.

## Supported by the native seed

- Values of type `i32`, `bool` and `str`, global `i32` buffers, local variables and parameters.
- Checked arithmetic, comparisons, assignment, `if`, `else`, `while`, forward and recursive calls, and `return`.
- `print(i32)`, `read_byte()`, `write_byte(n)`, `write_error_byte(n)`, `exit_process(n)`, `str_len(s)` and `code_at(s, i)`.
- A maximum 1 MiB executable and 256 MiB of global variables. Recursion uses the process stack.

Static checks still use the full front end. Runtime failures exit with status 1 and write a code to stderr. Codes include `E0201` for overflow, `E0202` for zero division, `E0204` for indexing and `E0304` for byte I/O. With `--format=json`, the native seed emits D0 runtime diagnostics, including a source location. The shared integer printer uses the entry point for I/O failures. D1 and D2 runtime details are available on the full backend.

`--backend=native` rejects unsupported features with `E0305`. It never falls back to another backend. For other widths, floats, type objects, contracts, wrapping and saturating arithmetic or the full output format, use the default `--backend=c`. That path still uses C and Clang, including for `--emit=llvm`.
