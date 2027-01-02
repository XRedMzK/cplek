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
- With the default native layout, each ordinary field has a slot of at least four bytes. Narrow values occupy the low bytes of the slot. A 64-bit field uses an eight-byte slot. A native record of three bytes declared as three `u8` fields occupies 12 bytes. The same fields under `repr(C)` occupy 3 bytes.
- In both layouts, fields remain in declaration order. An ordinary field starts at the next byte offset satisfying its alignment. The largest field alignment determines the record alignment. The size rounds up to that boundary, so consecutive elements have the same alignment. Padding carries no user data. Use a defined encoding for files and network messages.
- `repr(C)` needs no library import. Import `<st-memory>` to query layout in a declaration, function or contract. `sizeof(T)` returns element stride in bytes, `alignof(T)` returns the required alignment and `offsetof(T, field)` returns the field's byte offset. Each returns a known `i32` value. An unknown field reports E0125 and a scalar passed to `offsetof` reports E0130.
- A [JSON API snapshot](api.md) includes offsets and field sizes. Changing the representation changes the text signature too. Review the API diff before sharing the new layout with callers.

## Bit-fields

Add `bits(N)` after an integer or boolean field type to store exactly N bits. In this example all three fields fit in one byte. Run `./plekc run examples/bit-fields.plek` to check the size and update the signed value.

```c
record Header repr(C) {
    kind: u8 bits(3)
    delta: i8 bits(4)
    ready: bool bits(1)
}
```

| Field | Bits in byte zero | Range |
| --- | --- | --- |
| `kind` | 0 through 2 | 0 through 7 |
| `delta` | 3 through 6 | −8 through 7 |
| `ready` | 7 | `false` or `true` |

