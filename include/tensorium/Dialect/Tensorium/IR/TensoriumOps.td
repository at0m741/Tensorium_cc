
#ifndef TENSORIUM_DIALECT_TENSORIUM_IR_TENSORIUMOPS_TD
#define TENSORIUM_DIALECT_TENSORIUM_IR_TENSORIUMOPS_TD

include "mlir/IR/OpBase.td"
include "mlir/Interfaces/SideEffectInterfaces.td"
include "TensoriumTypes.td"
include "TensoriumEnums.td"
include "mlir/IR/SymbolInterfaces.td"

class Tensorium_Op<string mnemonic, list<Trait> traits = []>
    : Op<Tensorium_Dialect, mnemonic, traits>;

// Keep symbol names and visibility consistent across MLIR versions.
class Tensorium_SymbolOp<string mnemonic, list<Trait> traits = []>
    : Tensorium_Op<mnemonic, !listconcat([Symbol], traits)> {
  string symbolMethods = [{
    ::mlir::StringAttr getNameAttr() { return getSymNameAttr(); }
    ::mlir::SymbolTable::Visibility getVisibility() {
      // SymbolTable dispatches through this interface: read storage directly.
      auto attr = (*this)->getAttrOfType<::mlir::StringAttr>(
          "sym_visibility");
      if (!attr || attr.getValue() == "public")
        return ::mlir::SymbolTable::Visibility::Public;
      return attr.getValue() == "private"
          ? ::mlir::SymbolTable::Visibility::Private
          : ::mlir::SymbolTable::Visibility::Nested;
    }
    void setVisibility(::mlir::SymbolTable::Visibility visibility) {
      auto name = "sym_visibility";
      if (visibility == ::mlir::SymbolTable::Visibility::Public) {
        (*this)->removeAttr(name);
        return;
      }
      (*this)->setAttr(name, ::mlir::StringAttr::get(getContext(),
          visibility == ::mlir::SymbolTable::Visibility::Private
              ? "private" : "nested"));
    }
  }];
  let extraClassDeclaration = symbolMethods;
}

include "TensoriumMemoryOps.td"
include "TensoriumRecordOps.td"
include "TensoriumGlobalOps.td"
include "TensoriumFunctionOps.td"

#endif
