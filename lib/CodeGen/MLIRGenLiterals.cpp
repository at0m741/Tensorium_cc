#include "cc1/CodeGen/MLIRGen.hpp"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include "tensorium/Support/Builders.h"

Address MLIRGen::emitStringLiteral(const StringLitExpr &literal) {
  auto type = lowerType(*literal.type, literal.loc);
  if (!type)
    return {};
  auto found = stringLiterals.find(&literal);
  mlir::FlatSymbolRefAttr name;
  if (found != stringLiterals.end()) {
    name = found->second;
  } else {
    auto module = builder.getInsertionBlock()
                      ->getParentOp()
                      ->getParentOfType<mlir::ModuleOp>();
    if (!module) {
      diag.error(literal.loc, "string storage requires an enclosing module");
      return {};
    }
    // The dot keeps generated names outside the C identifier namespace.
    name = mlir::FlatSymbolRefAttr::get(builder.getContext(),
                                        ".tensorium.str." +
                                            std::to_string(nextStringId++));
    std::string bytes = literal.val;
    bytes.push_back('\0');
    {
      mlir::OpBuilder::InsertionGuard guard(builder);
      builder.setInsertionPointToEnd(module.getBody());
      auto global = tensorium::createOp<tensorium::GlobalOp>(
          builder, builder.getUnknownLoc(), name.getAttr(),
          mlir::TypeAttr::get(type),
          tensorium::GlobalLinkageAttr::get(builder.getContext(),
                                            tensorium::GlobalLinkage::internal),
          builder.getStringAttr(bytes), builder.getUnitAttr());
      global.setVisibility(mlir::SymbolTable::Visibility::Private);
    }
    stringLiterals[&literal] = name;
  }
  auto address = tensorium::createOp<tensorium::GetGlobalOp>(
      builder, builder.getUnknownLoc(),
      tensorium::PtrType::get(builder.getContext(), type), name);
  return {address.getResult(), type, literal.type};
}
