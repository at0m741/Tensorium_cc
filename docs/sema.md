# Semantic analysis and the backend boundary

The normal frontend pipeline is `Lexer -> Preprocessor -> Parser -> Sema`.
`Sema::analyze(TranslationUnit&)` returns true only if semantic analysis finishes
without errors. The CLI runs this pipeline for `-fsyntax-only`, explicit frontend actions,
and each source compiled through the native driver. `--dump-ast` stops after
parsing; `--dump-sema` prints the typed, converted AST after successful Sema.
Neither mode prints a partial AST after an error in its pipeline.

## Current coverage

Sema checks the subset the parser can construct: file-scope variables and
typedefs, function declarations and definitions, named parameters, nested
blocks, expression statements, returns, `if`/`else`, `while`, `for`, `break`, `continue`,
literals, identifiers, unary and binary
operators, assignments, calls, indexing, conditional expressions and `sizeof`.
Ordinary names and tags use separate namespaces. Parameters hide ordinary
globals, while references to globals and functions must have a visible declaration
at their point of use. Recursion works because a function is registered before
its body is analyzed. Compatible redeclarations share a canonical declaration;
incompatible declarations and multiple function bodies are diagnosed.

Struct and union types now reference a canonical `RecordDecl` instead of copying
fields or completeness into `Type`. Redeclarations and qualified type views reach
one definition; completing it updates existing views, including recursive pointer
types. The definition references ASTContext-owned `FieldDecl` nodes with source
locations and stable declaration-order indices. `MemberExpr::field` retains the
resolved field identity. Field indices are independent of target byte offsets.

The parser stores the fields of a struct or union in source order. Sema binds
the tag before checking those fields and completes the definition only after
the checks succeed. A pointer to the enclosing record is valid. A field that
contains the enclosing record by value is incomplete at that point. Duplicate
members and repeated definitions produce notes pointing to the earlier source.

Tag lookup follows the enclosing scopes. A standalone forward declaration or
definition can hide an outer tag. An existing typedef keeps its original record
identity. Tags introduced in a parameter list expire with the prototype or stay
visible in the body of a function definition. Member access propagates qualifiers
through nested records and arrays. A record containing a const subobject cannot
be assigned as a whole.

Use the [record fixtures](../Tests/AST/fixtures/records/) to inspect these checks.

```sh
build/cc1 --dump-ast Tests/AST/fixtures/records/definition.c
build/cc1 --dump-sema Tests/AST/fixtures/records/nested.c
build/cc1 --dump-sema Tests/AST/fixtures/records/layout.c
build/cc1 -fsyntax-only Tests/AST/fixtures/records/scopes.c
ctest --test-dir build -R '^ast_records$' --output-on-failure
```

