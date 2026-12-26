# C object memory

CC1 emits Tensorium memory operations and typed pointers. General C object
memory uses the `tensorium_to_llvm` library and the
`--convert-tensorium-to-llvm` pass in `tensorium-opt`. This pass also lowers
`arith`, `cf` and `func`, yielding the LLVM dialect directly.

## Supported subset

- Automatic integer/floating-point object storage and fixed-size array storage.
- Fixed-size structures and unions, nested records, arrays of records, member
  addresses, ordinary loads and stores, and pointer-based calls.
- Local pointers, pointers to pointers, address-taking and reassignment of
  pointer parameters, and pointer results from functions.
- Array decay, indexing (including `i[p]`), arrays of pointers, multidimensional
  arrays, and pointers to whole fixed-size array rows.
- Pointer addition/subtraction by an integer, `+=`/`-=` on pointers, pointer
  differences in elements, equality and relational pointer comparisons.
- Null pointer constants, pointer conditions, logical not, pointer and integer
  pre/post increment/decrement, all integer compound assignments, and `sizeof` for supported
  complete objects. Compound assignments evaluate their address once, compute
  in the promoted type and convert the stored/result value back to the object type.
- Ordinary native pointer parameters and results at external function calls,
  including object-pointer conversions to/from `void *` and explicit casts
  between supported object pointer types.
- Native `int`, unsigned int, long, unsigned long, long long and unsigned long
  long function results. Narrow integer return ABI extensions remain unfinished.

