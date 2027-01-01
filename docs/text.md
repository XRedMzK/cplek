# Bounded text and decimal input

The [text module](../lib/text.plek) works with caller-owned arrays and slices. The [input example](../examples/input.plek) reads a decimal from standard input, checks it and builds a reply.

```sh
printf '%s\n' '-2147483648' | ./plekc run examples/input.plek
```

The output is `value = -2147483648`. From a source file in `examples/`, import the module with `#import from "../lib/text.plek" *`. Paths are relative to the importing file.

The [checked input module](input.md) offers the same decimal syntax with mandatory success and error handling. Both modules use [the decimal state machine](../lib/decimal.plek). Keep `text.plek` and `decimal.plek` in the same directory.

## Contract

| Function | Result |
| --- | --- |
| `read_line(fd, mut out)` | A `TextSpan` with the count of complete scalars in `out` and a status. Pass 0 for standard input or an open readable file descriptor. |
| `text_append(mut out, used, part)` | Append a `str` starting at `used`. The returned `TextSpan.used` is the new cursor. |
| `text_append_i32(mut out, used, value)` | Append a signed decimal, including the complete `i32` range. |
| `parse_i32(input)`, `parse_i32_view(input)` | A `ParsedI32` with `value`, `status` and `offset`. Pass a `str` to the first function or a `view i32` of scalars to the second. |

Check `status == TEXT_OK` before using the result. Each call returns its own record. No operation retains a buffer or allocates a string. To keep an immutable copy, use `text_from(out[0..span.used])`, which uses the [process string arena](bootstrap.md#constructing-text).

Both append functions leave the buffer and cursor untouched on failure. The decimal parser accepts one optional ASCII sign and one or more ASCII digits. It checks each digit before arithmetic. Positions start at zero and count Unicode scalars. Success reports the number of consumed scalars. Failure sets the value to zero and reports the first offending position, including the end of a lone sign.

| Status | Meaning |
| --- | --- |
| `TEXT_OK` | Success, including an empty line or a final complete line without LF. |
| `TEXT_EOF` | No more input. |
| `TEXT_FULL` | Insufficient capacity in the supplied view. |
| `TEXT_POSITION` | Append cursor outside `0..len(out)`, where the end position is allowed. |
| `TEXT_UTF8` | Invalid UTF-8 byte sequence. |
| `TEXT_TRUNCATED` | A valid UTF-8 prefix ended before the scalar was complete. |
| `TEXT_EMPTY` | No input to parse. |
| `TEXT_DIGIT` | Invalid or missing digit. |
| `TEXT_OVERFLOW` | The next digit would exceed the signed 32-bit range. |

The reader checks [RFC 3629 section 4](https://www.rfc-editor.org/rfc/rfc3629.html#section-4), removes LF or CRLF and preserves a lone CR. On malformed or oversized input it keeps the complete prefix and consumes the rest of that line. The next call starts at the next line. Reads advance the descriptor. Callers must coordinate access to a shared stream. Operating system read failures follow the native `read_from` trap (E0304).

The [native tests](../tests/text_tests.plek) check UTF-8 boundaries, recovery, empty streams, atomic appends, both integer limits and decimal round trips. The decimal and UTF-8 checks build on the [text prototype in PR #46](https://github.com/XRedMzK/cplek/pull/46).