The [C23 draft, section 6.7.2.1](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3096.pdf#page=123) leaves allocation order to the implementation. Here the [System V AMD64 bit-field rules](https://jyywiki.cn/OS/manuals/sysv-abi.pdf#page=19) apply to `repr(C)`. Native records use the same rule for explicitly sized bit-fields. Ordinary native fields retain the four-byte minimum slot.

- Each field fits entirely inside one naturally aligned unit of its declared integer type. Allocation starts at the next free bit, from least significant to most significant. If the remaining bits are insufficient, the field starts in the next unit. Different field types can share storage. A following ordinary field begins at or after the next free byte, subject to its own alignment.
- The width is a positive [constant expression](constants.md#sizes-and-layout) up to the number of bits in the declared type. `bool` requires exactly one bit. A bit-field contributes the alignment of its type to the record. Request stronger alignment on the enclosing record.
- Reads have the declared type. Signed fields use two's complement and sign extension. Assignments and constructors require that type and check the narrower range. Compound operations first check arithmetic in the declared type, then check the result against the field width. [E0217](diagnostics/README.md#bit-fields) fires before a lossy store.
- Every field needs an initializer. The compiler copies packed data with the enclosing record, including across calls and returns. A field update preserves neighboring bits, including changes made while evaluating the right-hand side. Concurrent updates to a shared byte need synchronization.
- A bit-field has no independent byte address. Taking its address, using it as an atomic or volatile memory operand or passing it to `offsetof` is invalid, even for a full-width field. A pointer to the enclosing record still supports normal checked field access.

See the [native bit-field tests](../tests/bit_fields.plek) for all 256 one-byte headers, widths 1 through 64, nested arrays, contracts and storage after heap growth.

### Choosing a bit offset

Use `bits(width) at(offset)` to leave a gap or to match a documented layout. The offset is a zero-based bit index from the start of this record. Both arguments accept [`i32` constant expressions](constants.md#sizes-and-layout). Each subsequent field starts at or after the previous field's end. The compiler rejects overlaps, a move backwards and a field that would cross the aligned unit of its type. Omitting `at` lets the compiler advance to the next unit when necessary.

```c
record Flags repr(C) {
    channel: u16 bits(4)
    quality: u16 bits(5) at(8)
    active: bool bits(1) at(15)
}

record Packet repr(C) { code: u8, flags: Flags }
```

Import `<st-memory>` for `bitoffset` and `bitwidth`. Both are compile-time `i32` values and can appear in contracts. Only bit-fields accept these queries. For ordinary members use `offsetof` in bytes. Try `./plekc run examples/bit-layout.plek`.

| Query | Result | Meaning |
| --- | ---: | --- |
| `sizeof(Flags)` | 2 | Bytes per element |
| `bitoffset(Flags, quality)` | 8 | First bit of the second byte |
| `bitwidth(Flags, quality)` | 5 | Five bits hold values from 0 to 31 |
| `bitoffset(Packet, flags.active)` | 31 | The nested record starts at byte 2 |

Run `./plekc api examples/bit-layout.plek --format=json`. The layout lists `bit_offset` relative to the immediate record and `bit_width` for each packed member. `offset` and `size` describe its aligned storage unit in bytes. Two members may share that unit. An explicit offset does not change the alignment rule for the entire record.

Match the external layout before passing a `repr(C)` value across the ABI. A gap represents unused bits. The [native ABI probes](../tests/ffi.plek) check register and stack values without generating C source, including a leading eight-byte gap, nested fields and callbacks. An entire eightbyte of padding consumes no argument or result register.

### Converting a record to an unsigned word

Import `<st-memory>` to use `pack_bits(record_value)` or `unpack_bits(RecordType, word)`. The [status example](../examples/packed-word.plek) decodes a byte and updates just its signed field.

```c
record Status {
    level: u8 bits(3)
    delta: i8 bits(4)
    ready: bool bits(1)
}

let status = unpack_bits(Status, 0xe5)
status.delta = 0
let encoded: u8 = pack_bits(status)
```

The original values are 5, −4 and true. The updated byte is `0x85`. Bit zero in the record corresponds to the least significant bit of the word. Each operation evaluates its argument once and returns a value copy. Neither function retains a reference. Both are allowed in contracts.

| Record size including padding | Word type |
| --- | --- |
| 1 byte | `u8` |
| 2 bytes | `u16` |
| 4 bytes | `u32` |
| 8 bytes | `u64` |

Only records composed entirely of named bit-fields and nested records of bit-fields qualify. The compiler rejects ordinary scalar members, unions and other sizes with [E0147](diagnostics/README.md#bit-fields). The word type must match exactly. For example, an `i16` input for a two-byte record reports E0102.

Each direction clears gaps and padding, including gaps in nested records. Packing a record received from a foreign caller cannot expose unnamed bits. `pack_bits(unpack_bits(T, word))` preserves every named bit and clears all others. Use a named field for any reserved bits that must survive a round trip. This operation describes a word value. Define the byte order separately for file and network I/O.

The [native checks](../tests/packed_words.plek) cover all byte and halfword patterns, wide signed fields, single evaluations, invalid layouts and masks. [ABI probes](../tests/ffi.plek) exercise nonzero padding supplied by an independent caller.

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

- Use an [`i32` constant expression](constants.md#sizes-and-layout) that evaluates to a positive power of two through 4096. Use an explicit type for a local with a storage request. The compiler rejects weaker requirements, including a record alignment below that of any member. The default native layout keeps its minimum four-byte field slots. As in the [C23 alignment rules](https://www.open-std.org/JTC1/SC22/WG14/www/docs/n3096.pdf#page=143), stronger requirements can increase alignment. C Plek rejects zero to catch accidental requests.
- Field alignment can increase the offset of that field and the alignment and stride of the containing record. Nested records and tagged payloads retain the requirement of their type. Arrays and heap buffers of a record use its full stride, including after resizing.
- Stack frames account for realignment, parameter slots and temporary copies in the stack budget. E0206 covers exhaustion before accessing the aligned frame. A stricter local does not change the function signature.
- `plekc api` retains explicit requests in public declarations. Its JSON layout includes the effective record alignment, the alignment of explicitly aligned fields, field offsets and stride. An alignment change can break an existing ABI.
- For `repr(C)` at a [foreign call](ffi.md), match the alignment and offsets of the external declaration. Pure tail padding consumes no return register. Stack arguments respect the strongest required alignment, including padding between arguments. The caller must guarantee alignment when passing a foreign pointer.

Run the [native checks](../tests/alignment.plek), the [ABI probes](../tests/ffi.plek) and the [small-stack suite](../tests/small-stack.plek) with `make test`.
