# `txt` — dynamic byte-slice strings on an arena

This native C Plek package stores immutable byte slices in an append-only arena. Integer handles identify slices until `txt_reset()`. Slicing and trimming share existing bytes. Building or concatenating a string appends new bytes. The separate [text module](../../docs/text.md) provides line input, checked decimal parsing and per-call status records.

From a source file at the repository root, import the package by path.

```c
#import from [standard] *
#import from "packages/text/text.plek" *

fn main() {
    let message = txt_from_str(" C Plek ")
    txt_write(txt_trim(message))
}
```

```sh
make bootstrap
printf '  hello \n' | ./plekc run packages/text/demo.plek
./plekc run packages/text/test.plek
packages/text/test.sh
```

## API

All handle-returning functions return `-1` on failure and leave
`txt_last_error` set. All previously returned handles remain valid and
unchanged after any failure.

| Function | Behavior |
| --- | --- |
| `txt_reset()` | Reclaims the arena and handle table. Invalidates every outstanding handle. |
| `txt_valid(h) -> bool` | True when `h` refers to a live handle in this arena epoch. |
| `txt_from_str(text) -> i32` | Copies a string literal's UTF-8 bytes into the arena. |
| `txt_begin_bytes()`, `txt_push_byte(b) -> bool`, `txt_take_bytes() -> i32` | Builds a slice from raw bytes (e.g. from `read_byte()`). `txt_push_byte` accepts `0..255`. Finish with `txt_take_bytes()` **before** calling other handle-producing functions. |
| `txt_len(h) -> i32` | Byte length, or `-1` for an invalid handle. |
| `txt_byte(h, index) -> i32` | Byte `0..255` at a byte index, or `-1` on bad handle or index. |
| `txt_slice(h, start, length) -> i32` | O(1) sub-slice. Bounds are checked; an empty slice at `start == len` is valid. |
| `txt_concat(a, b) -> i32` | New handle with the concatenated bytes of `a` and `b`. |
| `txt_trim(h) -> i32` | O(1) slice without leading/trailing ASCII space, tab, LF or CR. |
| `txt_eq(a, b) -> bool`, `txt_eq_str(h, text) -> bool` | Byte equality of two slices, or of a slice against a string literal (any Unicode content). |
| `txt_find(h, needle) -> i32` | Byte index of the first occurrence of `needle` (0 for an empty needle), or `-1`. Naive O(n·m) worst case. |
| `txt_is_utf8(h) -> bool` | Strict RFC 3629 validation (rejects overlongs, surrogates, values above U+10FFFF and truncated sequences). |
| `txt_char_count(h) -> i32` | Number of Unicode scalars, or `-1` if not valid UTF-8. |
| `txt_char_at(h, index) -> i32` | Unicode scalar at zero-based scalar index `index` (O(index) scan), or `-1`. |
| `txt_from_code(code) -> i32` | UTF-8 encoding of one scalar `0..1114111` excluding surrogates `55296..57343`. |
| `txt_from_i32(n) -> i32`, `txt_to_i32(h) -> i32` | Decimal conversion in `i32` range including `-2147483648`. Parsing accepts optional `-` and digits (leading zeros allowed, `+`/spaces/underscores rejected). On bad input `txt_to_i32` returns `0` and sets `txt_last_error = 5`. |
| `txt_to_hex(h) -> i32`, `txt_from_hex(h) -> i32` | Lowercase hex encoding; hex decoding accepts upper and lower case and rejects odd length or non-hex bytes. |
| `txt_to_base64(h) -> i32`, `txt_from_base64(h) -> i32` | RFC 4648 Base64 with `=` padding. Decoding is strict and canonical: input length must be a multiple of 4, `=` only in the last group, alphabet exact and unused trailing bits zero. |
| `txt_write(h)` / `txt_write_err(h)` | Writes exact slice bytes to stdout or stderr (no extra newline, embedded NUL bytes preserved). |

## `txt_last_error` codes

| Value | Meaning |
| --- | --- |
| `0` | Success (reset by handle-producing calls, `txt_byte`, `txt_push_byte` and `txt_to_i32`). |
| `1` | Invalid or expired handle. |
| `2` | Arena full (capacity 262,144 bytes). Nothing was written. |
| `3` | Handle table full (capacity 16,384 handles). |
| `4` | Invalid encoding: malformed hex/Base64, invalid UTF-8 in `txt_char_count`/`txt_char_at`, or invalid Unicode scalar in `txt_from_code`. |
| `5` | `txt_to_i32` failed (empty, malformed or outside `i32`). Return value is `0`. |
| `6` | Out-of-range slice bounds, byte index or byte value (`txt_push_byte` outside `0..255`). |

Note that predicates such as `txt_eq`, `txt_is_utf8` and `txt_valid` return
`false` on invalid handles rather than writing an error code.

## High-level stability contract

Following [docs/stability.md](../../docs/stability.md):

| Contract | Guarantee | How it is verified |
| --- | --- | --- |
| Behavior | Slices are immutable byte strings. Arena allocation only appends, so creating or slicing other handles never mutates bytes referenced by an earlier handle. `txt_eq_str` and `txt_from_str` agree on all Unicode scalars. | `test.plek` groups 1–4 check original handles after many overlapping slices, concatenations and builder sessions. Groups 7–9 cover numeric and codec vectors. |
| Input and output types | Handles are `i32` (`1..16384` when valid; `-1` on handle errors). Lengths, indices and byte values are `i32`. | Group 1–2 and 6–8 boundary checks. |
| Errors | Failures are reported by return value plus `txt_last_error`; no call prints or exits on bad arguments. Allocation failures are atomic. | Groups 2, 5, 7, 8, 9 and 10 (arena and handle-table exhaustion) check error codes and post-failure validity of old handles. |
| Memory | The library owns `txt_data` and the handle arrays internally; callers never index them directly. Handles remain valid until `txt_reset()`. After `txt_reset()`, old integer values may be reused for new strings and must not be read. Bytes are never freed individually. An open `txt_begin_bytes` session must be closed with `txt_take_bytes()` before other handle-producing calls so its byte range stays contiguous. Capacity is bounded: 262,144 arena bytes and 16,384 live handles per epoch. | Group 10 checks atomic exhaustion of both bounds and recovery via `txt_reset()`. |
| Thread safety | Not thread-safe and not reentrant. All state lives in global arrays in one address space. | Single-threaded design; documented limitation. |
| Compatibility | The [test](test.plek) and [demo](demo.plek) import the package as a source module. | The [native runner](../../tests/packages.plek) checks all 262,574 assertions, byte output and invalid UTF-8 handling in CI. |

## Language friction observed

`view u8` can borrow a typed byte buffer, and `text_from` constructs a `str` from Unicode scalars. A borrowed slice still cannot escape its owner's scope. Integer handles let this library return multiple overlapping slices backed by the same arena. A future retained memory type should give callers a way to check the lifetime directly. Read `txt_last_error` before another call can overwrite it.
