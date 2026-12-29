# Tensorium MLIR backend architecture

The Tensorium dialect, scalar Tensorium-to-MemRef compatibility conversion,
direct Tensorium-to-LLVM conversion and `tensorium-opt` are implemented.
`cc1_codegen` emits typed object memory, fixed-size array objects, pointer
derivation, nulls, comparisons and differences, alongside `arith`, `cf` and
`func`. MemProtect, dedicated pipeline libraries and the protection runtime
described below remain planned components.

`--emit-mlir` prints raw Tensorium IR with target layout and triple attributes.
`tensorium-opt --convert-tensorium-to-llvm` lowers supported C memory and
`arith/cf/func` directly to the LLVM dialect. The MemRef conversion remains
available for its scalar subset. Native tests exercise both paths and execute
generated programs at `-O0` and `-O2`. See [C memory support](memory.md).

## Current frontend generation policy

The frontend performs a declaration-use analysis before emitting each function.
Read-only, non-addressed scalar parameters and eligible initialized automatic
locals are bound directly to SSA values. Writing through a pointer remains a
memory access but does not require storage for an unchanged pointer variable.
Modified or address-observable objects and fixed-size arrays retain Tensorium
memory operations.

### Floating-point scalars

The frontend lowers decimal literals with an `f` or `F` suffix to `f32` and
unsuffixed decimal floating literals to `f64`. It parses the source spelling
with `llvm::APFloat` at the destination precision, rounding ties to even.
Nonzero subnormals are supported. Overflow and nonzero literals that round
to zero produce a range error. Unary plus preserves the operand. Unary minus
uses `arith.negf` to flip the sign, including for zero.

Sema applies the usual arithmetic conversions to mixed operands. CodeGen
emits `arith.addf`, `arith.subf`, `arith.mulf` and `arith.divf` in the
common type without fast-math flags. For compound assignments it evaluates
the destination address once, computes in the common type and converts the
result back to the destination type before storing and returning it.
Prefix updates return the new value and postfix updates return the old one.

Direct nonvariadic functions accept and return `float` and `double`.
`emitArithmeticConversion` handles explicit casts and implicit conversions
in local initializers, assignments, arguments and returns. It uses
`arith.extf` and `arith.truncf` to change precision. The C integer type
selects the signed or unsigned operation for conversions between integers
and floating-point values. Conversion to an integer other than `_Bool`
truncates toward zero when the result is representable. CodeGen emits no
runtime range check. Conversion to `_Bool` uses `arith.cmpf une` against
zero, so both signed zeros yield false and NaN yields true.

### Comparisons

`emitComparison` produces an `i1` with `arith.cmpi`, `arith.cmpf` or
`tensorium.ptr_cmp` after Sema converts the operands to their common type.
A branch on a comparison consumes the result directly. A comparison used
as a C value extends the result to `int` with `arith.extui`.

Floating comparisons use ordered predicates for `==`, `<`, `>`, `<=` and
`>=`. Only `!=` uses the unordered predicate `une`, so it is true when
either operand is NaN. Both signs of zero compare equal.

### Scalar conditions

`emitCondition` uses `emitScalarToBool` for direct scalar conditions in
`if`, `while`, `for`, `!`, `&&`, `||` and `?:`. The same helper handles
arithmetic conversions to `_Bool`. For `float` and `double`, it compares
the value with zero at the original precision using `arith.cmpf une`.
The resulting `i1` feeds the branch directly. Both signed zeros are false.
Subnormals, infinities and NaNs are true.

### Floating-point tests

The [scalar tests](../Tests/CodeGen/Floating/) inspect MLIR constants and
operations for i386, x86-64 and AArch64. The native driver tests link
`valid/scalars.c` with the Clang-compiled `abi/scalars.c` at `-O0` and
`-O2`. Run the standalone scalar tests from the
repository root with the following commands.

```sh
./build/cc1 -std=c99 -Wall -Wextra -Werror -O2 Tests/CodeGen/Floating/valid/conversions.c -o /tmp/conversions
/tmp/conversions
./build/cc1 -std=c99 -Wall -Wextra -Werror -O2 Tests/CodeGen/Floating/valid/arithmetic.c -o /tmp/arithmetic
/tmp/arithmetic
./build/cc1 -std=c99 -Wall -Wextra -Werror -O2 Tests/CodeGen/Floating/valid/comparisons.c -o /tmp/comparisons
/tmp/comparisons
./build/cc1 -std=c99 -Wall -Wextra -Werror -O2 Tests/CodeGen/Floating/valid/conditions.c -o /tmp/conditions
/tmp/conditions
```

