# Source modules

A file imports declarations from another C Plek file with `#import from "relative/path.plek" *`. Use `#import from [name] *` for a sibling named `name.plek`. The built-in `[standard]` keeps its existing meaning. Source files are UTF-8. Put imports before declarations.

```c
#import from <st-io> *
#import from "math/summary.plek" *

fn main() {
    let a: i32[2] = 0
    a[0] = 17
    a[1] = 25
    print(total(a))
}
```

Try the [three-file example](../examples/modules/main.plek) from the project root.

```sh
./plekc check examples/modules/main.plek
./plekc run examples/modules/main.plek
./plekc build examples/modules/main.plek -o build/total
```

The example prints `42`. [The summary module](../examples/modules/math/summary.plek) imports `[arithmetic]` from its own directory. The optional `[package arithmetic]` header in [arithmetic.plek](../examples/modules/math/arithmetic.plek) must agree with a bracketed import.

## Resolution and scope

- Resolve each path against the directory containing the importing file. Use a named entry file when importing local modules. Stdin has no source directory. No module search path, environment variable or external process participates in resolution.
- The compiler loads dependencies in source order before their importer. Two paths to the same device and inode share declarations and global storage. A dependency still being read indicates a cycle. Every source stays open until the compiler checks the output path against it.
- Ordinary top-level functions, records, enums, unions and variables are visible to direct importers. Prefix a declaration with `private` to keep it local. Imports do not re-export other modules. Each file selects its own standard and system imports. Only the entry file may define `main`.
- Importing two distinct visible declarations with the same name is an error, even if the name is unused. Local declarations follow the same duplicate-name checks. Calls and global accesses across files participate in the [view checks](reviewable-code.md#checked-views-in-the-standalone-compiler).
- The compiler supports 128 source files including the entry file. The 524,288-scalar and 131,072-token limits apply to the graph, with one token reserved between files. Quoted paths must be relative and end in `.plek`. Paths can contain `..` and follow filesystem links. Use trusted source trees and regular files.

The [Rust module reference](https://doc.rust-lang.org/reference/items/modules.html#the-path-attribute) illustrates source-relative file lookup. The [Python import reference](https://docs.python.org/3/reference/import.html#the-module-cache) describes a cache of loaded modules. C Plek uses open file identity within a single compilation and checks cycles before generating code.

## Errors

| Code | Meaning |
| --- | --- |
| E0030 | Import cycle |
| E0031 | Cannot open the requested module |
| E0033 | Local import from stdin |
| E0034 | Invalid local module path |
| E0035 | Package name differs from the bracketed import |
| E0103 | Duplicate or ambiguous visible declaration |
| E0111 | Invalid or misplaced entry function |

A missing import points to the request in its importer. D1 and D2 provide the requested `module` path. Once a file is open, syntax and type errors use that file's own positions, including its end of file. D2 can point to an operator in one file and its operands or backing array in another. Runtime JSON embeds source paths, so use the same path spelling for byte-for-byte comparisons with runtime diagnostics enabled. See the [native module tests](../tests/modules.plek).
