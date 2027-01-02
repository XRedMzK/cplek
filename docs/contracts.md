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

Run [this program](../examples/contracts.plek) with the [stream interface](bootstrap.md) to print `4`. For unsigned integer division, a nonzero divisor guarantees that the quotient is at most the dividend.

## Syntax and scope

- Write zero or more `requires` clauses followed by zero or more `ensures` clauses after the signature and before the opening brace. Each clause contains one expression. Line breaks are optional. These words introduce clauses only in that position. Existing identifiers keep their meaning elsewhere.
- Each predicate must have type `bool`. Import `<st-bool>` or `[standard]` as for an `if` condition. Normal type, conversion and arithmetic rules apply.
- Predicates can use literals, the function's parameters, comparisons, built-in arithmetic, [bitwise operations](integers.md#bitwise-operations), numeric conversions and view lengths. They cannot read globals or body locals, assign variables, print, call user functions. A predicate must be safe to repeat without changing program state.
- In an `ensures` expression, `result` is the value being returned, with the declared return type. Parameter names refer to their values on entry, even if the body reassigns them. A function with postconditions cannot name a parameter `result`. The name has no special meaning outside postconditions.
- Procedures without a return value can use `requires` only. The entry point cannot have contracts.

## Evaluation

1. Type-check every clause, including those on unused functions. Resolve contracts before checking calls so forward calls follow the same rules as calls to earlier declarations.
2. Evaluate and convert arguments once from left to right. Check preconditions in source order before the first body statement.
3. On each return path, evaluate the return expression once and convert it to the declared type. Check postconditions in source order against this value and the original arguments. Pass the value to the caller only if every check succeeds. Effects already performed by the body remain visible.
4. Stop at the first failure. A checked arithmetic error inside a predicate retains its usual arithmetic diagnostic. A well-typed predicate that evaluates to false produces a contract failure.

The native compiler checks contract syntax, operand types and purity at compile time. Generated code evaluates the predicates at runtime. A guard such as `b != 0 && a / b > 0` suppresses the division when `b` is zero.

## Diagnostics

A failed precondition reports E0401. A failed postcondition reports E0402. Both terminate with status 1. The [tests](../tests/programs/conditions.plek) exercise multiple conditions and preservation of original scalar arguments. Mutable view contents have no saved snapshot, so a postcondition can inspect their length but cannot read their elements.

## Locate a failed check

```sh
./plekc run examples/contracts.plek --format=json --diagnostics=D2
```

The unmodified example prints `4`. Change `divide(8, 2)` to `divide(8, 0)` and run the command again. The process exits with status 1 before entering the body. Stderr contains one [JSON report](diagnostics/README.md#runtime-diagnostics). A program created by `plekc build` uses the flags selected when it was compiled.

| Level | Report |
| --- | --- |
| D0 | `E0401 PRECONDITION_FAILED` or `E0402 POSTCONDITION_FAILED` and the full range of the failing clause. |
| D1 | Adds a message, the function name and the original `contract` text from its keyword through its last token, including internal comments and whitespace. |
| D2 | Adds the `call` that violated a precondition or the `return_site` that violated a postcondition. |

Locations use one-based Unicode scalar columns and an exclusive end. The call range starts at the function name for a named call. A call through a function value can start at the opening parenthesis after the expression. For a synchronous foreign callback the location identifies the active C Plek call into the foreign library. A postcondition refers to the executed return statement, including its value expression.

JSON D1 and D2 executables contain the source text of contracts. Keep sensitive data out of those clauses. The default text mode still reports the short code. If evaluating a clause itself raises an arithmetic or bounds error, the original error takes precedence.

## Inspect the evaluated comparison

D2 records the last comparison executed inside the failing clause. Its `last_comparison` identifies the operator and its range, operand `type`, both evaluated operands and the boolean `matched`. The report uses values captured during evaluation. It never evaluates the predicate a second time.

For `requires z != 0 && 10 / z > 1` the data depends on the argument.

| `z` | Last operator | `operands` | `matched` |
| ---: | --- | --- | --- |
| 0 | `!=` | `[0, 0]` | `false` |
| 6 | `>` | `[1, 1]` | `false` |

With zero the short-circuit guard skips the division. With six the integer quotient is one. In a negated condition such as `requires !(z > 7)` the comparison itself can be true even when the clause fails.

- Integers keep their full decimal value. Boolean operands use 0 and 1. Enum operands use the declared discriminants. A length comparison reports lengths.
- Floating-point comparisons use `raw_bits` in place of `operands`. The unsigned integers preserve NaN payloads, signed zero and infinities without using nonstandard JSON numbers.
- If the failing clause reaches no comparison or the last comparison involves characters or function values, `last_comparison` is absent. A previous clause cannot supply evidence for a later one. Only the two compared values appear. A view element compared directly can reveal its value, so handle detailed reports as program data.
