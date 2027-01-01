# Native migration examples

These C Plek sources preserve previous designs for type objects, wider numbers, user-defined conversions, saturating arithmetic and package loading. They are inputs for future porting work. The native compiler does not yet support them. The [fp32 neuron](../../examples/neuron.plek) now runs in the native suite. The [runnable examples](../../examples/) match the current compiler.

The historical [v0.5.0 regression suite](https://github.com/XRedMzK/cplek/tree/v0.5.0/tests) documents previous behavior. Bring back each applicable acceptance and rejection case with its native implementation.
