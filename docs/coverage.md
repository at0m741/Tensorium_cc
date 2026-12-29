# C99 implementation coverage and remaining work

Last reviewed on 2026-12-14.

This inventory describes the current source and the regression cases available
in the repository. It is not a C99 conformance report or a record that every
test passes on a particular checkout. The older measured IR audit remains a
[separate historical baseline](audits/memory_codegen_audit.md).

The language target is C99 on a selected platform and ABI. `LangOptions` defaults
to its C99 configuration, but flags and predefined macros do not establish that
every corresponding language feature is implemented. A C construct accepted by
the parser and Sema may still be rejected by CodeGen.

## Status terminology

- **Supported:** implemented for the subset described in the row, with relevant
  regression cases available; this does not imply support for every C99 variant.
- **Partial:** only some cases or compiler stages are implemented.
- **In progress:** recently added frontend work without a complete native path.
- **Missing:** the normal C compilation path does not implement the feature.

## What already works

The implemented path is:

```text
C source -> lexer/preprocessor -> parser -> typed AST
         -> Tensorium memory + arith/cf/func
         -> LLVM dialect -> LLVM IR -> native compilation and execution
```

CC1 emits raw MLIR by default. [Optimization levels](driver.md#optimization-levels)
enable canonicalization and common subexpression elimination. `tensorium-opt`
performs project conversions. In MLIR builds, `cc1` uses the shared native
driver to orchestrate those tools, LLVM IR translation and Clang compilation/
linking across translation units. Explicit frontend actions bypass native
compilation; `tensoriumcc` is an alternate driver command. See
[the native driver guide](driver.md).

Useful supported inputs include functions using integer calculations, `if`,
`while`, `for`, local variables, fixed-size arrays and typed pointer operations.
Native fixtures cover pointer aliases, nested pointers, external pointer calls,
SSA bindings, loop storage and a subset of global objects and static address
initializers. Narrow string expressions now have static byte-array storage.
Fixed-size records support native storage and member access. Eight standard
headers have native tests on macOS arm64. Broader SDK support, aggregate
initialization and ABI coverage still block many small programs.

## Types, literals and expressions

| Feature | Frontend | MLIR generation and remaining limits |
| --- | --- | --- |
| Integer types and promotions | Supported subset | Integer type lowering and sign/zero extension/truncation exist. Function result types remain restricted separately. |
| Integer literals and suffixes | Partial | Integer tokens retain all 64 bits. Sema checks the suffix and target range, including the unsigned limits in `stdint.h` and `limits.h`. |
| `float`, `double`, `long double` | Partial | Supports decimal `float` and `double` literals, storage, arithmetic, comparisons, direct nonvariadic calls and scalar conversions between the two precisions and integer types. Hexadecimal literals and `long double` lowering remain unsupported. |
| `_Bool` | Supported subset | C99 `_Bool`, `stdbool.h` and arithmetic conversions work for local values. Pointer conversions and the narrow parameter and return ABI remain incomplete. |
| Complex types | Missing | No complete C99 complex type, expression or call support. |
| Character and string literals | Supported narrow subset | Characters emit C `int` constants, including in global integer initializers. Strings have internal constant `char[N]` storage with exact bytes and a final zero. Simple, octal and hex byte escapes work; the preprocessor joins adjacent narrow strings. Global string-pointer initializers support symbolic addresses and constant offsets. Character arrays also accept string initializers with inferred bounds, optional omitted final zero and zero padding. Wide/multicharacter literals remain unfinished. |
| Integer `+`, `-`, `*` | Supported | Generated with integer promotions/conversions from Sema. |
| Floating `+`, `-`, `*`, `/` | Supported subset | Mixed integer, `float` and `double` expressions use the common arithmetic type. Compound assignments convert the result back to the destination type. |
| Integer `/`, `%`, bitwise operators and shifts | Supported | Signed/unsigned division, remainder and right shifts follow promoted operand types. Shift counts are normalized to the lhs width at the MLIR boundary. Unary `~` is generated after integer promotion. |
| Simple assignment | Supported subset | Uses a typed lvalue address and stores a converted value. |
| All integer compound assignments | Supported | Evaluates the left address once, calculates in the computation type and converts the stored/result value back. Includes `/=`, `%=`, `&=`, `\|=`, `^=`, `<<=` and `>>=`. |
| `++`, `--` | Supported subset | Prefix and postfix updates support non-boolean integers, object pointers, `float` and `double`. |
| Scalar comparisons | Supported subset | Includes signed/unsigned integers, supported typed pointers and all six comparisons on `float` and `double`. Only `!=` yields true for unordered operands. |
| Unary `+`, `-`, `~`, `!` | Supported subset | Supports integer unary arithmetic, floating unary plus and minus, and logical negation of integer, floating and pointer values. |
| `&&`, `\|\|`, `?:`, comma expressions | Supported subset | Logical and conditional branches evaluate lazily with SSA block arguments and accept floating conditions. Logical values normalize to C `int` 0/1. Conditional integer, floating, object-pointer and void results are supported. Comma evaluates left then right, including discarded void expressions. |
| Implicit conversions | Partial | Supports integer, `float` and `double` conversions, lvalue reads, array decay and supported pointer/null conversions. Trailing variadic arguments promote `float` to `double`. |
| Explicit casts | Supported subset | Covers discarded `(void)` expressions, conversions among integer types (including `_Bool`), `float` and `double`, null pointers and casts between supported object pointer types. General integer/pointer conversions remain incomplete. |
| `sizeof` | Supported subset | Target-sized results for complete scalars, fixed arrays, structures and unions, including integer global initializers. Operands are unevaluated. VLAs remain unsupported. |
| General constant expressions | Supported subset | Globals, enumerators, fixed array bounds and null-pointer constants share a typed integer evaluator. It checks signed overflow, division by zero and invalid shifts, and evaluates logical and conditional operators lazily. Full C99 legality checks remain unfinished. |

Primary sources:
[expression generation](../lib/CodeGen/MLIRGenExpr.cpp),
[binary generation](../lib/CodeGen/MLIRGenBinary.cpp),
[type conversion](../lib/CodeGen/MLIRGenTypes.cpp) and
[semantic analysis](sema.md).

## Declarations, control flow and functions

| Feature | Frontend | MLIR generation and remaining limits |
| --- | --- | --- |
| Automatic declarations and scalar initializers | Supported subset | Includes nested blocks, declaration identity and shadowing. Character arrays can initialize from narrow strings, and integer arrays from brace lists, with inferred or explicit bounds. |
| Multiple declarators | Supported subset | File, block and `for` declarations preserve source order. Each declarator can have its own pointer or array type and initializer, as in `int a = 0, *p = &a;`. |
| `typedef` and basic qualifiers | Supported subset | Typedef resolution and `const` checks exist. `volatile` memory generation is rejected; pointer declarators accept `restrict` without enforcing aliasing contracts. |
| Function prototypes, definitions and recursion | Supported subset | Direct calls and function symbol canonicalization exist. Prototype and definition binding is covered by regression tests. |
| Function results | Supported subset | CodeGen accepts `int`/`unsigned int`, `long`/`unsigned long`, `long long`/`unsigned long long`, `void` and supported pointer results. Nonvariadic functions also support `float` and `double`. Narrow integer result ABI attributes remain missing. |
| Function pointer declarations and indirect calls | Parsed and checked | Function-pointer types and indirect calls are not generated. |
| Variadic functions | External calls supported subset | Direct external calls accept trailing `i32`, `i64`, `f64` and object-pointer arguments, preserving a variadic LLVM signature. Fixed parameters and results use full-width integers or object pointers. Narrow or floating fixed parameters, floating results, `long double`, variadic definitions and `va_list` access remain unsupported. |
| `inline` and old-style definitions | Missing complete support | C99 inline/linkage rules and old-style function definitions need implementation. |
| `return`, `if`/`else`, `while`, `for`, `break`, `continue` | Supported subset | Supports integer, pointer and floating conditions. Direct floating tests treat both signed zeros as false and NaN as true. |
| [`switch`, `case` and `default`](../Tests/Switch/) | Supported subset | Integer and enum selectors use integer promotions. Sema checks constant labels and duplicate values after conversion. CodeGen supports nested switches, shared labels, fallthrough, loop control and labels inside nested statements. |
| `do`/`while`, named labels and `goto` | Missing syntax | AST node placeholders do not provide a parser, Sema or CodeGen implementation. |
| File-scope declarations and initializers | Supported subset | Compatible declarations merge into one symbol; integer constants, null pointers, scalar/array/string addresses, constant pointer offsets, character-array string data and zero-initialized objects lower to LLVM. Integer array brace lists also lower to constant data. General aggregate initialization remains unfinished. |
| Static local objects | Partial frontend | Persistent storage, initialization and CodeGen remain missing. |
| Struct and union definitions | Supported subset | Named and anonymous records, scoped tags, recursive pointers, nested fields, fixed arrays and ordinary `.` and `->` access lower through [Tensorium records](memory.md#structures-and-unions). Volatile fields remain unsupported. |
| [Enum definitions](../Tests/Enums/) | Supported subset | Named and anonymous definitions, typedefs, explicit and implicit values, scoped constants, enum objects and direct calls are supported. Enumerator values must fit the target `int`. |
| Record layout and aggregate ABI | Partial | LLVM checks [target layout](memory.md#target-contract) for fixed-size records. Simple record assignments and pointer-based calls work. Bit-fields, flexible array members and by-value arguments and results remain open. |
| Aggregate and designated initializers | Partial | One-dimensional integer arrays accept brace lists, inferred sizes, scalar conversions and zero padding. Character arrays also accept string initializers. Multidimensional, record/union, pointer/floating array lists and designated initialization remain unfinished. |
| Compound literals | Missing | C99 expressions such as `(struct Point){1, 2}` need syntax, type checking and storage semantics. |

Primary sources:
[declaration parsing](../lib/Parse/ParseDecl.cpp),
[statement parsing](../lib/Parse/ParseStmt.cpp),
[statement generation](../lib/CodeGen/MLIRGenStmt.cpp) and
[function generation](../lib/CodeGen/MLIRGenFunction.cpp).

## Object memory and SSA

| Feature | Status | Current behavior or remaining work |
| --- | --- | --- |
| Typed local allocation, load and store | Supported | Tensorium represents object types before native lowering. |
| Pointer variables and nested pointers | Supported subset | Includes address-taking, rebinding and pointer-valued storage. |
| Fixed-size arrays and indexing | Supported subset | Includes multidimensional arrays, arrays of pointers and pointers to array rows. Explicit bounds accept positive integer constant expressions that fit the AST's `int` size field. An omitted bound can be inferred from a character-array string initializer or a supported brace list. |
| Pointer arithmetic and differences | Supported subset | Includes integer offsets, pointer `+=`/`-=`, element differences, nulls and supported comparisons. Normal C validity requirements still apply. |
| `void *` and object pointer casts | Supported subset | Explicit casts support pointee changes and qualifier removal, including symbolic global addresses. Implicit qualifier drops, void dereferences and void arithmetic are rejected. Function pointer conversions and volatile accesses remain unsupported in CodeGen. |
| Read-only parameter SSA bindings | Supported | Parameters that are neither written nor addressed remain entry arguments across CFG control flow. |
| Initialized local SSA bindings | Supported subset | Non-volatile, unmodified, non-addressed scalar locals can use initializer values directly. Evaluated self-references retain a memory fallback. |
| Mutable, addressed or uninitialized locals | Supported subset | Retain memory storage. An uninitialized local receives no implicit store. |
| Fixed-size allocation placement | Supported | CC1 inserts storage in function entry and leaves initialization at the source declaration, including in nested loops. |
| General SSA joins for mutable variables | Missing | Branch results and loop-carried values need block arguments and branch operands. Current memory fallbacks provide the implemented path. |
| Global/static object generation | Partial | TableGen global/address operations, symbol/type verification and LLVM lowering support file-scope objects with internal/external linkage. Static local objects remain missing. |
| Variable-length arrays | Missing | Runtime extents, dynamic allocation and appropriate scope restoration need implementation. |
| Explicit lexical lifetime operations | Missing | Entry-block storage placement does not add source lifetime boundaries or protection metadata. |
| `volatile` and `restrict` semantics | Missing complete support | Volatile memory accesses are rejected by CodeGen; restrict contracts are absent. |
| Ordinary heap APIs | Partial native-call support | The void-pointer ABI barrier is removed; correctly declared external scalar/pointer APIs can use native linkage. The macOS arm64 fixtures include `stdlib.h` and call `malloc`, `calloc` and `free`. |
| Protected pointers and checked accesses | Planned | MemProtect, bounds/lifetime checks and the protection runtime are not implemented. |

See [the memory contract](memory.md) and
[the SSA and loop storage test guide](../Tests/CodeGen/SSA/README.md).

## Preprocessing, tools and target integration

| Area | Status | Current behavior or remaining work |
| --- | --- | --- |
| Preprocessing | Supported subset | Includes, `#include_next`, `__has_include`, `__has_include_next`, `#warning`, object/function/variadic macros, stringification/token pasting, conditional directives, `#error`, `#pragma once` and selected predefined macros exist. Full translation-phase/directive conformance remains unfinished. |
| CLI actions | Supported subset | MLIR-enabled `cc1` defaults to native compilation/linking; `-fsyntax-only`, `-E`, dumps and `--emit-mlir` select a single-TU frontend action. Without MLIR, default checking remains. |
| Driver output modes | Supported subset | `cc1` (also `tensoriumcc`) provides `-c`, `-S`, `-o`, multi-source native linking, object/archive inputs and `-L`/`-l`. |
| Driver configuration | Partial | The driver supports `-I`, `-isystem`, `-isysroot`, `-nostdinc`, library paths, native optimization, verbosity and tool overrides. CLI `-D`, `-U`, `-std` and target selection remain missing. |
| Target information | Partial | i386, x86-64 and AArch64 presets and explicit LLVM layout handling exist. CC1 normally selects the host preset; these are not a complete cross-compilation toolchain. |
| Tensorium-to-LLVM conversion | Supported subset | Converts supported memory, arithmetic, CFG and function operations; explicit valid `llvm.data_layout` is required. |
| Tensorium-to-MemRef conversion | Compatibility subset | Scalar pointer/storage path with internal signatures and block arguments; general pointer-valued storage and external pointer ABIs are rejected. |
| MOpt | Analysis/planning integration | Consumes structured `scf.for` and indexed MemRef inputs. CC1 emits CFG loops; automatic reconstruction, vectorization, tiling and unrolling are not implemented. |
| Diagnostics and debugging | Partial | Located integer narrowing warnings explain target widths and destination ranges for returns, initializers, ordinary assignments and fixed arguments; the frontend and driver provide a disable switch. Most emitted operations use unknown locations; format checking, native debug information and comprehensive warnings/flow analysis remain missing. |
| Standard library and SDK integration | Partial | The [macOS arm64 tests](../Tests/Frontend/SystemHeaders/) use eight standard headers, including heap, string and file APIs. See [SDK configuration and limits](driver.md#system-headers) for the ANSI profile and remaining gaps. |

LLVM and platform tools can provide machine-code generation, assembly, linking
and library implementations. Those components do not all need to be rewritten;
the project still needs to integrate them and emit a compatible ABI. Supporting
a feature internally does not by itself make arbitrary platform headers usable.

## Current global-object work and known issues

File-scope objects now use TableGen-defined global/address operations and typed
linkage attributes. CodeGen merges canonical declarations, emits integer or zero
initializers, and resolves accesses from functions. The shared AST evaluator
checks target-width integer arithmetic and rejects signed overflow in its
supported subset. The AST address evaluator supports direct object addresses,
array decay, constant pointer offsets and nested indexing, with bounds checks.
A generated symbolic attribute carries the typed path into LLVM initializer
regions. The function-prototype symbol-binding issue has been fixed.

Remaining work includes complete C99 constant-expression legality in Sema,
general aggregate/designated initializers, static
locals and broader tentative-definition/ABI
coverage. [Global fixtures](../Tests/CodeGen/Globals/) now register emission,
structure, rejection and native execution tests; their latest execution status
must be checked separately. See [global object support](globals.md).

More generally, Sema has no complete missing-return or unreachable-code
analysis. CodeGen diagnoses some non-void fallthrough cases during emission.
Language-mode flags and AST/type placeholders must not be used as evidence that
their corresponding source features are supported.

## Validation coverage

Available suites include:

- [Parser tests](../Tests/Parse/ParserTests.cpp) and
  [Sema tests](../Tests/Sema/SemaTests.cpp).
- [Preprocessor tests](../Tests/Lex/PreprocessorTests.cpp), including optional
  differential macro-expansion checks against Clang.
- [Raw MLIR generation tests](../Tests/CodeGen/MLIRGenTests.cpp) and
  [storage analysis tests](../Tests/CodeGen/LocalStorageAnalysisTests.cpp).
- [Integer brace initializers](../Tests/CodeGen/Initializers/README.md), including type checks, dense globals, dynamic local expressions and bulk zero padding.
- [External variadic programs](../Tests/CodeGen/Variadic/README.md), including exact printf output and Clang-built platform `va_list` consumers.
- [Narrow character and string programs](../Tests/CodeGen/Literals/README.md),
  with exact-byte storage, target lowering, escapes and loop lifetime checks.
- [Integer and lazy-expression programs](../Tests/CodeGen/Operators/README.md),
  with raw IR checks on LP64/ILP32, native execution and static rejection cases.
- [Real C memory programs](../Tests/CodeGen/Memory/README.md) and
  [SSA/loop storage programs](../Tests/CodeGen/SSA/README.md), with native runtime
  registrations at both `-O0` and `-O2` when the tools are available.
- [Tensorium dialect tests](../Tests/Dialect/Tensorium) and
  [LLVM conversion fixtures](../Tests/Conversion/LLVM), including layout and
  conversion failure cases.
- [MOpt API/integration and optional LIT regressions](mopt.md#tests).

The number of passing CTest entries is not a percentage of C99 coverage. Full
conformance needs broader language cases, interactions between features,
differential execution checks and real multi-file projects. Build/test results
must be recorded separately from this source-based inventory.

## Suggested implementation priorities

Follow the [project readiness checklist](project-readiness.md) for the
implementation order and executable acceptance tests. The first milestone
is a multi-file program that builds with standard headers and ordinary
build flags, without handwritten library declarations.

The remaining full-C99 work also includes exact constant/literal semantics,
complete declarations and storage/linkage rules, `_Bool`, `inline`, `restrict`,
volatile access, all control-flow forms, VLA/aggregate semantics, wide characters,
complete floating-point/complex support and the corresponding ABI/header/runtime
integration. C11-only features such as atomics, `_Generic` and thread-local
storage, and platform-specific GNU/Clang extensions, are additional goals rather
than requirements of this C99 baseline.

Direct `i1` generation for remaining conditions, broader SSA construction, Tensorium promotion
interfaces and advanced transformations are separate optimization work.
Memory-protection passes are a separate extension of the base compiler.
