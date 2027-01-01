# Source ranges for editor diagnostics

**Status** · The [self-hosted front end](../../bootstrap/plekc.plek) tracks ranges. The C reference compiler and runtime still report start positions. This extends the design from [issue #8](https://github.com/XRedMzK/cplek/issues/8).

The [SWE-agent study](https://arxiv.org/abs/2405.15793) examines feedback after edits. [Clang's diagnostic examples](https://clang.llvm.org/diagnostics.html) show how ranges help locate the relevant operands. C Plek uses a stable error identifier to select a repair strategy and a source range to locate the text. A duplicate declaration can include the first declaration in `previous_declaration`.

## Coordinates

Keep `file`, `line` and `column` unchanged. Allow two optional integers, `end_line` and `end_column`, on a D0, D1 or D2 error and independently on each declaration in D2 `sources`. Send both end fields together when the extent is known. Omit both when only the point is known.

The range starts at the reported position and ends **just after** the last source scalar in the same file. The end must be at or after the start. An empty range marks an insertion point, including end of file. For a known token, highlight its full original spelling. For a bad character within a literal, retain the current error position and highlight just that character when its extent is known.

- Lines and columns start at 1. Count Unicode scalar values in the original source after skipping an initial UTF-8 byte order mark. Each combining mark and each tab advances the column by one. Display width and UTF-8 byte length do not affect the count.
- LF starts the next line at column 1. In a CRLF pair, the lexer advances over CR and then resets at LF. Treat the pair as one line break. A token immediately before CRLF ends before CR. A lone CR retains its current behavior as one whitespace scalar.
- A declaration covers its name. An arithmetic error covers the offending operator, including both characters of a compound assignment, when that token is the existing error site. File-level errors without a token may omit the end.

## Examples

The input column uses JSON string escapes. Decode the string before counting. The [native tests](../../tests/native.plek) cover all five ranges.

| Input | Error | Highlight | Start (line, column) | Exclusive end |
| --- | --- | --- | --- | --- |
| `"#import from <st-string> *\nfn main() {\n    let b = \"🚀\" == \"x\"\n}"` | E0113 | `==` | (3, 17) | (3, 19) |
| `"fn main() {\n\tlet x = missing\n}"` | E0104 | `missing` | (2, 10) | (2, 17) |
| `"fn main() {\r\n    let n: u8 = 2_56\r\n}\r\n"` | E0201 | `2_56` | (2, 17) | (2, 21) |
| `"fn main() {"` | E0010 | EOF | (1, 12) | (1, 12) |
| `"fn main() {\r\n"` | E0010 | EOF | (2, 1) | (2, 1) |

For the tab example in `tab.plek`, the D0 report has the following fields.

```json
{
  "code": "E0104",
  "error": "UNKNOWN_VARIABLE",
  "file": "tab.plek",
  "line": 2,
  "column": 10,
  "end_line": 2,
  "end_column": 17
}
```

## Compatibility

A client that reads `(report["file"], report["line"], report["column"])` still gets `("tab.plek", 2, 10)` with either version. The [current schema](error.schema.json) accepts unfamiliar fields. Clients that compare exact key sets should switch to checking the fields they use.

A range-aware client can highlight `missing` by slicing the second line from zero-based scalar index 9 up to index 16. Fall back to the existing point if the end is missing, incomplete or invalid. Convert both boundaries to the editor's coordinate system using the original line text. In the first example, the emoji takes one scalar and two UTF-16 code units. A zero-based UTF-16 editor would highlight offsets 17 through 18 on line index 2, with exclusive end 19.

## Remaining work in the C reference path

1. In [the lexer](../../src/lexer.c), save the start before scanning a token and the end from the cursor immediately after it, including early returns for numbers and EOF. Preserve the width of `2_56` before stripping separators. Decoded strings and normalized numbers cannot recover the source width.
2. Carry the range through [tokens](../../src/plekc.h), the parser and the checker. Preserve the selected operator and declaration locations through conversions. Keep point-only sites for errors without a reliable end.
3. Extend `Site` in [the runtime](../../src/runtime.h) with an optional end. Have [the emitter](../../src/emit.c) serialize it for arithmetic sites and operand declarations. Write the pair in `p_fail` and `p_sources` using the same rules in the compiler and in generated programs.
4. Test ordering against the actual source, update the fixtures and check static and runtime ranges independently. The schema already requires both end fields together.
