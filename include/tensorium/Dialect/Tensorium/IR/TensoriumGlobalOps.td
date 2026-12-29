#ifndef TENSORIUM_GLOBAL_OPS_TD
#define TENSORIUM_GLOBAL_OPS_TD

def Tensorium_GlobalOp : Tensorium_SymbolOp<"global", [
    DeclareOpInterfaceMethods<SymbolUserOpInterface>]> {
  let summary = "Declare or define a global object";
  let description = [{
    An absent initial_value denotes a declaration. A unit initial_value denotes
    a zero-initialized definition. Integer, f32 and f64 objects accept scalar
    attributes of the matching type. Internal linkage requires a definition.
    A global_address attribute defines a pointer to the referenced global.
    A string initial_value defines the exact bytes of a one-dimensional i8
    array, including any embedded or trailing zero bytes. Its byte length must
    match the array extent. No terminator or padding is added by the dialect.
    A dense elements attribute defines a one-dimensional integer, f32 or f64 array
    with an exactly matching extent and element type, including zero padding.
    Writing through a pointer to a constant definition is undefined.
    Linkage describes native linkage, independently of MLIR symbol visibility.
    Declarations require non-public MLIR symbol visibility, normally private,
    even when their native linkage is external.
  }];
  let arguments = (ins SymbolNameAttr:$sym_name, TypeAttr:$object_type,
    Tensorium_GlobalLinkage:$linkage, OptionalAttr<AnyAttr>:$initial_value,
    UnitAttr:$constant);
  let assemblyFormat = "$linkage $sym_name `:` $object_type attr-dict";
  let extraClassDeclaration = !strconcat(symbolMethods, [{
    bool isDeclaration() { return !getInitialValue(); }
  }]);
  let hasVerifier = 1;
}

def Tensorium_GetGlobalOp : Tensorium_Op<"get_global", [Pure,
    DeclareOpInterfaceMethods<SymbolUserOpInterface>]> {
  let summary = "Obtain a typed pointer to a global object";
  let arguments = (ins FlatSymbolRefAttr:$name);
  let results = (outs Tensorium_PtrType:$result);
  let assemblyFormat = "$name `:` type($result) attr-dict";
}
#endif
