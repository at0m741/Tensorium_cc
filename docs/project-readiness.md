# Building real C99 projects with Tensorium

The first target is a multi-file command-line tool on macOS arm64, followed
by a reusable C library. A project should build from its original sources
with its normal build system, use standard headers, and pass its own tests.
The [coverage inventory](coverage.md) tracks the broader C99 language surface.

Check a feature off when a regression exercises it through the public driver.
For runtime behavior, run the program at both `-O0` and `-O2`. For invalid
inputs, check the diagnostic and exit status. Keep the C sources in the test
tree so failures can be reproduced outside the test harness.

## Baseline

- [x] Compile and link multiple C files with project headers, objects and
  static archives. See the [driver fixtures](../Tests/Driver/fixtures/).
- [x] Use globals, integer arithmetic, loops, fixed arrays, typed pointers,
  nested records, unions and ordinary field access. See the
  [memory programs](../Tests/CodeGen/Memory/valid/).
- [x] Call externally declared functions such as `malloc`, `free`, `strcpy`
  and `printf` with integer, floating-point and pointer arguments.
- [x] Exchange pointers to structures with Clang-built code and check field
  values in both directions. See [the ABI fixture](../Tests/CodeGen/Memory/valid/record_external.c).

## P0 — Make a normal build possible

The [system header fixtures](../Tests/Frontend/SystemHeaders/) exercise the
macOS arm64 SDK through the [native driver](driver.md#system-headers).
They use the SDK's ANSI declarations. Broader hosted C99 and POSIX coverage
still needs separate tests.

- [x] Resolve the SDK and compiler resource headers on macOS arm64. Use the
  same target and deployment version for MLIR, native compilation and linking.
- [x] Support `-isysroot`, `-isystem` and `-nostdinc` with tested search order.
- [x] Implement `__has_include`, `__has_include_next`, `#include_next` and
  nonfatal `#warning`. Reject unsupported system attributes.
- [x] Build and run one program per header and one with all eight together
  using `<stddef.h>`, `<stdint.h>`, `<stdbool.h>`, `<limits.h>`, `<assert.h>`,
  `<stdio.h>`, `<stdlib.h>` and `<string.h>`. Check actual types, macros and calls.
- [ ] Extend the SDK profile to expose additional C99 interfaces and test
  target and feature macros with more SDK versions.
- [ ] Add `-D`, `-U` and `-std=c99` to the [driver](../lib/Driver/DriverOptions.cpp)
  and [frontend](../lib/Frontend/CompilerInvocation.cpp). Preserve option order
  and check that `-E`, syntax checking and native builds see the same macros.
- [ ] Add dependency files (`-MMD -MF -MT`). Verify that touching a shared
  header rebuilds exactly the affected objects in a parallel Make build.

**Exit test** — Build a small CLI with `make CC=/path/to/cc1`, a shared
header and a configuration macro. Read a file, allocate a buffer, process
the contents and print a result without handwritten libc declarations.
Check empty input, a missing file and a normal run.

## P1 — Compile common source patterns

- [x] Parse [multiple declarators](../Tests/CodeGen/Memory/valid/multiple_declarators.c)
  at file scope, in blocks and in `for` initializers. Preserve the visibility
  and initializer order of each name.
- [x] Support explicit [object pointer casts](../Tests/CodeGen/Memory/valid/pointer_casts.c)
  and [global address casts](../Tests/CodeGen/Globals/valid/address_cast.c).
- [ ] Extend integer/pointer and `_Bool` conversions, implement `inline` and
  validate `restrict` contracts. Check linkage across translation units.
- [x] Support [enum definitions and constant array bounds](../Tests/Enums/).
  Check overflow, duplicate names and invalid expressions.
- [x] Evaluate integer constant expressions in case labels and diagnose
  duplicate values after conversion to the promoted controlling type.
- [x] Initialize global `float` and `double` scalars and one-dimensional numeric
  arrays in global and automatic storage. Check inferred bounds and zero padding.
- [ ] Extend [initializers](../Tests/CodeGen/Initializers/) to `struct` and
  `union`, nested arrays, pointer tables, `{0}`, `.field =` and `[index] =`.
  Test automatic and global objects, omitted elements and excess entries.
- [ ] Support compound literals, including taking the address of a temporary
  record with block scope.
- [x] Lower [switch statements](../Tests/Switch/), including fallthrough,
  nested labels, `break` and `continue` inside loops.
- [ ] Lower `do ... while`, named labels and `goto`.
- [ ] Emit persistent local `static` objects. Test repeated calls and two
  functions with identically named locals.

**Exit test** — Build a parser with token enums, a dispatch table, a
zero-initialized context and a shared cleanup path. Compare outputs and exit
codes with Clang for valid, empty and malformed inputs.

## P2 — Use libraries and trust the results

- [ ] Lower function pointers, indirect calls and callback tables. Exercise
  a comparator passed to `qsort` and a callback invoked by a separate C file.
- [x] Lower decimal `float` and `double` literals and direct nonvariadic calls
  with matching types. Check exact bits and both call directions with Clang.
- [x] Lower explicit and implicit conversions between `float`, `double`,
  signed and unsigned integers, and `_Bool`. Check signed zeros and NaN.
- [x] Lower floating arithmetic, mixed expressions, compound assignments and
  prefix/postfix updates. Test signed zero and rounding on assignment.
- [x] Lower all six floating comparisons and branch directly on their `i1`
  results. Check NaN, infinities and signed zeros against Clang.
- [x] Lower direct floating conditions in branches and loops. Check signed
  zeros, subnormals, infinities, NaNs and short-circuit evaluation.
- [ ] Implement hexadecimal floating literals.
- [x] Promote trailing `float` arguments to `double` for external variadic calls.
  Check formatted output and mixed argument lists with a Clang-built consumer.
- [ ] Implement target ABI rules for narrow integer parameters/results and
  records passed or returned by value. Test both caller/callee directions
  against Clang, including small and large records.
- [ ] Support C-defined variadic functions and platform `va_list` operations.
  Verify mixed argument types and register-to-stack transitions.
- [x] Support `-Wall` for unused locals, `-Wextra` for unused parameters and
  `-Werror` for enabled warnings. Test individual overrides in both drivers.
- [ ] Check literal `printf` formats after argument promotions, including
  `%zu` with an `int`. Add missing-return and uninitialized-read diagnostics.
- [ ] Preserve source locations through lowering and support `-g`. Verify
  file/line breakpoints and a backtrace across two source files.
- [ ] Build and link a library with a separate client. Exercise a static
  archive first, then PIC and platform shared-library options when needed.
- [ ] Run a pinned, unmodified third-party library and its tests in CI.
  Record the revision, build flags, target, tool versions and failures.
  Compare defined behavior with Clang and keep reduced regression cases.

**Exit test** — Build a library and client using the project's Make or CMake
workflow. Run the upstream tests and a mixed-compiler client at both
optimization levels. Check the verbose driver log for the C frontend used.

## Priorities that depend on the project

| Workload | Move these items earlier |
| --- | --- |
| Numerical code | Floating-point semantics, math headers, math library linkage and numerical comparisons |
| Systems or embedded code | Volatile accesses, bit-fields, flexible array members and target-specific layout tests |
| Portable libraries | Conditional compilation, integer limits, target macros, alignment and ABI tests on each host |
| Runtime-sized data | Variable-length arrays, scope exit and stack restoration |

Full C99 coverage also needs wide characters, complex arithmetic, complete
literal and constant-expression rules, and the remaining library surface.
Measure mutable-local SSA, MOpt transformations and memory protection
separately once a representative workload builds and runs reliably.
