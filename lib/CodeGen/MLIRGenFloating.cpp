#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "tensorium/Support/Builders.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/Support/Error.h"

mlir::Value MLIRGen::emitFloatingLiteral(const FloatLitExpr &literal) {
  auto type = lowerType(*literal.type, literal.loc);
  if (!type)
    return {};

  // Parse the spelling directly at the target precision. Going through the
  // lexer's double value can round a float twice near a halfway point.
  llvm::StringRef spelling(literal.spelling);
  if (literal.type->kind == Type::FLOAT)
    spelling = spelling.drop_back(); // Sema validated the f/F suffix.
  llvm::APFloat value(mlir::cast<mlir::FloatType>(type).getFloatSemantics());
  auto status =
      value.convertFromString(spelling, llvm::APFloat::rmNearestTiesToEven);
  if (!status) {
    diag.error(literal.loc,
               "invalid floating literal: " +
                   llvm::toString(status.takeError()),
               literal.spelling.size());
    return {};
  }
  // A nonzero subnormal can be inexact and still be representable.
  if ((*status & llvm::APFloat::opOverflow) ||
      ((*status & llvm::APFloat::opUnderflow) && value.isZero())) {
    diag.error(literal.loc,
               "floating literal is out of range for '" + literal.type->str() +
                   "'",
               literal.spelling.size());
    return {};
  }
  return tensorium::createOp<mlir::arith::ConstantOp>(
             builder, builder.getUnknownLoc(),
             builder.getFloatAttr(type, value))
      .getResult();
}
