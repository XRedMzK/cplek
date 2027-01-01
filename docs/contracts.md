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
