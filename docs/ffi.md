# Calling shared libraries on Linux x86-64

The native compiler writes the executable directly. The compiler and programs without `extern` declarations use static ELF. A program that declares a foreign function also needs the system loader at `/lib64/ld-linux-x86-64.so.2` and its declared libraries at execution time.

## First call

```c
#import from [standard] *

extern "libc.so.6" fn labs(value: i64) -> i64

fn main() {
    unsafe { print(labs(-5000000000)) }
}
```

The [complete example](../examples/ffi.plek) also clears two bytes in an array. Run it with `./plekc run examples/ffi.plek`. The expected lines are `5000000000`, `0` and `42`.

## What to check in review

1. Match the symbol, parameters and result to the target library's declaration. On this target [`labs`](https://man7.org/linux/man-pages/man3/abs.3.html) uses a signed 64-bit `long`. [`bzero`](https://man7.org/linux/man-pages/man3/bzero.3.html) writes a byte count and returns void. Here its untyped destination is specialized to `ptr<u8>`. Use a single declaration per symbol across the program, including private imports.
2. Use fixed-width integers, `bool` for C `_Bool`, `fp32` for `float` and `fp64` for `double`. [`repr(C)` records](layout.md) of these fields may cross by value or by pointer. Omit the result type for void. E0131 rejects C Plek strings, characters, native records and views. Pointer results, variadic functions and `long double` are unsupported.
3. Put each call in an `unsafe` block. E0128 identifies an unmarked call. The compiler checks argument types, mutability, visibility and conflicting borrows. Callers must also verify library behavior. No runtime type information from the shared object verifies a signature.
4. Pass `&a` to `ptr<const T>` and `&mut a` to `ptr<T>`. Existing [pointers](memory.md) use `p` or `mut p`. The callee receives the address alone. Supply lengths separately, in the units that the function expects. Ensure the entire range is valid, including for an empty buffer. Keep ownership in the caller. The library must respect read-only access and valid field values, finish all access before returning and never retain, resize or free the storage. An incorrect declaration or an out-of-bounds foreign operation can corrupt memory or crash the process.

A typical module makes `extern` private and publishes a wrapper with checked lengths and explicit effects. [API snapshots](api.md) include a public declaration's library and signature.

## Returning and passing records

