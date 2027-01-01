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
2. Use fixed-width integers and `bool` for C `_Bool`. [`repr(C)` records](layout.md) of these fields may cross by value or by pointer. Omit the result type for void. E0131 rejects C Plek strings, characters, native records and views. Pointer results, variadic functions and floating-point parameters are unsupported.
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

These records contain only integer-class fields. Under the [AMD64 parameter and return rules](https://jyywiki.cn/OS/manuals/sysv-abi.pdf#page=24), up to eight bytes take one register. Nine through sixteen bytes take two. If the remaining registers cannot hold the entire record, it goes on the stack and later scalars can use the unused registers. Larger records always go on the stack. For results of up to sixteen bytes the adapter reads RAX and, when needed, RDX. For larger results it passes a hidden destination in RDI, shifting the explicit arguments by one register.

## Linking and calling convention

Specify a plain library name of 1–255 ASCII bytes. The first byte is a letter, digit or underscore. Subsequent bytes can also include `.`, `-` and `+`. Paths and loader substitutions are rejected. The compiler emits one `DT_NEEDED` per distinct name, including declarations from imported modules. Symbols resolve in the [loader's normal search scope](https://man7.org/linux/man-pages/man8/ld.so.8.html). A library name requests a dependency and does not pin the provider or version of an individual symbol.

`check`, `api` and `build` never open the library. Running an executable loads all dependencies and resolves all declared symbols before `main`, even unused ones. A loader error goes directly to stderr. On glibc a missing library or symbol normally gives exit status 127. Such messages are outside the compiler's JSON protocol. C Plek uses direct Linux process exit. Avoid relying on automatic flushing of foreign buffered I/O or on library exit handlers.

The [System V AMD64 ABI, section 3.2](https://jyywiki.cn/OS/manuals/sysv-abi.pdf#page=24) assigns integer arguments to RDI, RSI, RDX, RCX, R8 and R9 in order. Further arguments go on the stack. A generated adapter aligns the stack to 16 bytes before the call, passes only the address part of a borrowed pointer and normalizes narrow scalar results in RAX. Ordinary C Plek calls keep their own convention.

The ELF writer emits [program headers](https://gabi.xinuos.com/elf/07-pheader.html) and [dynamic tables](https://gabi.xinuos.com/elf/08-dynamic.html) directly. Relocations target a separate writable page covered by GNU RELRO. Code stays read-only and the stack is marked non-executable. [Native tests](../tests/ffi.plek) inspect the headers and call glibc and an independently encoded test library.
