#ifndef TENSORIUM_RECORD_OPS_TD
#define TENSORIUM_RECORD_OPS_TD

def Tensorium_RecordDefOp : Tensorium_SymbolOp<"record_def"> {
  let summary = "Define the fields and target layout of a structure or union";
  let description = [{
    Fields follow declaration order. Size, alignment and offsets are in bytes.
    The LLVM conversion checks the layout against the module data layout.
    All union members share offset zero.
  }];
  let arguments = (ins SymbolNameAttr:$sym_name, TypeArrayAttr:$fields,
    I64Attr:$size, I64Attr:$alignment, DenseI64ArrayAttr:$offsets,
    UnitAttr:$is_union);
  let assemblyFormat = "$sym_name $fields attr-dict";
  let hasVerifier = 1;
}

def Tensorium_FieldAddrOp : Tensorium_Op<"field_addr", [Pure,
    DeclareOpInterfaceMethods<SymbolUserOpInterface>]> {
  let summary = "Compute a typed member address without reading the record";
  let arguments = (ins Tensorium_PtrType:$base, I32Attr:$index);
  let results = (outs Tensorium_PtrType:$result);
  let assemblyFormat = "$base `[` $index `]` attr-dict `:` type($base) `->` type($result)";
}

#endif
