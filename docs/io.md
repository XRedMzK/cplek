# Recoverable byte I/O

Import [`lib/io.plek`](../lib/io.plek) from a program that needs to keep running after an I/O failure. The [binary copy example](../examples/copy-bytes.plek) reads stdin in 16 KiB blocks and writes exactly the returned prefix to stdout. Try it from the repository root.

```sh
./plekc run examples/copy-bytes.plek < ./plekc > build/copy
cmp ./plekc build/copy
```

Every operation returns `i32 or IOError`. Handle both arms of a `switch` or forward the result to your caller. Each operation borrows the given slice for the duration of the call. The caller owns the buffer and the descriptor until explicitly closing it. Lengths and progress count bytes, including embedded zeros. No character encoding is assumed.

| Operation | Success | Incomplete transfer |
| --- | --- | --- |
| `read_some(fd, mut out)` | Number of bytes read | A positive short count is valid. Zero on a nonempty request indicates EOF. |
| `read_exact(fd, mut out)` | `len(out)` | EOF before the last byte returns `EndOfFile` and the completed prefix length. |
| `write_some(fd, data)` | Number of bytes accepted | A short count is valid. A zero result for nonempty input returns `NoProgress`. |
| `write_all(fd, data)` | `len(data)` | Retries the remaining suffix after each short write. A failure includes all completed bytes. |
| `close_checked(fd)` | Zero | Reports a close error once. Discard the descriptor even on failure. |

An empty slice succeeds with zero without checking the descriptor. Ordinary pointer lifetime, null and slice bounds checks happen before the call. A failed transfer can leave a completed prefix. A write count describes bytes accepted by the kernel and gives no durability guarantee.

```c
switch read_exact(fd, mut header) {
    case Ok(n) { print(n) }
    case Err(e) {
        print(e.operation)
        print(e.issue)
        print(e.errno)
        print(e.transferred)
    }
}
```

## Linux behavior

`IOError.operation` is `IOOperation.Read`, `IOOperation.Write` or `IOOperation.Close`. `IOIssue.System` carries a positive Linux errno. `EndOfFile` and `NoProgress` use zero. `transferred` is an `i64` byte count. Save an error as a regular record. A subsequent call cannot overwrite it.

The module follows [read(2)](https://man7.org/linux/man-pages/man2/read.2.html) and [write(2)](https://man7.org/linux/man-pages/man2/write.2.html). Reads and writes retry EINTR and return EAGAIN to the caller. `close_checked` invokes `sys_close` only once. Linux can release the descriptor before reporting a delayed error, so a retry could close a different file. See [close(2)](https://man7.org/linux/man-pages/man2/close.2.html). It leaves the process signal policy unchanged. For example, a broken pipe can terminate the process with SIGPIPE before an EPIPE result is available.

The low-level `<st-system>` operations `sys_read(fd, mut out)` and `sys_write(fd, data)` each issue one Linux system call. They take an `i32` descriptor and a checked `u8` view and return a count or a negative Linux error. Prefer the module's checked outcomes in application code. Existing `read_from` and `write_to` retain their one-byte behavior and E0304 on failure.

Run `make -s test-suite SUITE=io` for [binary round trips, descriptor errors and simulated interruptions](../tests/io_tests.plek). Run `make test-limits` for a [real file-size limit](../tests/file-limit.plek) that forces a partial write and EFBIG.

## UTF-8 and JSON strings

Import [utf8](../lib/utf8.plek) for output to any open descriptor. Keep [encoding](../lib/encoding.plek) and [io](../lib/io.plek) beside it. The [example](../examples/write-json.plek) writes one JSON string and a newline to stdout.

```c
switch write_json_string(1, "C| \"Привет\"\n🐱") {
    case Ok(_) { write_byte(10) }
    case Err(_) { exit_process(1) }
}
```

| Input | Plain UTF-8 | Quoted JSON |
| --- | --- | --- |
| `str` | `write_utf8(fd, text)` | `write_json_string(fd, text)` |
| `view i32` | `write_utf8_codes(fd, codes)` | `write_json_codes(fd, codes)` |

All four return `i64 or TextWriteError`. A successful count includes every emitted byte. The writers add no newline or terminator. Plain text preserves U+0000 as a zero byte. JSON output follows [RFC 8259 section 7](https://www.rfc-editor.org/rfc/rfc8259#section-7). It surrounds the string with quotes, escapes quotes and backslashes, and spells U+0000 through U+001F as `\u00xx`. Other scalars use [UTF-8](https://www.rfc-editor.org/rfc/rfc3629#section-3).

A `str` is already valid. For raw codes the writer checks the entire slice before touching the descriptor. `TextWriteError.InvalidScalar(i)` identifies the first invalid index relative to the slice. Negative numbers, surrogate values and numbers above U+10FFFF are invalid. An empty plain string needs no descriptor. An empty JSON string still writes its two quotes.

The writer uses a 256-byte local buffer and no heap or text arena. `TextWriteError.Stream(e)` carries the original `IOError`. Its `transferred` field includes completed buffers and the final short write. The stream may end inside an escape or a multibyte character. Do not retry the whole string on the same stream unless you have rolled back that prefix. No atomicity is promised between concurrent writers.

To encode into caller-owned storage, use `utf8_width(c)` first. It returns zero for invalid input or the required byte count from one to four. Once the value is valid and the destination has room, `utf8_encode(mut out, c)` writes one scalar and returns its width. [The cstr module](ffi.md#nul-terminated-utf-8) uses the same encoder and applies its own rules for embedded zeros and termination.
