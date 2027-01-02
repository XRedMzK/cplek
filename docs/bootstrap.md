# Bootstrapping on Linux x86-64

One [C Plek source file](../bootstrap/plekc.plek) builds the native compiler. A checkout includes a [pinned seed](../bootstrap/seed/README.md) with its digest and rebuild instructions. GNU Make, a POSIX shell and common Linux utilities orchestrate the build. Compilation itself only needs the native seed, stdin and stdout.

```sh
set -e
make bootstrap
PATH=/nonexistent ./plekc < bootstrap/plekc.plek > build/rebuilt
cmp plekc build/rebuilt
make test
```

For an independent starting point, run `make test SEED=/absolute/path/to/plekc-native`. The seed must support passing and returning records by value and the [argument and string operations](#linux-file-and-process-operations) used by the command line. The [seed history](../bootstrap/seed/README.md) shows how to rebuild it from v0.5.0. Make verifies the bundled seed before executing it. You are responsible for checking a custom seed.

| Stage | Compiler used | Source | Output |
| --- | --- | --- | --- |
| 0 | Pinned or supplied seed | `bootstrap/plekc.plek` | `build/stage0` |
| 1 | `build/stage0` | Same file | `build/stage1` |
| 2 | `build/stage1` | Same file | `build/stage2` |
| 3 | `build/stage2` | Same file | `build/stage3` |

Stage 0 contains the new emitter even when the previous release used different instructions. Make compares stages 1 through 3 byte for byte before installing the result as `./plekc` and `build/plekc-native`. The two names refer to identical binaries. [Native tests](../tests/native.plek) compile a changed compiler, restore its source and verify the resulting executable.

Run `./plekc check FILE` for [diagnostics](diagnostics/README.md) without writing an executable. With no file or command, the compiler reads UTF-8 from stdin and buffers a complete ELF image before writing it to stdout. Compile errors return status 1 and go to stderr. Keep binary output separate from diagnostics. By default one read/execute segment holds code and literals. Another read/write segment provides zero-initialized globals. The compiler stores up to 4 MiB of output in one packed `u8` array. The limit covers headers, code, literals, diagnostics and linkage data. It keeps the code region below the first linkage page at `0x800000`. E0305 reports an oversized image before any output is installed. Global storage is limited to 256 MiB. Only programs declaring [foreign functions](ffi.md) request the system loader. The compiler itself stays static.

## File commands

```sh
./plekc check examples/main.plek --format=json --diagnostics=D2
./plekc api lib/text.plek --format=json
./plekc explain examples/divide-by-eight.plek --format=json
./plekc build examples/main.plek -o build/answer
./build/answer
./plekc run examples/main.plek
```

All commands use the same front end. Use `-` for source on stdin. The driver accepts UTF-8 arguments of up to 4,096 bytes each. `check` validates the program and `build` requires an explicit output file. Use regular files in a trusted working directory. Before writing, `build` compares the device and inode of every source and an existing destination. It creates a new executable beside the destination and renames it into place after a successful write. A rejected program leaves the previous file intact.

[`api`](api.md) checks libraries as well as programs and emits the public declarations of the entry file. It accepts a library without `main`.

`run` creates a temporary executable in the current directory, passes through the standard streams, waits for the program, removes the temporary file and returns the program's exit status. The directory must be writable and allow execution. Pass up to 30 program arguments after `--`. An interrupted process can leave a temporary file with a `.plekc-` suffix and its process ID. Run only trusted code.

## Language support

- Use UTF-8 source files with ASCII identifiers, newline-separated statements and `//` comments. [Source modules](modules.md) import functions, records and global bindings relative to the importing file. Import `[standard]` or individual `<st-io>`, `<st-bool>` and `<st-string>` modules. The standalone compiler recognizes these directly.
- Values include [checked integers](integers.md) from `i8` through `i64` and `u8` through `u64`, [floating-point values](floats.md) `fp32` and `fp64`, `bool`, `char` and `str`. Decimal integers accept underscore separators. Strings and characters support escaped quotes, backslashes, newlines, tabs, carriage returns and NUL. Indexing counts Unicode scalars. Byte streams carry all 256 byte values.
- Global scalars take literals. Integer, boolean and enum initializers also accept [checked constant expressions](constants.md). A global `var data: i32[1024] = 0` declares a checked buffer. Use `let` for locals, `const` after `var` or `let` for immutable scalars and compound assignments for mutable numeric scalars.
- The standalone compiler supports [local arrays and iteration](reviewable-code.md). Use `let data: i32[8] = 0`, `for i in 0..len(data)`, `continue` and `break`. Indexed assignments check the index before evaluating the right operand, including compound assignments.
- Pass a typed buffer to a `view T` parameter for reading or a `mut view T` parameter for writing. The type `T` can be a scalar or record. The [view example](../examples/views.plek) passes `mut data[2..6]` to a sort function. See [the borrowing rules](reviewable-code.md#checked-views-in-the-standalone-compiler).
- [Native function values](functions.md) use `fn(T) -> U`. Every indirect call uses the target's contracts and stack checks. The compiler tracks up to 4,096 distinct function types with 8,192 parameter slots in their signatures and up to 65,536 address references.
- [Scoped pointers](memory.md) take typed addresses and support checked indirection inside `unsafe` blocks. Writes through aliases invalidate the compiler's previous constant facts.
- Import `<st-memory>` for [heap buffers](memory.md#owning-a-heap-buffer), `malloc`, `realloc`, `free`, [layout queries](layout.md) (`sizeof`, `alignof`, `offsetof`), `is_null` and `is_aligned`. Local owners release their storage on scope exit.
- [Enums](enums.md) define nominal scalar types with checked `i32` codes. [Switch statements](reviewable-code.md#exhaustive-switch) select exactly one block and check coverage of [tagged unions](unions.md), enums, booleans and integers.
- [Checked returns](results.md) use `T or E`. Switch over `Ok` and `Err` or forward the pair to a matching return type. The compiler tracks outstanding results across branches and exits.
- [Records](reviewable-code.md#records) group named scalars, other records and tagged unions. [Nested fields](reviewable-code.md#nested-fields) support reads, writes and borrowing. Initialize every field. Assignments, function parameters and returns copy the value. Read a field directly on a returned record with `parse(input).value`. The compiler currently accepts up to 4,096 record fields and union alternatives combined per program.
- [Bitwise operations](integers.md#bitwise-operations) include `~`, `&`, `|`, `^`, `<<` and `>>`. Integer counts outside the declared width fail with E0213, including in an unreachable branch when the count is constant.
- [Logical expressions](../tests/programs/logic.plek) require `bool` operands. Unary `!` binds tighter than arithmetic. Comparisons bind tighter than `&&`, followed by `||`. The left operand executes once. A false left operand skips the right side of `&&`, and a true one skips the right side of `||`. Both sides must type-check and obey contract restrictions. The compiler supports [guarded division](../tests/programs/guarded.plek). The compiler uses these operations in its own source.
- Functions support recursion, typed parameters and returns, `if`, `else`, `while`, [`do`/`while`](reviewable-code.md#post-test-loops), `requires` and `ensures`. Contracts read entry parameters and postconditions can read `result`. Checks execute at runtime and report E0401 or E0402. Try [counter](../examples/counter.plek), [unsigned division](../examples/divide-by-eight.plek) and [contracts](../examples/contracts.plek).
- The compiler checks types and scopes while emitting code. Known integer overflow and division or remainder by zero are compile errors even inside dead code. This includes skipped logical operands. The compiler tracks integer literals, constant globals and local values, dropping mutable facts across control-flow joins. Dynamic integer operations, conversions and indexing retain runtime checks. Contextual literal inference is limited. Use explicit conversions in ambiguous expressions. See [planned extensions](proposals/) for the remaining features.
- Limits are 524,288 source scalars, 131,072 tokens, 4,096 simultaneously visible symbols, 8,192 parameter declarations, 128 nested parser levels and 65,536 call sites. A fixed array must fit within 256 MiB at its actual element stride, including record padding. The same byte limit applies to all global storage together and to each complete function frame, including temporaries. The runtime stack budget is usually much smaller. See [array diagnostics](diagnostics/README.md#memory-diagnostics).

## Call depth

Programs can have up to 4,096 active C Plek functions, including `main`. Entering the next function exits with status 1 and reports `E0205 CALL_DEPTH_EXCEEDED` at that function's name. Explicit returns and falling off the end of a void function both restore one slot. Compiler helpers and built-ins do not count. The [boundary test](../tests/programs/depth.plek) makes thousands of short calls, descends 1,000 levels and then uses all 4,096 slots.

Large frames can hit the byte budget first. Programs reserve half the initial Linux soft stack limit for calls, capped at 8 MiB. If the limit cannot be read, the budget is 256 KiB. Each native function checks the stack pointer after reserving its frame and before writing locals. Exceeding the budget reports `E0206 STACK_LIMIT_EXCEEDED` at the function name and exits with status 1. This leaves space for process startup data, temporary values and error handling. The checks do not cover every temporary push or allocation made by external code.

The stream compiler embeds line and column in each error. Regression tests exercise 3,000 locals per frame and [600 locals with a 1 MiB process stack](../tests/small-stack.plek) during CI.

## Constructing text

With `[standard]` or `<st-string>`, `text_from(values)` copies a `view i32` of Unicode scalars into an immutable `str`. The string survives changes to the input. Programs using this operation reserve an 8 MiB arena for the process lifetime. Invalid scalars and insufficient space for the worst-case encoding report E0304.

## Linux file and process operations

The standalone compiler supports an explicit `#import from <st-system> *` in addition to the standard import. This experimental module is specific to the Linux x86-64 standalone path. Programs using it have the same file and process access as their caller. Run only trusted programs.

| Call | Behavior |
| --- | --- |
| `arg_count()`, `arg_bytes(i, mut dest)` | The argument count includes the executable. Copy argument `i` as raw bytes into a mutable i32 view, returning the byte count without NUL. A short view receives the prefix and returns −1. An invalid index reports E0204. |
| `process_id()` | Get the current Linux process ID. |
| `monotonic_ns()` | Read the [monotonic clock](https://man7.org/linux/man-pages/man3/clock_gettime.3.html) in `i64` nanoseconds. Returns a negative Linux error on failure, including −75 if the value cannot fit. |
| `fork_process()` | Inside `unsafe`, create a child. Returns zero in the child, its positive PID in the parent, or a negative Linux error on failure. |
| `wait_process(pid)` | Inside `unsafe`, wait for a particular child and reap it. Returns its exit status, 128 plus its signal, or a negative Linux error. Nonpositive PIDs return −22. |
| `create_executable(path)` | Create a new executable exclusively. Existing files are left untouched. |
| `same_handle(a, b)` | Compare the device and inode of two open descriptors. Returns a bool. |
| `rename_file(from, to)`, `remove_file(path)` | Rename a file or unlink a path, returning zero or a negative Linux error. |
| `open_metadata(path)`, `sys_mode(fd)` | Obtain an [O_PATH](https://man7.org/linux/man-pages/man2/open.2.html) descriptor for identity checks without opening the data stream. `sys_mode` reads `st_mode` from a live descriptor. Both operations return a negative Linux error on failure. |
| `open_read(path)` | Open an existing file for reading. |
| `open_write(path)`, `open_executable(path)` | Create or truncate a file. New files use mode 0600 or 0700 subject to umask. Existing permissions are preserved. |
| `sys_read(fd, mut out)`, `sys_write(fd, data)` | Transfer a checked `u8` slice in one call. Return a byte count or a negative Linux errno. The [I/O module](io.md) provides typed errors and complete transfers. |
| `read_from(fd)`, `write_to(fd, byte)` | Read or write one byte. A read returns −1 at EOF. |
| `close_file(fd)`, `sys_close(fd)` | Release a descriptor. `close_file` traps on error. `sys_close` returns zero or a negative Linux error. Use `close_checked` from the [I/O module](io.md) to handle delayed errors. |
| `argument(text)` | Append one UTF-8 argument. Start with the executable path. The limit is 31 strings including the path. |
| `execute(input, output, error)` | Consume the arguments and run the exact path with three open descriptors. Wait for the child and return its exit status, 128 plus its signal, or 127 if execution failed. |

Paths and arguments are `str` without embedded NUL. Descriptors, statuses and single-byte operations use `i32`. Bulk operations use `u8` views. Open operations return a nonnegative descriptor or a negative Linux error. Use distinct descriptors opened by the module for child streams. The child inherits the environment. No shell expansion or PATH search occurs. The single-byte operations and `close_file` terminate with E0304 on system errors.

Use [`fork_process`](https://man7.org/linux/man-pages/man2/fork.2.html) from a single-threaded program. Both processes continue after the call. The child inherits file descriptors and may share file offsets with the parent. Decide which process will write to each output. End the child branch with `exit_process` or return from `main` to avoid duplicating later work. Use [shared mappings](memory.md#shared-storage) for data that must remain visible to both processes.

The parent should [wait](https://man7.org/linux/man-pages/man2/wait.2.html) once for every successful fork, even after a later failure. `wait_process` blocks and retries interrupted waits. A second wait on a reaped child normally returns −10 (`ECHILD`). A signal exit and a deliberate exit with the same numeric status are indistinguishable. See [the worker example](../examples/workers.plek).

Use `monotonic_ns()` for elapsed time. The compiler emits a direct `clock_gettime(CLOCK_MONOTONIC)` system call. Its origin is unspecified. Two readings can be equal, and the interval excludes suspended time. Check both readings for errors before subtracting. A clock read has effects and is forbidden in a contract. The [vector benchmark](../tools/vector-bench.plek) demonstrates whole-batch timing.