The frontend supports floating-point storage and [scalar conversions](mlir_backend.md#floating-point-scalars).
Floating-point arithmetic remains pending. Integer
operators and lazy expressions are covered by the [operator tests](../Tests/CodeGen/Operators/README.md).
Explicit array bounds must currently be positive integer literals. Character
arrays can infer an omitted bound from a narrow string initializer. Globals
contain the initialized bytes directly; automatic arrays receive an independent
complete-object copy at each execution of their declaration, with zero padding
when needed. An exact character fit may omit the final zero. Integer array brace initializers evaluate explicit elements at the declaration
and use typed `tensorium.zero_fill` operations for omitted elements. LLVM lowers
the latter to memset with a byte count derived from the target layout. General
aggregate initializers and variable-length arrays are not implemented.
Native code generation still lacks by-value record arguments and results,
static local storage, function pointers, general integer/pointer casts,
volatile or atomic accesses and protected pointers. File-scope object support is
described in [global objects](globals.md).
This milestone does not claim complete C memory support.

Native object/void-pointer boundaries are supported with correctly declared
external functions. This removes the previous `void *` barrier to ordinary
allocation/release interfaces; full SDK-header and hosted-library integration
remain incomplete. Native allocation does not require a compiler-owned allocator.
Heap allocation tracking and protection metadata are not implemented.

## SSA bindings and automatic storage

`LocalStorageAnalysis` runs on the typed AST before a function is emitted. A
scalar parameter can stay in SSA when it is neither modified nor addressed. An
automatic scalar local can stay in SSA when it has an initializer, is neither
modified nor addressed, is non-volatile and does not refer to itself while its
initializer is evaluated. Unsupported AST nodes conservatively require storage.
The backend's existing type and volatile-access restrictions still apply.

For example, the generator binds `y` directly to its initializer result:

```c
int f(int x) {
  int y = x + 1;
  return y * 2;
}
```

This function needs no Tensorium allocation, load or store. The choice is made
during generation, without relying on a later promotion or cleanup pass.
Read-only bindings remain SSA values in `if`, `while` and `for` bodies.

A pointer variable can also be an SSA value while the pointed-to object remains
mutable. Writing through `*p` or `p[i]` does not itself modify `p`; rebinding or
incrementing `p` does. Pointee loads and stores remain real memory accesses, and
copying a loaded value into a local preserves the value read at initialization.
For the current fixed-size type subset, `sizeof` does not evaluate its operand,
so `sizeof(x++)` and `sizeof(&x)` do not require storage for an otherwise
unmodified, non-addressed `x`.

Modified or address-taken parameters are allocated and initialized in the
function entry block. Other automatic objects that require storage, including
fixed-size arrays and mutable loop locals, also receive entry-block allocations.
Their initializers remain at the source declaration: they run on each relevant
iteration, after any preceding conditions, and are skipped when control flow
does not reach the declaration. Uninitialized locals receive no implicit store.
Different declarations keep distinct allocations, including shadowed objects
whose lifetimes overlap.

This placement reserves storage once per function invocation. It does not add
lexical lifetime markers, protected allocation identities or dynamic stack
save/restore. VLAs remain unsupported. Hand-written Tensorium IR may still put
an `alloca` inside a loop; the operation retains its per-execution semantics and
the LLVM conversion does not perform this frontend placement policy.

Supported file-scope objects and static address initializers are described in
[global object support](globals.md). Complete C99 static-initializer checking
remains unfinished.

## IR and representation

`!tensorium.array<N, T>` describes a contiguous memory object, not an SSA tensor.
Arrays may contain scalar objects, typed pointers, records or other arrays. `N` must be
positive. A pointer to an array is distinct from a pointer to its first element.
`tensorium.array_decay` verifies that relationship and derives the latter.

`tensorium.alloca`, `load` and `store` handle pointer-valued storage as well as
scalar objects. `tensorium.ptr_offset` advances by a signed number of pointee
objects, using the complete object stride, including array rows. CC1 extends
signed/unsigned indices appropriately to the compilation target's pointer width
before emitting offsets. The lowering does not add LLVM `inbounds` promises.

`!tensorium.void` is an incomplete pointee marker inside
`!tensorium.ptr<!tensorium.void>`. It has no allocation stride and cannot be a
standalone stored/loaded object or array element. `tensorium.ptr_cast` preserves
the address between identical pointer types or when one endpoint is a void
pointer. An explicit conversion between distinct object types uses the
`reinterpret` flag. For example, the following cast makes subsequent offsets
count bytes.

```mlir
%bytes = tensorium.ptr_cast %word {reinterpret} : <i32> -> <i8>
```

Changing only C qualifiers or integer signedness can reuse the same SSA value.
LLVM lowering erases the pointer cast because both pointers share the
opaque native representation. Pointer-valued objects containing void pointers
remain complete objects and support ordinary storage. The scalar MemRef
compatibility path still rejects opaque pointees.

`tensorium.null` produces a typed null. `tensorium.ptr_cmp` supports `eq`, `ne`,
`ult`, `ule`, `ugt`, `uge` and requires matching pointer types.
`tensorium.ptr_diff` computes a signed difference in elements, requiring pointers
into the same array object and a representable result. Its lowering computes
the byte difference and divides by the target allocation stride, before any
result-width conversion.

The direct conversion maps typed pointers to ordinary opaque LLVM pointers and
arrays recursively to LLVM array types. This supports storing a pointer in a
pointer-sized slot and preserves the ordinary pointer ABI at calls/returns.
Allocation, load and store use ABI alignment supplied by LLVM for the converted
object type. Each allocation execution creates an object whose storage lasts
until the enclosing automatic allocation scope ends.

## Structures and unions

CC1 maps each canonical record declaration to a module-local identity.
`!tensorium.record<@Node>` can refer to itself through a pointer. A separate
`tensorium.record_def` symbol stores the field types in declaration order
along with byte offsets, size, alignment and the optional `is_union` marker.
Scoped tags with the same spelling receive different symbols.

```mlir
module attributes {llvm.data_layout = "e-p:64:64-i64:64"} {
  tensorium.record_def @Node [i32, !tensorium.ptr<!tensorium.record<@Node>>]
    {alignment = 8 : i64, size = 16 : i64, offsets = array<i64: 0, 8>}
  func.func @value(%p: !tensorium.ptr<!tensorium.record<@Node>>) -> i32 {
    %a = tensorium.field_addr %p[0] : <!tensorium.record<@Node>> -> <i32>
    %v = tensorium.load %a : <i32>
    return %v : i32
  }
}
```

The generator takes the address of the base object for `.` and evaluates
the pointer for `->`. The pure `tensorium.field_addr` operation selects a
field by index. The verifier checks the definition, index and result pointee.
Reads, writes, address-taking and array decay reuse the existing memory ops.

LLVM lowering resolves nested records and checks the physical layout against
`llvm.data_layout` before rewriting any operations. Structure members use a
typed GEP. Union members share the base address. A zero-length array of the
most strictly aligned member sets the alignment of the union's byte storage.
Pointers can cross the native call boundary. Passing or returning a record by
value still needs target-specific ABI classification.

Try the [linked node example](../Tests/CodeGen/Memory/valid/record_heap.c)
or the [character buffer example](../Tests/AST/fixtures/records/name_buffer.c).

```sh
build/cc1 --emit-mlir Tests/CodeGen/Memory/valid/record_heap.c
build/cc1 Tests/AST/fixtures/records/name_buffer.c -o build/name_buffer
build/name_buffer
```

## Target contract

CC1 records its target in module attributes `llvm.data_layout` and
`llvm.target_triple`. The conversion requires a valid explicit data layout and
derives index width and object allocation stride from it. It does not infer the
target from the machine running the compiler. `sizeof` uses the frontend's
matching target sizes for the supported object types and does not evaluate its
operand. Tests cover 32-bit and 64-bit LLVM layouts independently of the host.

The [AST layout calculator](../lib/AST/TypeLayout.cpp) uses the target preset
to compute size, alignment and byte offsets. Each structure member starts at
the next address compatible with its alignment. Union members all start at
offset zero. Both kinds round the final size up to the largest member
alignment, so an array of records includes each element's trailing padding.
Pointers use the target pointer size even when the pointee is incomplete.
The calculator checks array products, member additions and padding against
the range of the target's `size_t`.

Inspect the layout for the current target with
`build/cc1 --dump-sema Tests/AST/fixtures/records/layout.c`.
On macOS AArch64 the `Node` fields start at bytes 0, 4 and 8. Each node
occupies 16 bytes. The i386 preset assigns the same offsets but a 12-byte
stride because the pointer occupies four bytes.

The layout requirement also applies to hand-written or previously saved modules
that contain only standard operations. For example, the current AArch64/macOS
preset uses:

```mlir
module attributes {
  llvm.data_layout = "e-m:o-i64:64-i128:128-n32:64-S128",
  llvm.target_triple = "arm64-apple-macosx13.0.0"
} {
}
```

Use the layout of the intended target rather than copying this preset for a
different platform. Fresh output from `cc1 --emit-mlir` includes the target
attributes automatically; standard canonicalization preserves them.

This is an unprotected lowering. It adds no bounds, lifetime or null checks.
The usual C rules for valid accesses, one-past pointers, pointer differences and
object lifetime apply. Future MemProtect passes must run before pointer types
and derivation are erased by conversion to LLVM.

## Compatibility with MemRef

`--convert-tensorium-to-memref` remains available for its original scalar
subset. It uses rank-zero MemRef descriptors and intentionally rejects nested
pointer storage and external pointer declarations. General C pointer variables
are not represented using nested MemRefs. Native scalar compatibility tests
continue to exercise that path independently of the direct LLVM path.

## Build and execute

```sh
cmake --build "$HOME/Developer/build/tensorium-llvm24" -j 2 &&
ctest --test-dir "$HOME/Developer/build/tensorium-llvm24" \
  -R 'mlir_memory_|tensorium_to_llvm_|mlir_codegen|local_storage_analysis|mlir_local_ssa|mlir_parameter_ssa_runtime|mlir_ssa_' \
  --output-on-failure
```

The C fixtures under `Tests/CodeGen/Memory/valid` are compiled and run at `-O0`
and `-O2`. The external-call fixture links a separate Clang-compiled translation
unit, exercising both directions of the pointer ABI. Conversion fixtures cover
layouts, parse/print round-trips, idempotence, verifier failures, invalid target
layouts and rejection of residual Tensorium types hidden in metadata.

`Tests/CodeGen/SSA` adds raw-IR checks and native fixtures for read-only bindings,
mutable fallbacks, entry-block allocations and loop initializer evaluation.
Its analysis-only fixture is never generated or executed. See
[the SSA test guide](../Tests/CodeGen/SSA/README.md) for individual test names and
commands. A registered test describes coverage; consult the current CTest run
for its validation result.

## Generation audit

The [memory and CodeGen audit](audits/memory_codegen_audit.md) records actual
generated IR, remaining frontend/ABI gaps, redundant memory traffic, and
the original SSA/storage proposal. Its measurements describe the older compiler
baseline, before SSA binding selection and entry-block allocation placement.
They have not been remeasured for the current generator. Lexical lifetime,
general mutable-variable SSA construction and protected-memory work remain open.
