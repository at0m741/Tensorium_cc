#include "cc1/AST/ConstantExpr.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "tensorium/Support/Builders.h"

mlir::Attribute MLIRGen::getIntegerArrayInitializer(const VarDecl &var) {
  auto *list = dynamic_cast<const InitListExpr *>(var.init);
  auto type = lowerType(*var.type, var.loc);
  if (!list || !type)
    return {};
  auto element = mlir::cast<mlir::IntegerType>(
      mlir::cast<tensorium::ArrayType>(type).getElementType());
  llvm::SmallVector<llvm::APInt> values;
  bool allZero = true;
  for (auto *expression : list->elements) {
    auto constant = evaluateIntegerConstant(*expression, target);
    if (!constant.value) {
      const char *message = "global array initializer requires supported "
                            "integer constant expressions";
      if (constant.error == ConstantEvalError::SignedOverflow)
        message = "signed overflow in global array initializer";
      else if (constant.error == ConstantEvalError::DivisionByZero)
        message = "division by zero in global array initializer";
      else if (constant.error == ConstantEvalError::InvalidShift)
        message = "invalid shift in global array initializer";
      diag.error(expression->loc, message);
      return {};
    }
    values.emplace_back(element.getWidth(), constant.value->bits);
    allZero &= values.back().isZero();
  }
  if (allZero)
    return builder.getUnitAttr();
  values.resize(static_cast<size_t>(var.type->arraySize),
                llvm::APInt(element.getWidth(), 0));
  auto shaped = mlir::RankedTensorType::get({var.type->arraySize}, element);
  return mlir::DenseIntElementsAttr::get(shaped, values);
}

mlir::LogicalResult MLIRGen::emitIntegerArrayInitializer(const VarDecl &var,
                                                         Address address) {
  auto *list = dynamic_cast<const InitListExpr *>(var.init);
  if (!list)
    return mlir::failure();
  auto loc = builder.getUnknownLoc();
  auto elementType =
      mlir::cast<tensorium::ArrayType>(address.elementType).getElementType();
  auto pointerType = tensorium::PtrType::get(builder.getContext(), elementType);
  auto base = tensorium::createOp<tensorium::ArrayDecayOp>(
                  builder, loc, pointerType, address.base)
                  .getResult();
  auto at = [&](size_t index) -> mlir::Value {
    if (!index)
      return base;
    auto integer = builder.getIntegerType(target.sizeofPointer * 8);
    auto offset = tensorium::createOp<mlir::arith::ConstantOp>(
        builder, loc,
        builder.getIntegerAttr(integer, static_cast<int64_t>(index)));
    return tensorium::createOp<tensorium::PtrOffsetOp>(
               builder, loc, pointerType, base, offset.getResult())
        .getResult();
  };
  // Choose left-to-right evaluation and initialize each explicit element once.
  for (size_t i = 0; i < list->elements.size(); ++i) {
    auto value = emitExpr(*list->elements[i]);
    if (!value)
      return mlir::failure();
    emitStore(value, {at(i), elementType, var.type->elemType});
  }
  auto remaining =
      static_cast<size_t>(var.type->arraySize) - list->elements.size();
  if (remaining)
    tensorium::createOp<tensorium::ZeroFillOp>(
        builder, loc, at(list->elements.size()),
        builder.getI64IntegerAttr(remaining));
  return mlir::success();
}