The typed dump reports [target layout](memory.md#target-contract) in bytes
for complete definitions, including each member's offset. [Native field
addressing](memory.md#structures-and-unions) uses the resolved field index.
Brace initializers for records remain unfinished. Bit-fields, flexible array
members and unnamed members are diagnosed. A named field can have an anonymous
record type.

Function signatures adjust array and function parameters to pointer types.
`f(void)` has a prototype with no parameters; `f()` has an unspecified parameter
list in the selected C99 mode. Calls through prototypes check argument count and
assignment compatibility. Variadic arguments and calls without a prototype apply
default argument promotions.

Arithmetic follows integer promotions and usual arithmetic conversions, using
TargetInfo for the width of `int`, `long`, `long long` and pointers. Comparisons
and logical operators return `int`. Assignments require modifiable lvalues;
const objects, arrays, incomplete objects and temporaries cannot be assigned.
Pointer assignment checks pointee compatibility and qualifiers, including the
rejection of unsafe `T** -> const T**` conversions. Object pointers interoperate
with `void*`; function pointers do not. Pointer arithmetic and indexing require
complete object pointees. String literals have `char[N]` type, including the
terminating zero; character literals have `int` type. Character-array
initialization preserves the string's array type, infers omitted bounds, checks
explicit capacity and permits omitting only the final zero on an exact fit.
Compatible declarations share completed bounds; typedef types remain unchanged. Numeric suffixes and
integer literal base participate in type selection within the lexer's value range.

Explicit object pointer casts retain a `CastExpr` in the typed AST. They can
change the pointee type or remove qualifiers. A cast such as `(char *)s` is
valid for a `const char *s`, but writing through the result is only valid if
the underlying object is writable. The programmer must also respect alignment,
lifetime and aliasing rules. Implicit conversions retain their qualifier and
compatibility checks.

`sizeof` checks the operand without array/function decay or a top-level lvalue
load. Its result has the target's unsigned pointer-sized integer type;
`SizeofExpr::operandType` retains the inspected type. Sema checks that the
object size fits the target's `size_t`. The integer constant evaluator uses the
same layout for diagnostics and code generation without evaluating the operand.
Incomplete tentative file-scope arrays become one-element arrays
at the end of the translation unit unless a later declaration completes them.

## Warning diagnostics

[DiagnosticKinds.def](../include/cc1/Basic/DiagnosticKinds.def) defines the
ID, severity, individual option, default setting and message for each registered
warning. [DiagnosticGroups.def](../include/cc1/Basic/DiagnosticGroups.def)
lists the members of each [warning group](driver.md#warning-options).
The diagnostic engine keeps the ID when `-Werror` changes the severity.

Sema checks locals when it finishes their block or `for` scope. It checks
parameters after analyzing the function body. An identifier in `sizeof(x)`,
`(void)x` or an assignment counts as a use. A separate analysis would be needed
to diagnose variables that are only written. The local check skips volatile
objects and `extern` declarations. Both checks skip declarations in system headers.

## Integer conversion warnings

Sema enables `-Wimplicit-int-conversion` by default. It diagnoses an implicit
conversion to a narrower integer type in a return, scalar/array initializer,
ordinary assignment or fixed function argument. Each warning includes the C
source and destination types, their target widths and the conversion context.
A following note explains the destination range and suggests keeping a wider
destination or return type when the full value is needed. The return note points
to the enclosing function declaration.

For example, on a 64-bit target:

```c
int length(const char *end, const char *begin) {
    return end - begin;
}
```

The pointer difference has type `long` (64 bits), while the declared result is
`int` (32 bits). The warning explains that values outside
`[-2147483648, 2147483647]` may change. The same pointer-difference return does
not narrow on the supported i386 target.

By default, warnings allow compilation to continue. Both frontend
actions and the native driver accept `-Wno-implicit-int-conversion` to disable
this diagnostic and `-Wimplicit-int-conversion` to enable it again. The last
switch wins. Messages go to the diagnostic stream, keeping emitted MLIR and
other output separate.

The diagnostic suppresses supported integer constants that fit, known logical
results and supported `sizeof` results that fit. Conversions inside unevaluated
`sizeof` operands are not warned about, but semantic errors are still checked.
It does not perform general value-range analysis. Same-width signedness changes,
compound-assignment writeback, floating conversions and printf format checking
are separate work; absence of a warning does not establish safety.

The tests use real C fixtures in [the conversion cases](../Tests/Sema/fixtures/conversions)
and exercise i386, x86-64 and AArch64 without requiring MLIR. Driver cases also
compile and execute the narrowing example through both native executables.

## File-scope objects (in progress)

The parser now records file-scope initializer expressions in `VarDecl::init`.
Sema analyzes those expressions and applies initializer conversions, just as it
does for automatic locals. Compatible redeclarations share `canonicalDecl`.
`globalObjectDefinitions` tracks declarations with initializers by that canonical
identity and diagnoses a second initialized definition, with a note pointing to
the first definition. The map is reset for each analyzed translation unit.

For example, repeated compatible declarations and tentative definitions can
surround a single initialized definition:

```c
int counter;
extern int counter;
int counter = 3;
int counter;
```

Two declarations with initializers, such as `int counter = 3;` followed by
`int counter = 4;`, are diagnosed as a redefinition of the global object.

The function-prototype guard now surrounds symbol binding separately from the
global-definition check. Object linkage checks consult the canonical declaration,
including a `static` object redeclared through `extern`.

Sema checks initializer types; CodeGen invokes the shared AST integer evaluator
for the supported static initializer subset. A successful semantic-only check
does not yet establish complete C99 static-initializer legality. Tensorium global
operations and LLVM lowering are implemented for integer constant initializers,
null pointer initializers, global scalar/array addresses, constant pointer
offsets and zero-initialized objects. The shared AST address evaluator preserves
array dimensions and validates bounds during emission. Integer array brace lists infer bounds, convert each element and reject excess
initializers; omitted elements are initialized to zero during generation.
`InitListExpr` retains the typed initializer structure. More general aggregate
and designated initializers and static locals remain unfinished.

The [global fixtures](../Tests/CodeGen/Globals/) include successful CodeGen,
structural checks, native execution cases and rejected initializers. See
[global object support](globals.md) for the exact scope and test commands.

## Contract for MLIR generation

After a successful analysis:

- Every reachable expression has `Expr::type`; `Expr::isLval` distinguishes an
  object address from a value. Function designators are not object lvalues.
- Every identifier has `IdentExpr::decl`, referring to the visible declaration.
  Use `decl->canonicalDecl` to associate redeclarations with one backend symbol.
- `ImplicitCastExpr` makes lvalue reads, array/function decay, arithmetic
  conversion, pointer conversion, null-pointer conversion and default argument
  promotions explicit. Its result type is `Expr::type`; its operand retains its
  original type and value category.
- Ordinary assignment retains an lvalue on the left and converts the right
  operand to the stored type. Compound assignment retains the left address and
  records `BinaryExpr::computationType`; the backend must evaluate that address
  once, load and convert to the computation type, apply the operation, convert
  back to the stored type, store, and return the stored value.
- Prefix/postfix increment and decrement also retain their lvalue operands.
  Their result is a value. The backend must preserve their differing result
  timing and evaluate the operand address once.
- Logical operators, conditionals and `sizeof` retain their evaluation semantics:
  the backend must implement short-circuit/branch evaluation and must not emit
  runtime evaluation of a `sizeof` operand.

Keep `ASTContext` and the source buffers alive while consuming this tree.
`ASTContext` owns all AST nodes, including implicit casts inserted by Sema, and
its `TypePool` owns types created by both stages. Pointers between nodes and
types are non-owning. Parser and Sema can be destroyed once their passes finish;
the checked AST remains valid. `CompilerInstance` owns the context and source
buffers for a complete invocation.

The AST and semantic analysis modules have no LLVM/MLIR dependency. The optional
backend consumes checked function signatures, parameters, expressions, calls
and returns. It emits Tensorium object storage for automatic locals, modified
parameters, nested pointers and fixed-size arrays, including address-taking.
Its AST-based `LocalStorageAnalysis` selects read-only SSA bindings before each
function is emitted. Eligible initialized locals and read-only parameters avoid
memory operations; other supported automatic objects use entry-block storage,
with initialization at the appropriate source control-flow position. This is a
CodeGen decision and does not add an LLVM/MLIR dependency to Sema.
The direct LLVM conversion implements ordinary pointer ABIs; a separate MemRef
compatibility conversion retains the original scalar subset. File-scope storage
and direct global-address initializers are described in [global object support](globals.md).
See also [C memory support](memory.md).

## Boundaries of this first stage

Automatic local declarations and scalar initializers are parsed and checked,
including declaration visibility, nested scopes, typedef shadowing and initializer
conversions. File-scope initializer expressions are parsed and type-checked as
described above. Their constant-expression rules remain in progress.
Sema checks each declarator in source order, so a later initializer can use
an earlier name from the same declaration. All declarations in a `for`
initializer share the loop scope.

### Enumerations and constant bounds

Enum tags share the tag namespace with structures and unions. Sema binds each
enumerator as an `int` constant in the ordinary identifier scope after checking
its initializer. An omitted first value is zero. Later omissions increment the
previous value. Duplicate names in one scope and values outside the target
`int` range are diagnosed. Distinct names may have equal values.

On the supported targets, an enum object uses the width of `int`. Negative
enumerators select signed representation, otherwise the representation is
unsigned. Forward enum tags remain available as an extension. A typedef
retains the identity of the original tag across nested scopes.

The [integer evaluator](../lib/AST/ConstantExpr.cpp) handles enumerator
references, integer operators, integer casts and fixed-size `sizeof` expressions.
[Sema](../lib/Sema/SemaConstant.cpp) evaluates computed array bounds at their
declaration and shares the result with copies of a typedef. Bounds must be
positive and fit the AST's `int` size field. Integer constant expressions that
evaluate to zero can initialize a null pointer. See the [C fixtures](../Tests/Enums/).

### Switch statements

[Switch analysis](../lib/Sema/SemaSwitch.cpp) applies integer promotions to the
controlling expression. Each case must have an integer constant expression.
Sema converts the result to the promoted type before checking for duplicates.
For example, `-1` and `0xffffffffu` collide for a 32-bit unsigned selector.
Labels belong to the innermost switch, including labels inside a nested loop.
Each switch may have one default label. Under C99 a label precedes a statement.
Use a block or an empty statement before a declaration.

### Remaining limits

Additional control-flow syntax (`do`, `goto`), variable-length arrays
and full C99 constant-expression checking remain unsupported. Sema rejects
unsupported statements and member access on incomplete records.
The lexer stores integer magnitudes in `unsigned long long`.
The AST keeps the floating literal spelling alongside a double value used for
dumps. CodeGen rounds the spelling directly to the target `float` or `double`
precision. It rejects `long double`.
Full declaration-specifier validation, old-style function definitions, nested
prototype tag scopes and complete C99 conformance remain future work. There is
no analysis of missing returns on execution paths or unreachable code yet.