### Storage and control flow

All fixed-size allocations created by CC1 are inserted in the function entry
block. Local initializers and their stores remain at the declaration's CFG
position, including in nested loops and after `continue`/`break` conditions.
The conversion itself preserves the placement of allocations in its input;
hoisting is a frontend generation policy, not a Tensorium-to-LLVM optimization.
Explicit lexical lifetime operations and VLA stack management remain planned.

The existing raw-IR and native regression cases are documented in
[the SSA test guide](../Tests/CodeGen/SSA/README.md). General SSA joins for mutable
variables, direct `i1` generation for remaining conditions and Tensorium
promotion interfaces remain future work.

[Switch lowering](../lib/CodeGen/MLIRGenSwitch.cpp) evaluates the selector
once and emits `cf.switch`. Consecutive labels share a destination. An
unterminated arm branches to the next label in source order. A switch supplies
its own `break` destination and inherits the enclosing loop's `continue`
destination. Locals whose initialization a label can bypass use entry storage.

The MLIR text printer writes unsigned case values while the reader expects
signed integers. For cases with the high bit set, CodeGen flips that bit in
both the selector and the case keys. Mixed sets use a second dispatch on a
miss in the first group. The [width regression](../Tests/Switch/valid/width.c)
checks 32-bit and 64-bit keys through the textual LLVM conversion pipeline.

Integer arithmetic uses signed/unsigned `arith` operations selected from the
typed AST. `MLIRGenExprControlFlow.cpp` emits `&&`, `||` and `?:` as `cf` branches
with merge-block arguments, so branch values stay in SSA without speculative
loads or calls. Logical expressions used directly as conditions retain `i1`;
value contexts materialize C `int` 0/1. Comma and discarded void expressions
preserve source sequencing. See the [operator tests](../Tests/CodeGen/Operators/README.md).

File-scope objects use `tensorium.global` and `tensorium.get_global`, declared
in `TensoriumGlobalOps.td`. `TensoriumEnums.td` generates typed pointer predicates
and global linkage attributes. Integer and zero initializers lower to LLVM
globals; symbol references lower to LLVM addresses. `TensoriumAttrs.td` defines
`GlobalAddressAttr` for static pointer initializers, lowered to LLVM address
initializer regions without runtime code. Exact byte-array initializers also
use `tensorium.global`; CC1 emits narrow string literals as internal constant
arrays, including their terminating zero, and LLVM preserves the bytes.
String-initialized global character arrays carry their own byte data. Local
arrays use shared constant copy templates and complete-object Tensorium
load/store operations at the declaration, while storage remains in entry. See
[global object support](globals.md) and the [literal tests](../Tests/CodeGen/Literals/README.md).

`Tensorium_VoidType` and `Tensorium_PtrCastOp` represent incomplete void
pointees and address-preserving object/void-pointer conversions. Verifiers reject
void allocation/access/arithmetic and unrelated typed-pointer casts. Native LLVM
conversion removes the cast after mapping both endpoints to opaque pointers.
The frontend now emits full-width signed/unsigned integer function results,
including the native POSIX `ssize_t` return used by `write` on LP64 targets.
See the [native write example](../Tests/Driver/fixtures/write.c).

`TensoriumFunctionOps.td` defines external scalar declarations and calls with
an explicit variadic marker. The frontend uses these operations for direct
external variadic calls. Ordinary functions keep their `func` representation.
Sema promotes each trailing `float` to `double`. CodeGen emits `arith.extf`
for that conversion and passes an existing `double` through unchanged.
The call verifier accepts `f64` after the fixed arguments and rejects an
unpromoted `f32`.
`TensoriumToLLVMCalls.cpp` preserves the fixed/variadic boundary in LLVM function
and call types. Calls conservatively have unknown memory effects. See the
[variadic test guide](../Tests/CodeGen/Variadic/README.md).

