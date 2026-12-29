# Numeric array initializer lists

The supported C99 subset includes one-dimensional integer, `float` and
`double` arrays with brace initializers at file scope and in automatic storage.

```c
int values[] = {1, 2, 3};
int padded[8] = {1, 2};
int zeros[8] = {0};
float samples[4] = {-0.0f, 0.25f};
double coefficients[] = {1.5, 2.0, 3.5};
```

An omitted bound is inferred from the number of explicit elements. A compatible
prior declaration can supply the bound, and completion updates earlier
declarations of the same object. An inferred type is completed at the end of
its list, so `int a[] = {sizeof(a)}` is rejected for using an incomplete type.
Missing elements receive zero. Extra elements
are diagnosed. Trailing commas are accepted. Each element undergoes the normal
scalar initializer conversion, including conversions to narrow integer types.
Const qualifiers are preserved. Incomplete typedef array types remain unchanged
when individual variables acquire different bounds.

The parser retains lists as `InitListExpr` nodes used only in initializer
contexts. `ParseInit.cpp` owns recursive initializer syntax; Sema types each
entry without turning the whole list into an ordinary expression. Scalar braces
such as `int n = {42}` and element braces such as `int a[] = {{1}, 2}` are
supported. Character-array strings can be enclosed in braces as well.

Static storage requires supported constant expressions. Tensorium global
arrays carry a matching rank-one dense tensor attribute. Integer zeros and
positive floating zeros can use a compact unit initializer for the whole array.
The [floating fixture](valid/floating_array.c) checks precision changes and
verifies that explicit negative zero survives next to implicit positive zero.
The [dot product](valid/dot.c) combines global and local arrays and prints
`Result = 32.000000`.

Automatic arrays receive independent entry-block storage. Explicit elements are
evaluated once and stored at the declaration; the implementation chooses
left-to-right evaluation. C99 leaves side-effect order among initializer
expressions unspecified, as discussed in [WG14 defect report 208](https://www.open-std.org/JTC1/SC22/WG14/issues/c99/issue0208.html).
Omitted elements are zeroed after the explicit stores. `tensorium.zero_fill`
records the typed element pointer and static count, with a write memory effect.
LLVM lowering computes allocation stride from the module data layout and emits
one non-volatile `llvm.memset`, using the target pointer width for its length.
The range must fit live writable storage; this operation adds no runtime bounds
checking. Native zero filling stays at the declaration, including inside loops.
The MemRef compatibility path does not support this bulk initialization.

## Validation

All tests use real C or MLIR files. `initializer_frontend` checks parsing, typed
AST dumps, inferred bounds, conversions and diagnostics without MLIR on all three
target presets. `InitListIRTests.cpp` checks dense global values, compact zeros,
parameter writes discovered inside lists, readonly scalar SSA, evaluation counts,
loop placement, bounded IR size and LLVM memset length/type. Conversion fixtures
also exercise layouts with eight-byte allocation strides for i32 and f32.

Native fixtures run at `-O0` and `-O2`, including through both drivers. They cover
dynamic expressions, mutations, independent copies, zero padding reset in loops,
large arrays, signed/unsigned values, braced scalars and pointers, prior extern
declarations and typedef completion. Rejection cases cover malformed lists,
excess elements, incompatible types, invalid constant expressions and const
writes.

Multidimensional/record/union initialization, pointer array lists,
designators and static local storage remain separate work. Empty brace lists
are rejected in C99 mode. Deeper nested scalar brace lists are not supported.

```sh
cmake --build "$HOME/Developer/build/tensorium-llvm24" -j 2 &&
ctest --test-dir "$HOME/Developer/build/tensorium-llvm24" \
  -R 'initializer|zero_fill|driver_.*initializers' --output-on-failure
```
