# Integer operators and lazy expressions

Real C fixtures cover signed/unsigned division and remainder, bitwise operations,
integer promotions, shifts with independently promoted counts, all integer
compound assignments, short-circuit `&&`/`||`, conditional `?:` and comma.
Conditional results include integers, compatible object pointers and void.

`OperatorIRTests.cpp` reads `ir.c` and verifies raw MLIR for LP64 and ILP32 targets:
operation signedness, shift widths, branch-local loads, SSA merge arguments and
absence of temporary allocations. Logical conditions and comparisons of
integers, pointers and floating values feed branches directly as `i1`.
Value contexts produce C `int` 0/1. Compound assignments evaluate their lvalue
address once and convert the result back to its storage type.

Native fixtures check effects, skipped null dereferences/divisions, nested
control flow, narrow compound results and pointer assignment calls evaluated
once. Runtime tests lower and execute each fixture at `-O0` and `-O2`. Driver
tests also compile and execute them through both `cc1` and `tensoriumcc`.

Static initializer rejection fixtures cover division by zero, signed overflow,
negative/out-of-range shifts and evaluated comma expressions. Lazy constant
arms do not evaluate skipped arithmetic errors. AST boundary tests also run
without MLIR.

Signed right shift uses arithmetic sign extension on the supported targets,
an implementation-defined C99 choice. Runtime division by zero, unrepresentable
signed division and invalid shift counts retain C undefined behavior; this
feature adds no runtime instrumentation. The [floating tests](../Floating/valid/conditions.c)
cover direct floating conditions and short-circuit evaluation. Full C99 constant
expression legality, general null-pointer constant recognition and `sizeof` in
static initializers remain separate work.

```sh
cmake --build "$HOME/Developer/build/tensorium-llvm24" -j 2 &&
ctest --test-dir "$HOME/Developer/build/tensorium-llvm24" \
  -R 'mlir_operator_|driver_.*operators|ast_constant_expr|mlir_codegen' \
  --output-on-failure
```
