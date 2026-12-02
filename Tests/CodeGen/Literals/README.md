# Narrow character emission and string storage

Character literals emit C `int` constants, including in integer global
initializers. The current compiler uses signed 8-bit plain characters on its
target presets; numeric character escapes above 127 therefore sign-extend to
`int`. The result does not depend on the compiler host's `char` signedness.

Both character and string lexing share byte decoding for simple C escapes,
one-to-three-digit octal escapes and hexadecimal escapes. Hex escapes consume
all consecutive hexadecimal digits; an adjacent string can separate an escape
from another hex digit. Missing hex digits, values above 255 and unknown escapes
are diagnosed. Multi-character constants, wide literals and universal character
names remain unsupported.

Each evaluated string-literal occurrence has one internal constant Tensorium
byte-array global. The frontend appends one zero after the decoded bytes and
preserves embedded zeros. `"A\0B"` therefore occupies four bytes. Identical
literal occurrences are not pooled, and pointer equality between different
occurrences must not be assumed. The same occurrence has stable static storage
across calls and loop iterations. A literal used only by `sizeof` requires no
emitted object.

`tensorium.global` accepts a string attribute only for an exactly matching
one-dimensional i8 array. This dialect initializer is general byte data: it adds
no terminator itself. LLVM lowering preserves the bytes and constant/internal
linkage. C still gives ordinary string expressions `char[N]` type; modifying a
literal has undefined behavior.

Real C fixtures cover characters, empty strings, embedded zeros, numeric escapes,
adjacent strings, indexing and loop storage. The lexer suite reads fixture files
and runs without MLIR. Raw-IR tests check i386, x86-64 and AArch64 presets, repeat
generation with the same generator, verify parsing round trips, and inspect LLVM
globals. Native tests execute at `-O0` and `-O2`; driver tests exercise both
`cc1` and `tensoriumcc`.

The AST address evaluator recognizes literal roots and constant offsets,
including the terminator and final one-past addresses. Its result retains the
original literal node and typed array path, with no MLIR dependency. The
`ast_address_constant` suite reads real C fixtures and checks all target presets.

Global pointer initializers such as `const char *p = "Hello"` now map the
literal root to an internal byte-array symbol through `GlobalAddressAttr`.
Constant offsets, addresses of elements, pointers to the complete array,
object/void-pointer conversion and final one-past positions use the same typed
paths. Internal/external linkage and pointer constness remain independent of
literal storage. Pointer variables can be rebound without modifying the literal.

`GlobalStringIRTests.cpp` checks symbolic raw-IR initializers and LLVM address/GEP
regions on all three target presets, including generator reuse. Rejection cases
cover bounds, nonconstant offsets, pointer-variable reads, type mismatches and
assignments to const pointers. Native tests cover multi-file linkage and `write`
from global string pointers through both drivers, including `-O0` and `-O2`.

Array initializers such as `char p[] = "Hello"` remain subsequent work. SDK
headers and variadic calls remain separate work.

```sh
cmake --build "$HOME/Developer/build/tensorium-llvm24" -j 2 &&
ctest --test-dir "$HOME/Developer/build/tensorium-llvm24" \
  -R 'literal|global_bytes|ast_constant_expr|preprocessor|diagnostics' \
  --output-on-failure
```
