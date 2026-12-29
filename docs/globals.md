# Global objects and declarative IR

File-scope objects are emitted through the Tensorium dialect before LLVM
lowering. This document describes the implemented subset, not C99 conformance.

## Source layout

```text
include/tensorium/Dialect/Tensorium/IR/
  TensoriumOps.td          # Shared operation base and includes
  TensoriumMemoryOps.td    # Allocation, accesses and pointer operations
  TensoriumGlobalOps.td    # Global definitions/declarations and addresses
  TensoriumEnums.td        # Pointer predicates and object linkage
  TensoriumAttrs.td        # Symbolic global address initializers
  TensoriumEnums.h         # Public generated enum declarations
include/cc1/AST/ConstantExpr.hpp
include/cc1/AST/AddressConstant.hpp
lib/AST/ConstantExpr.cpp
lib/AST/AddressConstant.cpp
lib/CodeGen/MLIRGenGlobals.cpp
Tests/CodeGen/Globals/
Tests/Conversion/LLVM/
```

ODS generates operation classes, builders, accessors, assembly parsers/printers
and structural verification. Global symbol resolution and initializer/type
relationships use C++ verifiers. Native conversion remains in
`TensoriumToLLVM.cpp`. Neither the AST nor Sema depends on MLIR.

## Supported subset

- Compatible file-scope declarations and tentative definitions share one symbol.
  An initialized definition takes precedence over tentative definitions and
  `extern` declarations. Duplicate initialized definitions are diagnosed.
- External declarations use private MLIR symbol visibility, as required by
  `SymbolOpInterface`. This does not make the native object internal: its
  Tensorium linkage remains external and the linker resolves the object.
- Internal (`static`) and external object linkage are preserved independently
  of MLIR symbol visibility. Tentative definitions become zero definitions in
  their translation unit, using strong external linkage rather than common symbols.
- Integer initializers support typed literals, integral arithmetic conversions,
  unary arithmetic/bitwise/logical operators, integer arithmetic, bitwise, shift
  and comparison operators, and lazy `&&`, `||` and `?:`. Evaluation uses target
  widths, unsigned wraparound and checked signed arithmetic. Evaluated division
  by zero, invalid shifts and signed overflow are diagnosed; skipped arms are not
  evaluated. Evaluated comma expressions are rejected in static initializers.
- Supported scalar, pointer and complete fixed-array objects can be
  zero-initialized. A pointer initializer converted from a null pointer constant
  is also supported. Const objects carry the constant marker.
- Pointer globals can be initialized with `&object`, including addresses of
  `extern` objects, internal objects, and other pointer globals. Compatible
  pointee-qualification conversions and const pointer objects are supported.
  These initializers use `#tensorium.global_address<@object>` and lower to an
  LLVM global initializer region containing `llvm.mlir.addressof` and
  `llvm.return`. The linker resolves the address; no startup function runs.
- Static array addresses support array-to-pointer decay, constant indexing,
  pointer addition/subtraction and nested arrays. Examples include `values`,
  `&values[2]`, `values + 4`, `matrix[1]` and `&matrix[1][2]`. The shared AST
  address evaluator preserves array dimensions and checks every arithmetic step.
  A final one-past pointer is allowed, including for a scalar treated as an array
  of one element; an intermediate one-past array cannot be traversed further.
- Loads, stores, address-taking and array access use `tensorium.get_global`.
  Automatic locals continue to use declaration-specific SSA/storage decisions.
- External objects can be resolved by separately compiled native C code.

Example raw IR:

```mlir
module attributes {llvm.data_layout = "e-p:64:64"} {
  tensorium.global external @counter : i32 {initial_value = 3 : i32}
  tensorium.global internal @zero : i32 {initial_value = unit}
  tensorium.global external @pointer : !tensorium.ptr<i32> {initial_value = #tensorium.global_address<@counter>}
  tensorium.global external @provided_elsewhere : i32 {sym_visibility = "private"}
  func.func @read() -> i32 {
    %p = tensorium.get_global @counter : !tensorium.ptr<i32>
    %v = tensorium.load %p : !tensorium.ptr<i32>
    return %v : i32
  }
}
```

For an array element, the attribute carries a typed GEP index path:

```mlir
#tensorium.global_address<@values[0, 2]>
#tensorium.global_address<@matrix[0, 1, 2]>
```

An omitted path retains the original complete-object address syntax. The first
index selects the complete object (zero, or a final one-past value of one).
Subsequent indices select array elements. Symbol verification checks each
index, intermediate bounds and the final pointee type. Symbol renaming preserves
both the referenced symbol and its path.

An explicit object pointer cast can change the final pointee type. For example,
`(unsigned char *)&words[1] + 1` for an array of 32-bit integers becomes
`#tensorium.global_address<@words[0, 1] as i8 bytes 1>`. The original path
selects the second integer. The byte displacement selects its second byte.
CC1 checks each offset against the original bounds. LLVM lowering checks that
the residual byte displacement fits inside the selected object and emits an
additional byte GEP only when needed.

LLVM lowering uses the referenced object's converted type and emits a typed
`llvm.getelementptr` in the initializer region. Index constants use the data
layout's GEP index width, which may differ from its pointer width. An index that
cannot be represented in that signed width is rejected. Native element strides
are determined by LLVM from the types and target layout, without host byte-offset
calculations or runtime initialization stores.