Global scalar constants use the declared integer or floating type. Numeric
array brace initializers use typed dense global data, with a compact unit
initializer for all-zero storage when no sign bits need preservation. For
automatic arrays, explicit stores stay at the declaration and `tensorium.zero_fill`
represents omitted elements. Its LLVM lowering uses the target allocation stride
and pointer width to produce a bulk memset. Scalar brace lists retain SSA where
eligible. See the [initializer tests](../Tests/CodeGen/Initializers/README.md).

## Module boundaries

The C frontend stays under `include/cc1` and its existing `lib` directories.
`lib/CodeGen` translates the checked C AST into MLIR. Reusable MLIR components
have public headers under `include/tensorium` and implementations under
`lib/tensorium`; their includes use the `tensorium/` prefix.

Tensorium MLIR libraries must not depend on the C AST, parser, Sema or diagnostic
engine. Types, object identity, lifetime information, source locations and target
layout needed after generation must be represented in the IR. `Address` remains
a frontend generation helper, not a dialect type or a runtime ABI structure.

```text
include/tensorium/
  Dialect/
    Tensorium/
      IR/                 # Dialect, type and operation declarations; TableGen
      Transforms/         # Tensorium pass declarations
    MemProtect/
      IR/                 # Protected pointers and memory operation declarations
      Transforms/         # MemProtect pass declarations
  Conversion/             # Public conversion pass and pattern declarations
  Pipelines/              # Pipeline options and registration
  Runtime/MemProtect.h    # C ABI; no dependency on MLIR headers

lib/tensorium/
  Dialect/
    Tensorium/
      IR/                 # Registration, types, verifiers and operation semantics
      Transforms/         # Analyses, canonicalization and optimization passes
    MemProtect/
      IR/
      Transforms/
  Conversion/
    TensoriumToMemRef/    # Initial compatibility lowering for scalar storage
    TensoriumToMemProtect/
    TensoriumToLLVM/
    MemProtectToLLVM/
  Pipelines/              # Compose and register passes

runtime/MemProtect/       # Allocation metadata, validation and failure handlers
tools/tensorium-opt/      # MLIR optimizer with project dialects and passes
Tests/
  Dialect/Tensorium/
  Dialect/MemProtect/
  Conversion/
  Pipelines/
  Runtime/MemProtect/
```

Create these components when implementing them; this tree does not require empty
libraries or placeholder APIs now. Each implemented component gets its own
`CMakeLists.txt`. Generated TableGen files belong in the mirrored build include
directory, never in the source tree.

## Responsibilities

| Component | Owns | Dependency direction |
| --- | --- | --- |
| `cc1_codegen` | AST-to-IR generation and backend invocation adapter | C AST, Tensorium IR, pipeline APIs |
| Tensorium IR | Object, pointer and memory semantics independent of protection policy | MLIR interfaces and required standard dialects |
| Tensorium transforms | Analyses and optimizations of Tensorium operations | Tensorium IR |
| MemProtect IR | Protected pointer semantics, checked accesses and allocation validity | MLIR interfaces |
| MemProtect transforms | Analyses and transformations of protected operations | MemProtect IR |
| Conversion libraries | Type conversion, operation rewriting and legality rules | Source and destination dialects |
| Pipelines | Pass order, options and registration | Transform and conversion libraries |
| MemProtect runtime | Executable protection support through a defined C ABI | Platform facilities; no frontend or MLIR dependency |

Use separate CMake targets: `tensorium_ir`, `tensorium_to_llvm` and `tensorium_to_memref` currently
exist; add `memprotect_ir`, transform and further conversion targets as their
implementations arrive. A future `tensorium_pipelines` composes these targets;
`tensorium-opt` links the registered dialects, passes and MLIR optimizer support.
The frontend and core tests must continue to build with `CC1_ENABLE_MLIR=OFF`.
The runtime gets an independent build option and target.

## IR and conversion contracts

The `tensorium` dialect has typed pointers, for example `!tensorium.ptr<i32>`,
and fixed-size array objects such as `!tensorium.array<4, i32>`, together with
local allocation, load, store, pointer offsets, array decay, null pointers,
pointer comparisons and element differences. Arithmetic, branches and functions
use `arith`, `cf` and `func`. General pointer casts and explicit lifetime
operations remain future work.

Specify allocation extent, alignment, object identity, pointer derivation and
access width before defining operations. Record the target layout in the module;
conversion passes must not infer it from the compiler host. Static source type
and runtime allocation type are separate concepts.

