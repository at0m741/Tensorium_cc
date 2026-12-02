#include "cc1/CodeGen/MLIRGen.hpp"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include "tensorium/Support/Builders.h"

mlir::FlatSymbolRefAttr
MLIRGen::getOrCreateStringGlobal(const StringLitExpr &literal) {
  auto found = stringLiterals.find(&literal);
  if (found != stringLiterals.end())
    return found->second;
  std::string bytes = literal.val;
  bytes.push_back('\0');
  auto name =
      createByteGlobal(builder.getStringAttr(bytes),
                       ".tensorium.str." + std::to_string(nextStringId++));
  if (name)
    stringLiterals[&literal] = name;
  return name;
}

mlir::FlatSymbolRefAttr
MLIRGen::createByteGlobal(mlir::StringAttr bytes,
                          const std::string &symbolName) {
  auto type = tensorium::ArrayType::get(
      builder.getContext(), bytes.getValue().size(), builder.getI8Type());
  auto *parent = builder.getInsertionBlock()->getParentOp();
  auto module = mlir::dyn_cast<mlir::ModuleOp>(parent);
  if (!module)
    module = parent->getParentOfType<mlir::ModuleOp>();
  if (!module) {
    diag.error({}, "byte storage requires an enclosing module");
    return {};
  }
  // The dot keeps generated names outside the C identifier namespace.
  auto name = mlir::FlatSymbolRefAttr::get(builder.getContext(), symbolName);
  mlir::OpBuilder::InsertionGuard guard(builder);
  builder.setInsertionPointToEnd(module.getBody());
  auto global = tensorium::createOp<tensorium::GlobalOp>(
      builder, builder.getUnknownLoc(), name.getAttr(),
      mlir::TypeAttr::get(type),
      tensorium::GlobalLinkageAttr::get(builder.getContext(),
                                        tensorium::GlobalLinkage::internal),
      bytes, builder.getUnitAttr());
  global.setVisibility(mlir::SymbolTable::Visibility::Private);
  return name;
}

Address MLIRGen::emitStringLiteral(const StringLitExpr &literal) {
  auto name = getOrCreateStringGlobal(literal);
  if (!name)
    return {};
  auto type = lowerType(*literal.type, literal.loc);
  if (!type)
    return {};
  auto address = tensorium::createOp<tensorium::GetGlobalOp>(
      builder, builder.getUnknownLoc(),
      tensorium::PtrType::get(builder.getContext(), type), name);
  return {address.getResult(), type, literal.type};
}

mlir::StringAttr MLIRGen::getStringArrayInitializer(const VarDecl &var) {
  auto *literal = dynamic_cast<const StringLitExpr *>(var.init);
  if (!literal || !var.type->isArray() || !var.type->elemType->isCharacter() ||
      var.type->arraySize <= 0 ||
      literal->val.size() > static_cast<size_t>(var.type->arraySize)) {
    diag.error(var.loc, "MLIR generation requires a checked character array "
                        "string initializer");
    return {};
  }
  std::string bytes = literal->val;
  bytes.resize(static_cast<size_t>(var.type->arraySize), '\0');
  return builder.getStringAttr(bytes);
}

mlir::LogicalResult MLIRGen::emitStringArrayInitializer(const VarDecl &var,
                                                        Address address) {
  auto bytes = getStringArrayInitializer(var);
  if (!bytes)
    return mlir::failure();
  auto found = arrayInitializers.find(bytes);
  mlir::FlatSymbolRefAttr name;
  if (found != arrayInitializers.end()) {
    name = found->second;
  } else {
    name =
        createByteGlobal(bytes, ".tensorium.array_init." +
                                    std::to_string(arrayInitializers.size()));
    if (!name)
      return mlir::failure();
    arrayInitializers[bytes] = name;
  }
  auto source = tensorium::createOp<tensorium::GetGlobalOp>(
      builder, builder.getUnknownLoc(),
      tensorium::PtrType::get(builder.getContext(), address.elementType), name);
  // Copy the complete object at its declaration. Storage itself stays in entry.
  auto value = emitLoad({source.getResult(), address.elementType, var.type});
  emitStore(value, address);
  return mlir::success();
}
