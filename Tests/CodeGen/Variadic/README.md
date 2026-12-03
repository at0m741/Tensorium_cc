# External variadic calls

CC1 supports direct calls to external variadic functions with a manually written
prototype, including `int printf(const char *format, ...);`. Variable arguments
may be promoted integers or supported object pointers. Integer arguments retain
32-bit or 64-bit target widths; char and short arguments undergo C integer
promotion. String expressions and character arrays use the existing decay path.
Calls with no arguments beyond the fixed prefix are also supported.

Fixed parameters and non-void results currently use i32, i64 or supported object
pointers. Narrow fixed parameters need additional ABI extension attributes and
are rejected in this path. Floating parameters/arguments, variadic definitions,
`va_start`/`va_arg` emission, indirect function calls and system-header integration
remain separate work. Semantic analysis still accepts valid floating calls; native
generation diagnoses the unsupported subset. Void expressions are rejected as
arguments during default promotion.

## IR contract

`TensoriumFunctionOps.td` defines `tensorium.extern_func` and `tensorium.call`.
The declaration's builtin function type describes the fixed arguments and zero
or one result. A separate `variadic` unit attribute preserves the ellipsis.
Private MLIR declaration visibility does not change native external linkage.
Callees are symbolic references; verifiers check resolution, fixed argument
counts/types, result types and promoted trailing argument types. Calls have
unknown memory effects, so unused results do not make a call removable or
speculatable. Ordinary nonvariadic frontend functions keep their existing
`func.func`/`func.call` representation.

`TensoriumToLLVMCalls.cpp` lowers external declarations to `llvm.func` with an
LLVM variadic function type and calls with the matching `var_callee_type`.
Callee resolution handles either conversion order. Pointer conversion uses the
module's target layout and ordinary opaque LLVM pointers. The MemRef compatibility
path rejects these native calls before rewriting them.

Preserving the variadic boundary matters for the target ABI. In particular,
[Apple's ARM64 ABI](https://developer.apple.com/documentation/xcode/writing-arm64-code-for-apple-platforms)
places unnamed arguments on the stack. LLVM handles native argument placement
from the correct function type and target triple; CC1 does not hand-build a
platform-specific argument buffer.

## Validation

Real C fixtures cover printf output (`%s`, `%d`, `%u`, `%ld`, `%lld`, `%c`, `%%`),
return values, integer promotions, pointers, void/pointer results, side effects,
zero trailing arguments and more fixed arguments than fit in registers.
`VariadicRuntime.c` is compiled by Clang and reads the arguments with the platform's
`va_list`; CC1 compiles the caller. Native tests run at `-O0` and `-O2` through
both `cc1` and `tensoriumcc`. Driver tests compare printf's exact output.

IR tests inspect i386, x86-64 and AArch64 target presets, repeated generation,
parsing round trips, effect preservation during canonicalization, LLVM function
and call types, and MemRef rejection. Malformed MLIR fixtures cover missing
callees, visibility, arity, argument/result types and unpromoted trailing values.
The semantic fixture suite also runs without MLIR.

```sh
cmake --build "$HOME/Developer/build/tensorium-llvm24" -j 2 &&
ctest --test-dir "$HOME/Developer/build/tensorium-llvm24" \
  -R 'variadic|mlir_codegen|tensorium_ir' --output-on-failure

"$HOME/Developer/build/tensorium-llvm24/cc1" \
  Tests/CodeGen/Variadic/valid/printf.c -o /tmp/tensorium-printf
/tmp/tensorium-printf
```
