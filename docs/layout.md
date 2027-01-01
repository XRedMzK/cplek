# Record layout on Linux x86-64

Use `repr(C)` on a record when its fields must follow the System V AMD64 layout. Existing records keep the native C Plek layout. Both representations require an initializer for every field. The compiler uses a single set of offsets for constructors, value copies, arrays, views, field addresses and heap operations.

```c
#import from [standard] *
#import from <st-memory> *

record Header repr(C) {
    kind: u8
    valid: bool
    count: u16
    bytes: u64
    status: i8
}
```

See the [executable example](../examples/layout.plek).

```sh
./plekc run examples/layout.plek
./plekc api examples/layout.plek --format=json
```

The program prints `24`, `8`, `2`, `8` and `16`, one value per line. The first two values describe the entire record. The last three are the offsets of `count`, `bytes` and `status`.

| Field or padding | Offset | Bytes |
| --- | ---: | ---: |
| `kind` | 0 | 1 |
| `valid` | 1 | 1 |
| `count` | 2 | 2 |
| Internal padding | 4 | 4 |
| `bytes` | 8 | 8 |
| `status` | 16 | 1 |
| Tail padding | 17 | 7 |

## Rules

- The [System V AMD64 ABI, sections 3.1.2 and 3.2](https://jyywiki.cn/OS/manuals/sysv-abi.pdf#page=17) describes data representation and calling conventions separately. C Plek uses these layouts for [foreign calls](ffi.md). Ordinary C Plek functions keep their internal calling convention.
- With `repr(C)`, field size and required alignment are both 1 byte for `bool`, `i8` and `u8`, 2 for 16-bit integers, 4 for 32-bit integers and `fp32`, and 8 for 64-bit integers and `fp64`. Values use little-endian storage. Booleans occupy one byte containing 0 or 1. A nested record must also have `repr(C)`. The compiler rejects `str`, `char`, pointer, view, native record and tagged union fields with E0130. The internal string representation has no corresponding foreign contract.
- With the default native layout, each field has a slot of at least four bytes. Narrow values occupy the low bytes of the slot. A 64-bit field uses an eight-byte slot. A native record of three bytes declared as three `u8` fields occupies 12 bytes. The same fields under `repr(C)` occupy 3 bytes.
- In both layouts, fields remain in declaration order. Each starts at the next offset satisfying its alignment. The largest field alignment determines the record alignment. The size rounds up to that boundary, so consecutive elements have the same alignment. Padding carries no user data. Use a defined encoding for files and network messages.
- `repr(C)` needs no library import. Import `<st-memory>` to query layout inside a function or a contract. `sizeof(T)` returns element stride in bytes, `alignof(T)` returns the required alignment and `offsetof(T, field)` returns the field's byte offset. Each returns a known `i32` value. An unknown field reports E0125 and a scalar passed to `offsetof` reports E0130.
- A [JSON API snapshot](api.md) includes offsets and field sizes. Changing the representation changes the text signature too. Review the API diff before sharing the new layout with callers.

## Nested records

Like a [C structure member](https://en.cppreference.com/w/c/language/struct.html), a nested record occupies its full size including its own tail padding. Its alignment can be smaller than its size. For example, a `repr(C)` record containing three `u8` channels needs three bytes and aligns to one. In a `repr(C)` parent it can immediately follow a one-byte field. In a native parent the minimum slot size and alignment are four. Native records can also contain tagged unions.

`offsetof(Span, end.column)` adds the offset of `end` in `Span` and the offset of `column` in `Point`. JSON lists the child type, offset, size and type alignment. Each declaration describes its immediate members once. See [the executable example](../examples/nested.plek). A record, union or checked result exceeding 256 MiB reports E0130 at declaration time, even if the program never allocates one.

The [layout suite](../tests/layout_tests.plek) uses an independent byte-by-byte calculation for all 256 sequences of four fields with widths 1, 2, 4 and 8. The [storage program](../tests/programs/layout.plek) exercises small records, aligned fields, contracts, mutation through pointers, value copies and resizing.

## Explicit alignment

Use `align(N)` after a record name, after `repr(C)` if present, after a field type or after the full type of a local or global binding. The [example](../examples/alignment.plek) runs with `./plekc run examples/alignment.plek`.

```c
record Row align(64) {
    id: u32
    sample: fp64 align(32)
}

fn main() {
    let rows: Row[2] align(256) = Row { id: 1, sample: 0.25 }
}
```

The first row starts on a 256-byte boundary. The second row starts 64 bytes later. Each `sample` starts 32 bytes into its row. The binding changes the base address only. The record type determines the stride, including tail padding. Use `alignof(Row)` for the type requirement and `is_aligned(p, 256)` for a particular address.

- Specify one positive integer literal, a power of two through 4096. Use an explicit type for a local with a storage request. The compiler rejects weaker requirements, including a record alignment below that of any member. The default native layout keeps its minimum four-byte field slots. As in the [C23 alignment rules](https://www.open-std.org/JTC1/SC22/WG14/www/docs/n3096.pdf#page=143), stronger requirements can increase alignment. C Plek rejects zero to catch accidental requests.
- Field alignment can increase the offset of that field and the alignment and stride of the containing record. Nested records and tagged payloads retain the requirement of their type. Arrays and heap buffers of a record use its full stride, including after resizing.
- Stack frames account for realignment, parameter slots and temporary copies in the stack budget. E0206 covers exhaustion before accessing the aligned frame. A stricter local does not change the function signature.
- `plekc api` retains explicit requests in public declarations. Its JSON layout includes the effective record alignment, the alignment of explicitly aligned fields, field offsets and stride. An alignment change can break an existing ABI.
- For `repr(C)` at a [foreign call](ffi.md), match the alignment and offsets of the external declaration. Pure tail padding consumes no return register. Stack arguments respect the strongest required alignment, including padding between arguments. The caller must guarantee alignment when passing a foreign pointer.

Run the [native checks](../tests/alignment.plek), the [ABI probes](../tests/ffi.plek) and the [small-stack suite](../tests/small-stack.plek) with `make test`.
