# Native compiler driver

With `CC1_ENABLE_MLIR=ON`, `cc1` is the native compiler command. It uses the
shared `cc1_driver` library to compile and link the supported C subset.
`tensoriumcc` remains an alternate executable for the same native driver.
Building the `cc1` target also builds the driver library and `tensorium-opt`.
No separate driver executable needs to be built or launched by the user.

## Usage

```sh
# Compile one translation unit to an object.
build-mlir/cc1 -c source.c -o source.o

# Compile and link multiple translation units.
build-mlir/cc1 -I include main.c utils.c -o program

# Mix sources with existing native objects or static archives.
build-mlir/cc1 main.c utils.o libsupport.a -o program
build-mlir/cc1 main.c -L lib -lsupport -o program

# Inspect optimized Tensorium MLIR or generate native code.
build-mlir/cc1 -O2 source.c --emit-mlir
build-mlir/cc1 -S source.c -o source.s
build-mlir/cc1 -O2 main.c utils.c -o program
```

In an MLIR-enabled build, `cc1 source.c` compiles and links an executable named
`a.out`. With `-c` or `-S`, each
source produces a basename-derived `.o` or `.s` in the current directory. An
explicit `-o` selects one output and requires one source for those actions.
Multiple sources with colliding output basenames are rejected before execution.
Object-only and archive-only link invocations require only the native backend.
Library flags retain their order relative to input objects and sources.

Supported options include `-c`, `-S`, `-o`, `-I`, `-isystem`, `-isysroot`,
`-nostdinc`, `-D`, `-U`, `-std=c99`, `-L`, `-l`, `-v`, `--help`,
`--version`, `--`, and `-O0`, `-O1`, `-O2`, `-O3`, `-Os`, `-Oz`.
Unrecognized options and unsupported input formats are diagnosed.

## Warning options

The frontend and both native drivers share these warning settings. The groups
currently cover the following checks.

