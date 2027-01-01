# C Plek development notes

Record a small example and its impact when a language feature makes the compiler or its tests harder to write. These notes describe observations. Proposed syntax still needs a design review. See also [the original feedback](https://github.com/XRedMzK/cplek/issues/15).

## Writing the compiler

- [ ] **Boolean operators.** Checking a range such as `0 <= index < length` takes two branches or a helper. The lexer has separate functions just to combine two conditions. Specify short-circuit evaluation before adding logical operators. Test that the second operand can safely index a buffer.
- [ ] **Names and scope.** Adding a function called `condition` broke an existing parameter of `guard` in a different function. I renamed the new function to `contract_check`. Consider separate namespaces for calls and local values, or at least show both declarations in E0103.
- [ ] **Compiler data structures.** A symbol occupies the same index in `names`, `types`, `lengths`, `locations` and `fixed`. A forgotten assignment can leak state to the next lexical scope. Explore records, typed collections and local buffers.
- [ ] **Literal readability.** The lexer spells a quote as 34 and a backslash as 92. A checked conversion between a Unicode scalar and `char` would let code compare named characters directly. The ELF emitter also needs hexadecimal integer literals and byte buffers.
- [ ] **Bootstrapping new features.** The standalone compiler can now parse `+=`, but using it in its own source would exclude the v0.4.0 seed. Define a documented minimum seed and an upgrade process before adopting new syntax in the compiler.
- [ ] **Numeric context.** The standalone parser emits code as it parses. An untyped literal on the left of a comparison can require a later operand's type. A typed intermediate representation would avoid relying on lookahead and enable compile-time checks.
