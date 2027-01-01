# Bootstrapping on Linux x86-64

The standalone compiler [`plekc-native`](../bootstrap/plekc.plek) is written in C Plek. It compiles its own source and other programs in the same subset. Each invocation reads one source file from stdin and writes a complete executable to stdout. Compile errors go to stderr with a stable code, line and Unicode scalar column. They return status 1 before any executable bytes are written. Redirect stdout to a fresh file.

## Start with the release binary

Download the Linux x86-64 archive and `SHA256SUMS` from the [release](https://github.com/XRedMzK/cplek/releases/tag/v0.5.0). Run `sha256sum -c SHA256SUMS` in the download directory and extract the archive. In the extracted directory, try a rebuild and an independent program.

```sh
set -e
PATH=/nonexistent ./plekc-native < bootstrap/plekc.plek > rebuilt
chmod +x rebuilt
cmp plekc-native rebuilt
PATH=/nonexistent ./rebuilt < examples/bootstrap.plek > answer
chmod +x answer
./answer
```

The comparison succeeds silently and the example prints `42`. Only the seed executable and `bootstrap/plekc.plek` are needed to regenerate the compiler. The shell handles redirection and permissions. Compilation uses no external tools, C runtime, package files or libraries.

## Start with a source checkout

```sh
make bootstrap CC=clang-21
./build/plekc-native < examples/bootstrap.plek > answer
chmod +x answer
./answer
```

To skip the C23 build entirely, run `make bootstrap SEED=/absolute/path/to/plekc-native` with a trusted standalone seed. Both routes run each compiler with a search path containing no tools.

| Stage | Compiler used | Source | Output |
| --- | --- | --- | --- |
| 0 (only with `SEED`) | Previous standalone compiler | `bootstrap/plekc.plek` | `build/stage0` |
| 1 | `plekc --backend=native` or `build/stage0` | `bootstrap/plekc.plek` | `build/stage1` |
| 2 | `build/stage1` | Same file | `build/stage2` |
| 3 | `build/stage2` | Same file | `build/stage3` |

A previous release can emit different machine code. Stage 0 ensures that stages 1 through 3 all use the current code generator. Make compares stages 2 and 3 byte for byte before copying the final compiler to `build/plekc-native`, following the [three-stage bootstrap used by GCC](https://gcc.gnu.org/install/build.html). This is a fixed point for the given source and target. [CI tests](../tests/native.plek) also compare stage 1, check ELF segments, compile a modified compiler with a different diagnostic, run independent programs and reject malformed input. Reproducibility alone cannot establish that the initial seed is trustworthy.

## Standalone language subset

- Use one UTF-8 file with ASCII identifiers, newline-separated statements and `//` comments. Import `[standard]` or individual `<st-io>`, `<st-bool>` and `<st-string>` modules. The standalone compiler recognizes these directly.
- Values include `i8`, `i16`, `i32`, `u8`, `u16`, `u32`, `bool`, `char` and `str`. Decimal integers accept underscore separators. Strings and characters support the full compiler's escapes. Indexing counts Unicode scalars. Byte streams carry all 256 byte values.
- Global scalars use literal initializers. A global `var data: i32[1024] = 0` declares a checked buffer. Use `let` for locals, `const` after `var` or `let` for immutable scalars and compound assignments for mutable integer scalars.
- The standalone compiler supports [local arrays and iteration](reviewable-code.md). Use `let data: i32[8] = 0`, `for i in 0..len(data)`, `continue` and `break`. The legacy C front end does not yet accept these extensions. Indexed assignments check the index before evaluating the right operand, including compound assignments.
- Pass a buffer to a `view i32` parameter for reading or a `mut view i32` parameter for writing. The [view example](../examples/views.plek) passes `mut data[2..6]` to a sort function. See [the borrowing rules](reviewable-code.md#checked-views-in-the-standalone-compiler).
- [Logical expressions](../tests/programs/logic.plek) require `bool` operands. Unary `!` binds tighter than arithmetic. Comparisons bind tighter than `&&`, followed by `||`. The left operand executes once. A false left operand skips the right side of `&&`, and a true one skips the right side of `||`. Both sides must type-check and obey contract restrictions. Both compilers support [guarded division](../tests/programs/guarded.plek). The bootstrap source itself keeps the syntax understood by the v0.5.0 seed.
- Functions support recursion, typed parameters and returns, `if`, `else`, `while`, `requires` and `ensures`. Contracts read entry parameters and postconditions can read `result`. Checks execute at runtime and report E0401 or E0402. Try [counter](../examples/counter.plek), [unsigned division](../examples/divide-by-eight.plek) and [contracts](../examples/contracts.plek).
- The compiler checks types and scopes while emitting code. Known integer overflow and division or remainder by zero are compile errors even inside dead code. This includes skipped logical operands. The compiler tracks integer literals, constant globals and local values, dropping mutable facts across control-flow joins. Dynamic integer operations, conversions and indexing retain runtime checks. Contextual literal inference is limited. Use explicit conversions in ambiguous expressions. The full compiler still handles packages, type objects, floats, 64- and 128-bit integers, detailed JSON diagnostics and static evaluation of contracts.
- Limits are 262,144 source scalars, 65,536 tokens, 4,096 simultaneously visible symbols, 8,192 parameter declarations, 128 nested parser levels, 65,536 call sites and 1,048,576 elements per buffer. The image and global storage limits below apply to both emitters.

## Call depth

Programs can have up to 4,096 active C Plek functions, including `main`. Entering the next function exits with status 1 and reports `E0205 CALL_DEPTH_EXCEEDED` at that function's name. Explicit returns and falling off the end of a void function both restore one slot. Compiler helpers and built-ins do not count. The [boundary test](../tests/programs/depth.plek) makes thousands of short calls, descends 1,000 levels and then uses all 4,096 slots.

Large frames can hit the byte budget first. Programs reserve half the initial Linux soft stack limit for calls, capped at 8 MiB. If the limit cannot be read, the budget is 256 KiB. Each native function checks the stack pointer after reserving its frame and before writing locals. The C backend checks the frame address on entry. Exceeding the budget reports `E0206 STACK_LIMIT_EXCEEDED` at the function name and exits with status 1. This leaves space for process startup data, temporary values and error handling. The checks do not cover every temporary push or allocation made by external code.

The stream compiler embeds line and column in each error. Both reference backends support `--format=json`. Regression tests exercise 3,000 locals per frame and [600 locals with a 1 MiB process stack](../tests/small-stack.plek) in both native emitters.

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

## Native test programs

Run `make test-native SEED=/absolute/path/to/plekc-native` on Linux x86-64 to rebuild and test with a standalone seed. The Makefile uses a POSIX shell and common Linux utilities including `cmp`, `mktemp` and `timeout`. The test executable runs with `PATH=/nonexistent`. A source checkout and an existing seed are sufficient. Omit `SEED` to build the initial compiler from C instead.

The [runner](../tests/support.plek) and [tests](../tests/native.plek) are compiled together. They work in a private copy of the fixtures, create child processes directly and inspect exit status, byte streams and ELF headers. A failure reports the group, check number and expected condition.

### Linux file and process operations

The standalone compiler supports an explicit `#import from <st-system> *` in addition to the standard import. This experimental module is specific to the Linux x86-64 standalone path. Programs using it have the same file and process access as their caller. Run only trusted programs.

| Call | Behavior |
| --- | --- |
| `open_read(path)` | Open an existing file for reading. |
| `open_write(path)`, `open_executable(path)` | Create or truncate a file. New files use mode 0600 or 0700 subject to umask. Existing permissions are preserved. |
| `read_from(fd)`, `write_to(fd, byte)` | Read or write one byte. A read returns −1 at EOF. |
| `close_file(fd)` | Release a descriptor. |
| `argument(text)` | Append one UTF-8 argument. Start with the executable path. The limit is 31 strings including the path. |
| `execute(input, output, error)` | Consume the arguments and run the exact path with three open descriptors. Wait for the child and return its exit status, 128 plus its signal, or 127 if execution failed. |

Paths and arguments are `str` without embedded NUL. All file descriptors, statuses and bytes are `i32`. Open operations return a nonnegative descriptor or a negative Linux error. Use distinct descriptors opened by the module for child streams. The child inherits the environment. No shell expansion or PATH search occurs. Other stream failures terminate with E0304.
