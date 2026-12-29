#ifndef TENSORIUM_FUNCTION_OPS_TD
#define TENSORIUM_FUNCTION_OPS_TD

def Tensorium_ExternFuncOp : Tensorium_SymbolOp<"extern_func"> {
  let summary = "Declare an external function with an explicit fixed signature";
  let description = [{
    The function type records the fixed parameters and zero or one result.
    The variadic marker permits additional promoted scalar arguments at calls.
    Fixed parameters and results support i32, i64 and object pointers. Native
    linkage is external, independently of private MLIR symbol visibility.
    This operation has no body and does not model va_list or variadic access.
  }];
  let arguments = (ins SymbolNameAttr:$sym_name,
    TypeAttrOf<FunctionType>:$function_type, UnitAttr:$variadic);
  let assemblyFormat = "$sym_name `:` $function_type attr-dict";
  let extraClassDeclaration = !strconcat(symbolMethods, [{
    bool isDeclaration() { return true; }
  }]);
  let hasVerifier = 1;
}

def Tensorium_CallOp : Tensorium_Op<"call", [
    DeclareOpInterfaceMethods<SymbolUserOpInterface>]> {
  let summary = "Call a declared external function with promoted scalar arguments";
  let description = [{
    Fixed argument and result types must match the external declaration.
    Trailing arguments require a variadic declaration and are promoted i32,
    i64, f64 or object-pointer values. Calls have unknown memory effects and must
    not be removed or speculated simply because their results are unused.
  }];
  let arguments = (ins FlatSymbolRefAttr:$callee, Variadic<AnyType>:$arguments);
  let results = (outs Variadic<AnyType>:$results);
  let assemblyFormat = "$callee `(` $arguments `)` attr-dict `:` functional-type($arguments, $results)";
}
#endif
