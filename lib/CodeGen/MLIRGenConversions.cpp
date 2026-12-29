#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include "tensorium/Support/Builders.h"

mlir::Value MLIRGen::emitScalarToBool(mlir::Value value, SourceLoc sourceLoc) {
  using namespace mlir::arith;
  using tensorium::createOp;
  if (!value)
    return {};
  auto type = value.getType();
  auto loc = builder.getUnknownLoc();
  if (type.isInteger(1))
    return value;
  if (mlir::isa<mlir::IntegerType>(type)) {
    auto zero =
        createOp<ConstantOp>(builder, loc, builder.getIntegerAttr(type, 0));
    return createOp<CmpIOp>(builder, loc, CmpIPredicate::ne, value,
                            zero.getResult())
        .getResult();
  }
  if (mlir::isa<mlir::FloatType>(type)) {
    // Both signed zeros compare equal to zero. NaN converts to true.
    auto zero =
        createOp<ConstantOp>(builder, loc, builder.getFloatAttr(type, 0.0));
    return createOp<CmpFOp>(builder, loc, CmpFPredicate::UNE, value,
                            zero.getResult())
        .getResult();
  }
  if (mlir::isa<tensorium::PtrType>(type)) {
    auto zero = createOp<tensorium::NullOp>(builder, loc, type);
    return createOp<tensorium::PtrCmpOp>(builder, loc, builder.getI1Type(),
                                         tensorium::PtrPredicate::ne, value,
                                         zero.getResult())
        .getResult();
  }
  diag.error(sourceLoc, "boolean conversion requires a scalar value");
  return {};
}

mlir::Value MLIRGen::emitArithmeticConversion(mlir::Value value,
                                              const Type &from, const Type &to,
                                              SourceLoc sourceLoc) {
  using namespace mlir::arith;
  using tensorium::createOp;
  if (!value)
    return {};
  if (to.kind == Type::BOOL)
    return emitScalarToBool(value, sourceLoc);
  if (from.isIntegral() && to.isIntegral())
    return emitIntegerConversion(value, from, to, sourceLoc);

  auto destination = lowerType(to, sourceLoc);
  if (!destination)
    return {};
  auto source = value.getType();
  if (source == destination)
    return value;

  auto loc = builder.getUnknownLoc();
  if (from.isFloating() && to.isFloating()) {
    if (source.getIntOrFloatBitWidth() < destination.getIntOrFloatBitWidth())
      return createOp<ExtFOp>(builder, loc, destination, value).getResult();
    return createOp<TruncFOp>(builder, loc, destination, value).getResult();
  }
  // MLIR integers are signless. The C integer type selects the conversion.
  if (from.isIntegral() && to.isFloating()) {
    if (from.isSigned())
      return createOp<SIToFPOp>(builder, loc, destination, value).getResult();
    return createOp<UIToFPOp>(builder, loc, destination, value).getResult();
  }
  if (from.isFloating() && to.isIntegral()) {
    if (to.isSigned())
      return createOp<FPToSIOp>(builder, loc, destination, value).getResult();
    return createOp<FPToUIOp>(builder, loc, destination, value).getResult();
  }
  diag.error(sourceLoc, "arithmetic conversion requires arithmetic operands");
  return {};
}

mlir::Value MLIRGen::emitIntegerConversion(mlir::Value value, const Type &from,
                                           const Type &to,
                                           SourceLoc sourceLoc) {
  using tensorium::createOp;
  if (!value)
    return {};
  auto destination = lowerType(to, sourceLoc);
  if (!destination)
    return {};
  auto source = mlir::dyn_cast<mlir::IntegerType>(value.getType());
  auto result = mlir::dyn_cast<mlir::IntegerType>(destination);
  if (!source || !result) {
    diag.error(sourceLoc, "integer conversion requires integer MLIR types");
    return {};
  }
  auto loc = builder.getUnknownLoc();
  if (source == result)
    return value;
  if (source.getWidth() > result.getWidth())
    return createOp<mlir::arith::TruncIOp>(builder, loc, result, value)
        .getResult();
  return from.isSigned()
             ? createOp<mlir::arith::ExtSIOp>(builder, loc, result, value)
                   .getResult()
             : createOp<mlir::arith::ExtUIOp>(builder, loc, result, value)
                   .getResult();
}