| Group | Individual option | Default | Check |
|---|---|---|---|
| `-Wall` | `-Wunused-variable` | Off | Unused locals, including declarations in a `for` initializer |
| `-Wextra` | `-Wunused-parameter` | Off | Unused named parameters in function definitions |
| Independent | `-Wimplicit-int-conversion` | On | [Integer narrowing](sema.md#integer-conversion-warnings) |

Use both groups to enable both unused checks. Disable a group with
`-Wno-all` or `-Wno-extra`. An individual switch takes precedence over a group
in either order. Among equally specific switches, the last one wins.
`-Werror` promotes enabled warnings, including user `#warning` directives, to
errors. `-Wno-error` restores warning severity. Neither switch enables a check.

```sh
build-mlir/cc1 -Wall -Wextra -Werror -fsyntax-only source.c
build-mlir/cc1 -Wall -Wextra -Wno-unused-parameter -c source.c
```

Use `-Werror=NAME` to enable a check and promote it to an error. Use
`-Wno-error=NAME` to keep that check at warning severity if enabled. Both
accept individual names such as `unused-parameter` and group names such as
`all` and `extra`. Empty or unknown names are rejected.

The compiler resolves enablement and severity independently. For severity,
an individual setting takes precedence over a group setting, which takes
precedence over the global setting. At equal specificity the last setting
wins. For example, `-Werror=unused-variable -Wno-unused-variable` emits no
diagnostic for an unused local. The following commands show a global policy
with one exception and a single promoted check.

```sh
build-mlir/cc1 -Wall -Wextra -Werror -Wno-error=unused-parameter -c source.c
build-mlir/cc1 -Werror=implicit-int-conversion -fsyntax-only source.c
```

## Optimization levels

The last optimization flag wins. Both `cc1 --emit-mlir` and native compilation
use the same MLIR passes before lowering to LLVM.

| Level | Tensorium MLIR |
| --- | --- |
| `-O0` (default) | Raw CodeGen output |
| `-O1` | Canonicalization |
| `-O2`, `-O3`, `-Os`, `-Oz` | Canonicalization followed by common subexpression elimination |

These passes can simplify arithmetic and reuse repeated expressions. They do
not promote Tensorium allocations to SSA or run MOpt. Native builds also pass
the selected level to Clang for LLVM IR optimization and machine code generation.
Use `cc1 -O2 -S source.c` to inspect the resulting assembly.

## System headers

On macOS arm64, CMake uses an existing `CMAKE_OSX_SYSROOT` directory or asks
`xcrun` for the macOS SDK. It also locates the Apple Clang resource directory
with `xcrun --sdk macosx clang -print-resource-dir`. Reconfigure after moving
the developer tools. At invocation time, `-isysroot DIR` overrides `SDKROOT`,
which overrides the configured SDK. The native driver passes the selected
root and the macOS 13.0 arm64 target to the backend and linker.

CC1 uses the same include search for `-E`, `-fsyntax-only`, `--emit-mlir` and
native builds. The first matching file wins.

1. For a quoted include, search the directory containing the including file.
2. Search `-I` directories in order, followed by `-isystem DIR` directories.
3. Search `usr/include` under the selected SDK root.
4. Search the compiler resource include directory for headers such as `stdbool.h`.

`-nostdinc` removes the last two steps. The preprocessor handles
`__has_include`, `__has_include_next` and `#include_next`. A user `#warning`
produces a diagnostic. The same directive in a system header is suppressed.
Unsupported system attributes and alternate linker names produce errors.

```sh
build-mlir/cc1 -E Tests/Frontend/SystemHeaders/all.c
build-mlir/cc1 -isysroot "$(xcrun --sdk macosx --show-sdk-path)" \
  Tests/Frontend/SystemHeaders/all.c -o /tmp/headers
/tmp/headers
ctest --test-dir build-mlir -R 'system_headers|preprocessor_cli' --output-on-failure
```

The [fixtures](../Tests/Frontend/SystemHeaders/) cover `stddef.h`, `stdint.h`,
`stdbool.h`, `limits.h`, `assert.h`, `stdio.h`, `stdlib.h` and `string.h` separately
and together. They exercise integer limits, member offsets, assertions, heap
storage, strings, formatted output and a temporary file. Only referenced SDK
prototypes and external objects need MLIR declarations.

CC1 selects the SDK's ANSI declarations with `_ANSI_SOURCE` and keeps
`__STDC_HOSTED__` at zero. Some C99 APIs, including `snprintf` on the tested SDK,
are hidden. POSIX and Darwin extensions, arbitrary SDK headers, glibc discovery,
variadic floating-point calls and callback APIs such as `qsort` remain outside this
tested subset. `-isysroot` changes the search root while keeping the host ABI.

## Pipeline and tool discovery

```text
source.c -> cc1 (driver) -> cc1 -cc1 --emit-mlir
         -> tensorium-opt --convert-tensorium-to-llvm
         -> mlir-translate --mlir-to-llvmir
         -> llvm-as (when available in the configured LLVM 24+ tool directory)
         -> clang -c (LLVM IR input)
         -> object.o
objects and libraries -> clang (platform linking) -> executable
```

For `-S`, the last compilation step uses `clang -S`. All C sources pass through
CC1 and Tensorium. Clang consumes the generated LLVM IR and performs native
code generation, assembly and platform linking. It does not compile the C input
as a fallback when the frontend cannot handle it.

Some LLVM 24 textual `float` constants cannot be parsed by older Clang
versions. The driver uses the configured LLVM installation's `llvm-as` to
pass bitcode to Clang when available on LLVM 24 and later. Otherwise Clang
reads textual IR directly and must accept the translator's syntax.

Tool selection is deterministic:

1. An explicit `--cc1=PATH`, `--tensorium-opt=PATH`,
   `--mlir-translate=PATH` or `--clang=PATH` overrides that tool.
2. CC1 and the optimizer are sought beside the driver executable.
3. MLIR translation uses the selected LLVM package's tools directory. Clang
   uses the path discovered at configuration time; set
   `-DTENSORIUM_DRIVER_CLANG=/path/to/clang` to choose it.
4. Missing preferred locations fall back to `PATH`.

The selected CC1 tool must support the internal `-cc1` frontend mode. The
internal invocation bypasses driver dispatch, so compiling through `cc1` cannot
recursively invoke the native pipeline. The selected MLIR translation tool must be compatible with the LLVM dialect
emitted by the build. `-v` prints the actual commands. `--help` and `--version`
do not require tool discovery. Executable overrides must resolve to executable
regular files; a missing explicit override does not fall back to another tool.

## Frontend-only actions

Explicit frontend actions remain available directly from the main command:

```sh
build-mlir/cc1 -fsyntax-only source.c
build-mlir/cc1 -E source.c
build-mlir/cc1 --dump-ast source.c
build-mlir/cc1 --dump-sema source.c
build-mlir/cc1 --dump-tokens source.c
build-mlir/cc1 --emit-mlir source.c
```

These actions operate on one translation unit and do not perform native linking.
`-fsyntax-only` parses and runs Sema without invoking CodeGen. Frontend output
modes cannot be combined. Diagnostic color options work in frontend mode and are
forwarded by native compilation.

The reserved first argument `-cc1` selects the internal frontend explicitly;
`cc1 -cc1 source.c` performs semantic checking and
`cc1 -cc1 --emit-mlir source.c` emits raw MLIR by default. The native driver uses this entry
point as a subprocess. Without MLIR support, `cc1` retains its original default
syntax/semantic checking behavior and does not provide native output actions.

## Implementation boundaries and file handling

```text
include/cc1/Driver/DriverOptions.hpp  # Actions, inputs and command-line options
include/cc1/Driver/Toolchain.hpp      # Resolved subprocess tools
include/cc1/Driver/Driver.hpp         # Entry point
lib/Driver/DriverOptions.cpp         # Parsing and action validation
lib/Driver/Toolchain.cpp             # Tool discovery
lib/Driver/Driver.cpp                # Pipeline and output handling
tools/cc1/main.cpp                   # Native/frontend dispatch
tools/tensoriumcc/main.cpp           # Alternate native driver executable
Tests/Driver/                        # C fixtures and native integration tests
```

The driver uses LLVM Support for subprocesses and filesystem operations. It
does not share parser, semantic-analysis or CodeGen state between translation
units. Inputs are passed as argument vectors, without a shell. Paths with
spaces, shell metacharacters and leading dashes are supported; `..` retains its
normal filesystem meaning when a directory symlink is involved.

Intermediates use a unique workspace under the system temporary directory.
Final objects, assembly and executables are staged beside their destinations
and published by rename after success. Normal success/error returns clean up
intermediates and staged files. A failed stage preserves an existing output;
successful outputs from earlier inputs in a multi-source `-c` invocation remain.
Outputs that alias an explicit input, including symlink/hard-link aliases, are
rejected. The first failed subprocess stops the pipeline and its positive exit
status is propagated; execution failures/signals produce a nonzero driver error.

## Native write example

The [write fixture](../Tests/Driver/fixtures/write.c) declares the POSIX LP64
signature manually, fills a three-byte local array using integer assignments,
and calls the system `write` through ordinary native linkage:

```sh
build-mlir/cc1 Tests/Driver/fixtures/write.c -o /tmp/write-example
/tmp/write-example
```

The program writes `Hi` followed by a newline. It checks the byte count, the
signed `-1` result for an invalid descriptor and a zero-length write with a null
buffer. CTest runs this fixture through both driver commands at `-O0` and `-O2`
on native 64-bit POSIX hosts. No printf, variadic ABI, string-literal CodeGen or
SDK headers are required for this example. The manual typedefs describe LP64
POSIX targets.

The [global-array write fixture](../Tests/Driver/fixtures/write_global_array.c)
combines static array slices and nested-array element addresses with void-pointer
globals and native writes. It checks the same output at both optimization levels
and verifies that a final one-past pointer is valid for a zero-length write.

## Native printf example

External integer/pointer variadic calls work with a manual prototype:

```sh
build-mlir/cc1 Tests/CodeGen/Variadic/valid/printf.c -o /tmp/printf-example
/tmp/printf-example
```

The platform supplies printf. The frontend promotes narrow integer arguments and
preserves the variadic signature through Tensorium and LLVM. The current subset
includes `%s`, `%d`, `%u`, `%ld`, `%lld`, `%c` and `%%`; this is native call support,
not a format-string checker. Floating arguments and general SDK-header parsing
remain separate work. See the [variadic test guide](../Tests/CodeGen/Variadic/README.md).

## Scope and validation

This is a native host-target driver. Cross-target selection, automatic SDK
discovery outside macOS arm64, debug options, dependency files, response files,
stdin/stdout compilation, LTO, shared-library creation and installation/package
rules remain future work. Language and ABI limitations remain those of CC1/CodeGen; adding
the driver does not establish full C99 or hosted-library compatibility.

Tests use real `.c` and `.h` fixtures and execute generated programs. Coverage
includes multi-source linking, source/object mixtures, archives and library
search, assembly, output defaults, optimization, unusual paths, output aliases,
collisions, missing tools, failures at each stage, cleanup and output preservation.
The native cases run through both `cc1` and `tensoriumcc`; additional cases cover
frontend dispatch, internal mode and the absence of recursive driver calls.

```sh
cmake --build build-mlir -j 2
ctest --test-dir build-mlir -R '^driver_' --output-on-failure
```