`--convert-tensorium-to-llvm` requires an explicit valid `llvm.data_layout`, even
for an input containing only standard operations. CC1 emits this attribute and
`llvm.target_triple`; hand-written or older saved modules must provide their
intended target layout. Canonicalization does not supply a missing target.

The MemProtect dialect uses the `memprotect` namespace and an abstract protected
pointer type. Define bounds propagation, access checks, lifetime validation and
failure behavior before selecting its concrete LLVM representation. Bounds alone
do not establish that an allocation remains alive. Allocation identity and
generation, for example, can reference runtime lifetime metadata.

IR implementations own verifiers and accurate memory-effect/speculation
interfaces. Optimizations must preserve protection semantics, including the
defined observability of failed checks. Checks may be removed only when the
analysis proves the access safe under those semantics.

Conversion passes own pointer representation changes. Converting a pointer type
also requires converting function signatures, calls, returns, block arguments
and pointer-valued storage. External calls require an explicit ABI boundary;
metadata must not disappear implicitly at a call or cast. Dialect libraries must
not depend on their lowering libraries.

## Pipeline ownership

The intended protected pipeline is:

```text
checked C AST
  -> Tensorium memory operations + arith/cf/func
  -> semantics-preserving Tensorium optimizations
  -> Tensorium-to-MemProtect conversion
  -> MemProtect optimizations
  -> MemProtect and standard dialects to LLVM
  -> native code linked with the MemProtect runtime
```

`MLIRGen` only generates IR. A separate backend adapter in `lib/CodeGen` invokes
the selected pipeline. `CompilerInstance` coordinates frontend execution and
output actions; it does not implement dialect transformations.

The Tensorium-to-MemRef conversion preserves the original scalar storage
behavior. It is a compatibility stage, not a specification for general C
pointers or memory protection. The implemented Tensorium-to-LLVM conversion
provides the explicitly selected unprotected path for stored pointers, arrays
and ordinary external pointer ABIs.

The implemented compatibility conversion maps pointers to integer/float objects
to rank-zero memrefs. It converts internal function signatures, direct calls,
returns and `cf` block arguments together with memory operations. Nested
pointers (including pointer-valued storage), external declarations carrying
Tensorium pointers and unsupported pointer consumers fail conversion. There is
no implicit pointer ABI adapter or metadata-dropping cast. Scalar external
declarations remain supported. This conversion does not add runtime protection.

`tensorium-opt` provides textual IR input and independent pass execution.
Tests cover dialect parsing and verification, conversion legality and execution.
The stock `mlir-opt` can consume output only after project operations have been
lowered to the standard dialects it registers.

## MOpt analyses

The optional MOpt libraries live under `include/mopt` and `lib/mopt` and are
independent of the frontend and Tensorium dialect. `tensorium-opt` registers
their `mopt-analyze-loops` pass when `CC1_ENABLE_MOPT` is enabled. Analysis and
planning return data; the reporting pass writes to stderr and preserves IR.

These analyses currently consume `scf.for` and indexed MemRef accesses, whereas
CC1 emits CFG loops. They are available for structured MLIR inputs but are not
automatically applied to C output. See [MOpt integration](mopt.md) for the target
contract, tests and the remaining structured-loop and memory integration work.

## Completed first implementation milestone

1. Tensorium IR definitions, registration and the `tensorium_ir` target.
2. Typed local allocation, load and store with verifier/effect tests.
3. `tensorium_to_memref` for the current scalar subset, including conversion
   of pointer-carrying signatures and block arguments within that subset.
4. `tensorium-opt` registers the dialect, compatibility pass and standard
   canonicalization/CSE passes.
5. CodeGen memory helpers emit Tensorium operations; control-flow generation
   is preserved. Tests distinguish raw generated IR from lowered output.
6. Existing tests and native `for` behavior cover the new compatibility pipeline.
   Builds with MLIR enabled and disabled must continue to pass.

Fixed-size arrays and pointer arithmetic are implemented by the subsequent C
memory milestone described in [memory.md](memory.md). Define and implement
MemProtect incrementally once the required base memory semantics are tested.

Subsequent frontend changes add read-only parameter/local SSA bindings and
entry-block storage for fixed-size automatic objects, with initialization left
at the source declaration. The earlier [generation audit](audits/memory_codegen_audit.md)
is retained as a historical baseline; its measured operation counts predate
these changes.