[`ldiv`](https://man7.org/linux/man-pages/man3/div.3.html) returns two signed long integers. In [the example](../examples/ffi-records.plek) the quotient and remainder arrive together.

```c
record Division repr(C) { quot: i64, rem: i64 }
extern "libc.so.6" fn ldiv(n: i64, d: i64) -> Division
```

Run `./plekc run examples/ffi-records.plek` to see `-3333333333` and `-2`. A value argument snapshots every field before evaluating the next argument. A `ptr<Division>` passes one address instead. Distinct record names remain distinct types even with identical layouts.

## Integer and floating-point registers

Run `./plekc run examples/ffi-math.plek`. The [example](../examples/ffi-math.plek) calls [`hypot` and `hypotf`](https://man7.org/linux/man-pages/man3/hypot.3.html) and [`ldexp`](https://man7.org/linux/man-pages/man3/ldexp.3.html) in `libm.so.6`. The output is `5.0`, `13.0` and `0.375`. The final call takes its first argument in XMM0, its integer exponent in EDI and returns a double in XMM0.

Under the [System V AMD64 calling convention](https://jyywiki.cn/OS/manuals/sysv-abi.pdf#page=24), integers and addresses use RDI, RSI, RDX, RCX, R8 and R9 in order. Floating-point arguments use XMM0 through XMM7 independently. Each register holds at most one eight-byte part of an argument.

For a `repr(C)` record up to 16 bytes, the adapter classifies each eight-byte part separately, including the fields of nested records at their actual offsets. Any integer or boolean in a part selects an integer register. A part containing only floats and padding uses an XMM register. For example, two adjacent `fp32` fields can share one XMM register. If either bank lacks space for the whole record, the entire argument goes to the stack. Later arguments can use the remaining registers. Larger records always go to the stack.

Small record results use RAX and RDX for integer parts and XMM0 and XMM1 for floating-point parts. A mixed pair uses RAX and XMM0 in either order. For larger results a hidden destination consumes RDI. The adapter preserves the caller's SSE rounding environment, including across nested calls. A synchronous callback executes with the C Plek environment saved at its enclosing call and restores the foreign environment on return. See the [independent probes](../tests/ffi.plek).

## Synchronous callbacks

[The sort example](../examples/ffi-sort.plek) gives the system [`qsort`](https://man7.org/linux/man-pages/man3/qsort.3.html) a C Plek comparator. The caller of `sort` only needs a mutable view. The wrapper computes the count and width, and the foreign call stays visible at the point where addresses cross the boundary.

```c
private extern "libc.so.6" fn qsort(
    base: ptr<i32>,
    count: u64,
    width: u64,
    compare: fn(ptr<const i32>, ptr<const i32>) -> i32
)

fn sort(values: mut view i32) {
    if len(values) < 2 { return }
    unsafe {
        qsort(&mut values, u64(len(values)), u64(sizeof(i32)), &ascending)
    }
}
```

`&ascending` takes the address of a named C Plek function. The compiler checks the complete signature including mutability, record identity and return type. The comparator compares elements directly, so the distance between the smallest and largest `i32` cannot overflow. Run `./plekc run examples/ffi-sort.plek` to sort both extremes and repeated values.

- Use `fn(...)` only in a foreign parameter list. A callback can take and return the same scalar and record values as an import. Its pointer parameters borrow one non-null, correctly aligned object for the duration of the callback. D2 reports E0207 for a null argument and E0204 for indexing beyond the single element. The location is the callback parameter, the earliest declaration available to C Plek.
- The library must call synchronously on the same thread, provide valid live storage with exclusive access for writable pointers, and discard callback addresses before returning. For a foreign callback, captures, nested function types, [stored native function values](functions.md), asynchronous calls, foreign unwinding and retained pointers are unsupported. The check for an inactive adapter (E0212) cannot validate the lifetime of a saved address.
- The adapter saves the foreign caller's preserved registers and restores the active C Plek call and byte budgets on re-entry. Nested calls can enter another library and return. Guards cover C Plek frames. The stack use of foreign code is outside the compiler's control.
- Each call's global borrow check follows the callbacks supplied at that site, including functions they call. Pointer ownership and output bounds inside foreign code remain part of the manual review.
- A signature mismatch reports E0131. [D2](diagnostics/README.md) includes the required and supplied signatures and both declarations. Public callback types are part of `plekc api` output.

## Linking and calling convention

Specify a plain library name of 1–255 ASCII bytes. The first byte is a letter, digit or underscore. Subsequent bytes can also include `.`, `-` and `+`. Paths and loader substitutions are rejected. The compiler emits one `DT_NEEDED` per distinct name, including declarations from imported modules. Symbols resolve in the [loader's normal search scope](https://man7.org/linux/man-pages/man8/ld.so.8.html). A library name requests a dependency and does not pin the provider or version of an individual symbol.

`check`, `api` and `build` never open the library. Running an executable loads all dependencies and resolves all declared symbols before `main`, even unused ones. A loader error goes directly to stderr. On glibc a missing library or symbol normally gives exit status 127. Such messages are outside the compiler's JSON protocol. C Plek uses direct Linux process exit. Avoid relying on automatic flushing of foreign buffered I/O or on library exit handlers.

The [System V AMD64 ABI, section 3.2](https://jyywiki.cn/OS/manuals/sysv-abi.pdf#page=24) assigns integer arguments to RDI, RSI, RDX, RCX, R8 and R9 in order. Further arguments go on the stack. A generated adapter aligns the stack to 16 bytes before the call, passes only the address part of a borrowed pointer and normalizes narrow scalar results in RAX. Ordinary C Plek calls keep their own convention.

The ELF writer emits [program headers](https://gabi.xinuos.com/elf/07-pheader.html) and [dynamic tables](https://gabi.xinuos.com/elf/08-dynamic.html) directly. Relocations target a separate writable page covered by GNU RELRO. Code stays read-only and the stack is marked non-executable. [Native tests](../tests/ffi.plek) inspect the headers and call glibc and an independently encoded test library.