Pointer comparisons now use generated `PtrPredicate` enum attributes:
`tensorium.ptr_cmp ne %a, %b : !tensorium.ptr<i32>`. The generic representation
stores a validated integer enum attribute rather than a free-form string.
Old generic IR containing a string-valued predicate must be updated.

Array addresses can also initialize `void *` or `const void *` globals. The
index path is still verified against the referenced object's complete type
before the destination pointee is erased. Converting to a void pointer never
bypasses intermediate array bounds. The native driver integration fixture
[`write_global_array.c`](../Tests/Driver/fixtures/write_global_array.c) checks
array slices, nested-array element addresses and final one-past pointers through
both driver commands at `-O0` and `-O2`.

## Byte-array initializers and string literals

A string `initial_value` on `tensorium.global` defines exactly the bytes of a
one-dimensional `!tensorium.array<N, i8>`. The byte count must equal `N`; the
dialect adds neither padding nor a terminator. Embedded zeros remain part of the
attribute. This form can represent arbitrary byte data, independently of C.

CC1 uses this representation for narrow string literals. It appends one final
zero, emits an internal constant global with a generated non-C symbol name, and
obtains its address through `tensorium.get_global` and array decay. Storage is
module-wide, including for literals evaluated inside loops. Literal occurrences
are separate objects; identical contents are not pooled. LLVM lowering preserves
the string attribute directly as an LLVM global byte-array initializer.

Character literals also participate in the target-width integer constant
evaluator. The address evaluator now identifies a string literal as a distinct
AST-owned static-storage root, alongside file-scope objects. Array decay,
constant offsets, addresses of elements and final one-past pointers reuse the
existing typed path and bounds checks, including the terminating zero. No MLIR
symbols are created by this evaluation. CodeGen maps literal roots to the same
internal byte-array symbols used by ordinary string expressions and writes
`GlobalAddressAttr` initializers with typed element paths. Examples include
`const char *p = "Hello"`, `char *tail = "Hello" + 2`, `void *p = "Hello"` and
`char (*p)[6] = &"Hello"`. Initializing a const-qualified pointer preserves its
constant marker independently of pointee qualifiers. There are no runtime
initialization stores or constructor functions.

Character arrays also accept direct narrow string initializers. Their bytes are
stored under the user-declared array symbol; no separate literal object is needed.
Unknown bounds are inferred with room for a final zero. Explicit bounds may
omit only that final zero, or provide extra zero-filled elements. Mutable arrays
remain writable, while arrays of const characters receive the constant marker.
Prior compatible declarations participate in bound completion. See the
[character-array initializer tests](../Tests/CodeGen/Literals/README.md#character-arrays-initialized-by-strings).
See the [literal test guide](../Tests/CodeGen/Literals/README.md).

## Floating constants and numeric array initializers

File-scope `float` and `double` objects accept decimal literals, integer
constants, casts between floating types, unary signs and constant arithmetic
with `+`, `-`, `*` and `/`. CodeGen uses `llvm::APFloat` at each expression's
precision. For example, `double x = 0.1f` widens the rounded binary32 value.
Calls and loads of other global variables cannot supply constant values.

One-dimensional integer, `float` and `double` arrays accept brace lists with
inferred or explicit bounds. Explicit values convert to the element type.
Missing elements receive zero and excess initializers are rejected. The
`initial_value` may be a rank-one dense tensor with the array's exact extent
and element type. Arrays containing only positive floating zeros or only
integer zeros use the compact unit initializer. Explicit negative zeros retain
their sign in the dense data. LLVM globals preserve this typed data. Scalar
brace initializers and single braces around character-array strings are also
supported. See the [initializer guide](../Tests/CodeGen/Initializers/README.md).

Integer globals and integer array elements can use `sizeof` on complete
fixed-size objects, including structures and unions. The [record size
fixture](../Tests/CodeGen/Globals/valid/record_sizeof.c) checks both forms.

## Remaining work

Complete C99 static-initializer legality checking in Sema is still missing.
The current evaluator is called by CodeGen, so semantic-only checking can accept
an initializer that emission rejects. Unsupported cases include `long double`,
general aggregate/designated initializers, volatile accesses and static local storage.
The native driver compiles and links multiple translation units; each frontend
invocation handles one translation unit.

## Validation

The C fixtures test merging declarations, linkage, local shadowing, zero storage,
integer arithmetic, scalar and array address relocations (including cross-file linkage),
and rejection diagnostics. Loading another pointer variable is not a static
address constant and is rejected. Structural
checks verify that repeated declarations produce exactly two globals in the
declaration fixture and introduce no automatic allocation. MLIR fixtures cover
symbol/type errors, initializers, enum validation and LLVM conversion round trips
with explicit 32-bit, 64-bit and mixed pointer/index-width data layouts. Array
fixtures check constant offsets, multidimensional row boundaries, final one-past
positions, invalid paths and indices outside the target GEP index width. An IR-level test verifies that
symbol renaming updates references nested inside the address attribute.
AST-level boundary tests cover target-dependent `long` widths, signed overflow,
unsigned wraparound and sign extension without depending on MLIR.
Runtime fixtures compile and execute at `-O0` and `-O2` when the tools are available.

```sh
cmake --build "$HOME/Developer/build/tensorium-llvm24" -j 2 &&
ctest --test-dir "$HOME/Developer/build/tensorium-llvm24" \
  -R 'mlir_global_|tensorium_to_llvm_|mlir_codegen|mlir_cli|sema|ast_constant_expr' \
  --output-on-failure
```
