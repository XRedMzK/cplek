# Function contracts

The v0.3.0 design covers preconditions and postconditions on ordinary functions. A caller must satisfy each `requires` clause. A function must satisfy each `ensures` clause on every normal return.

## A checked division

```c
#import from [standard] *

fn divide(a: u32, b: u32) -> u32
    requires b != 0
    ensures result <= a
{
    return a / b
}

fn main() {
    print(divide(8, 2))
}
```

Run [this program](../examples/contracts.plek) with `./plekc run examples/contracts.plek` to print `4`. For unsigned integer division, a nonzero divisor guarantees that the quotient is at most the dividend.

## Syntax and scope

- Write zero or more `requires` clauses followed by zero or more `ensures` clauses after the signature and before the opening brace. Each clause contains one expression. Line breaks are optional. These words introduce clauses only in that position. Existing identifiers keep their meaning elsewhere.
- Each predicate must have type `bool`. Import `<st-bool>` or `[standard]` as for an `if` condition. Normal type, conversion and arithmetic rules apply.
- Predicates can use literals, the function's parameters, comparisons, built-in arithmetic, numeric conversions and the built-in addition functions. They cannot read globals or body locals, assign variables, print, call user functions or invoke an overloaded operator. A predicate must be safe to repeat without changing program state.
- In an `ensures` expression, `result` is the value being returned, with the declared return type. Parameter names refer to their values on entry, even if the body reassigns them. A function with postconditions cannot name a parameter `result`. The name has no special meaning outside postconditions.
- Procedures without a return value can use `requires` only. Contracts on `main` and user-defined operators are outside this version.

## Evaluation

1. Type-check every clause, including those on unused functions. Resolve contracts before checking calls so forward calls follow the same rules as calls to earlier declarations.
2. Evaluate and convert arguments once from left to right. Check preconditions in source order before the first body statement.
3. On each return path, evaluate the return expression once and convert it to the declared type. Check postconditions in source order against this value and the original arguments. Pass the value to the caller only if every check succeeds. Effects already performed by the body remain visible.
4. Stop at the first failure. A checked arithmetic error inside a predicate retains its usual arithmetic diagnostic. A well-typed predicate that evaluates to false produces a contract failure.

The compiler rejects a known violation during `check`, `build` or `run`. It can substitute known arguments at a call for a precondition and a known return value at a `return` for a postcondition. For example, `requires b != 0` fails for a known zero even if `a` is unknown. A function with `ensures result > 0` and `return 0` fails during checking. The compiler does not execute user functions to prove predicates. When it lacks a value, generated code checks the contract at runtime. Runtime checks are enabled in native, C and LLVM output.

Static checking covers known integers, checked integer operations, direct comparisons of decimal or character literals and boolean literals. Floating-point calculations and postconditions that depend on the caller's arguments are checked at runtime. When a clause needs a runtime value, later clauses also run in order at runtime. This lets `requires b != 0` guard a later predicate containing `a / b`.

## Diagnostics

The following changes are independent edits to the division example. Count the import as line 1.

| Edit | Outcome | Primary position | Related position at D2 |
| --- | --- | --- | --- |
| Replace line 4 with `    requires b` | `E0102 TYPE_MISMATCH`, expected `bool`, received `u32` | `b` at 4,14 | Parameter declaration |
| Replace the second argument on line 11 with `0` | `E0401 PRECONDITION_FAILED` during checking | `requires` at 4,5 | `call` at 11,11 |
| Replace line 7 with `    return a + 1` | `E0402 POSTCONDITION_FAILED` at runtime for `divide(8, 2)` | `ensures` at 5,5 | `return_site` at 7,5 |

Contract failures exit with status 1. In text and JSON the primary position identifies the clause. D0 retains the five basic fields. D1 adds the human explanation, `function` and the original clause text in `contract`. D2 also identifies the call or return with a separate `file`, `line` and `column`. All positions use the [usual one-based coordinates](diagnostics/README.md).

## Scope of this release

The first implementation covers [preconditions](https://github.com/XRedMzK/cplek/issues/10) and [postconditions](https://github.com/XRedMzK/cplek/issues/19). General proof across function bodies, contracts on operator declarations, user-defined pure functions inside predicates and recovery after a failed contract remain future work.
