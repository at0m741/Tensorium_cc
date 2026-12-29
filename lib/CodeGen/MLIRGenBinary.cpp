#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/IR/BuiltinTypes.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include "tensorium/Support/Builders.h"

mlir::Value MLIRGen::emitBinary(const BinaryExpr &binary) {
  using tensorium::createOp;
  auto loc = builder.getUnknownLoc();
  if ((binary.op == BinaryOp::ADD_ASSIGN ||
       binary.op == BinaryOp::SUB_ASSIGN) &&
      binary.lhs->type->isPointer()) {
    Address address = emitLValue(*binary.lhs);
    if (!address)
      return {};
    auto value = emitPointerOffset(emitLoad(address), *binary.rhs,
                                   binary.op == BinaryOp::SUB_ASSIGN);
    if (value)
      emitStore(value, address);
    return value;
  }
  if (binary.isComparison() || binary.op == BinaryOp::AND ||
      binary.op == BinaryOp::OR) {
    // Branches consume i1 directly. Only C value contexts need an int.
    auto value = binary.isComparison() ? emitComparison(binary)
                                       : emitShortCircuit(binary);
    return value ? createOp<mlir::arith::ExtUIOp>(
                       builder, loc, lowerType(*binary.type, binary.loc), value)
                       .getResult()
                 : mlir::Value{};
  }
  if (binary.op == BinaryOp::COMMA) {
    if (mlir::failed(emitDiscardedExpr(*binary.lhs)))
      return {};
    return emitExpr(*binary.rhs);
  }
  if (binary.op >= BinaryOp::ADD_ASSIGN &&
      binary.op <= BinaryOp::RSHIFT_ASSIGN) {
    if (!binary.computationType || !binary.computationType->isArithmetic() ||
        !binary.lhs->type->isArithmetic() ||
        !binary.rhs->type->isArithmetic()) {
      diag.error(binary.loc,
                 "compound assignment requires arithmetic operands");
      return {};
    }
    BinaryOp operation;
    switch (binary.op) {
    case BinaryOp::ADD_ASSIGN:
      operation = BinaryOp::ADD;
      break;
    case BinaryOp::SUB_ASSIGN:
      operation = BinaryOp::SUB;
      break;
    case BinaryOp::MUL_ASSIGN:
      operation = BinaryOp::MUL;
      break;
    case BinaryOp::DIV_ASSIGN:
      operation = BinaryOp::DIV;
      break;
    case BinaryOp::MOD_ASSIGN:
      operation = BinaryOp::MOD;
      break;
    case BinaryOp::AND_ASSIGN:
      operation = BinaryOp::BITAND;
      break;
    case BinaryOp::OR_ASSIGN:
      operation = BinaryOp::BITOR;
      break;
    case BinaryOp::XOR_ASSIGN:
      operation = BinaryOp::BITXOR;
      break;
    case BinaryOp::LSHIFT_ASSIGN:
      operation = BinaryOp::LSHIFT;
      break;
    case BinaryOp::RSHIFT_ASSIGN:
      operation = BinaryOp::RSHIFT;
      break;
    default:
      return {};
    }
    // Evaluate the lvalue once, including any calls or pointer increments.
    Address address = emitLValue(*binary.lhs);
    if (!address)
      return {};
    // Sema already converted the rhs. The lhs retains its original lvalue type.
    const Type &computation = *binary.computationType;
    auto lhs = emitArithmeticConversion(emitLoad(address), *binary.lhs->type,
                                        computation, binary.loc);
    if (!lhs)
      return {};
    auto rhs = emitExpr(*binary.rhs);
    if (!rhs)
      return {};
    auto result =
        emitArithmeticBinary(operation, lhs, rhs, computation, binary.loc);
    if (!result)
      return {};
    result = emitArithmeticConversion(result, computation, *binary.lhs->type,
                                      binary.loc);
    if (result)
      emitStore(result, address);
    return result;
  }
  if ((binary.op == BinaryOp::ADD || binary.op == BinaryOp::SUB) &&
      binary.type->isPointer()) {
    const Expr *pointer = binary.lhs;
    const Expr *index = binary.rhs;
    if (!pointer->type->isPointer())
      std::swap(pointer, index);
    auto base = emitExpr(*pointer);
    return base ? emitPointerOffset(base, *index, binary.op == BinaryOp::SUB)
                : mlir::Value{};
  }
  if (binary.op == BinaryOp::SUB && binary.lhs->type->isPointer() &&
      binary.rhs->type->isPointer()) {
    auto lhs = emitExpr(*binary.lhs);
    auto rhs = emitExpr(*binary.rhs);
    if (!lhs || !rhs)
      return {};
    return createOp<tensorium::PtrDiffOp>(
               builder, loc, lowerType(*binary.type, binary.loc), lhs, rhs)
        .getResult();
  }
  if (binary.op == BinaryOp::ASSIGN) {
    Address address = emitLValue(*binary.lhs);
    if (!address)
      return {};

    mlir::Value value = emitExpr(*binary.rhs);
    if (!value)
      return {};

    if (value.getType() != address.elementType) {
      diag.error(binary.loc, "MLIR assignment types do not match the AST");
      return {};
    }

    emitStore(value, address);
    return value;
  }
  if (!binary.type || !binary.type->isArithmetic()) {
    diag.error(binary.loc, "expected an arithmetic result type");
    return {};
  }
  auto lhs = emitExpr(*binary.lhs);
  if (!lhs)
    return {};
  auto rhs = emitExpr(*binary.rhs);
  if (!rhs)
    return {};
  return emitArithmeticBinary(binary.op, lhs, rhs, *binary.type, binary.loc);
}

mlir::Value MLIRGen::emitComparison(const BinaryExpr &binary) {
  using tensorium::createOp;
  using Int = mlir::arith::CmpIPredicate;
  using Float = mlir::arith::CmpFPredicate;
  using Ptr = tensorium::PtrPredicate;
  if (!binary.lhs || !binary.rhs || !binary.lhs->type || !binary.rhs->type ||
      !binary.type || binary.type->kind != Type::INT) {
    diag.error(binary.loc, "invalid typed comparison");
    return {};
  }

  auto lhs = emitExpr(*binary.lhs);
  if (!lhs)
    return {};
  auto rhs = emitExpr(*binary.rhs);
  if (!rhs)
    return {};
  if (lhs.getType() != rhs.getType()) {
    diag.error(binary.loc, "MLIR comparison operand types do not match");
    return {};
  }

  // Sema has already converted both operands to their common C type.
  const Type &type = *binary.lhs->type;
  auto loc = builder.getUnknownLoc();
  auto compare = [&](Int integer, Float floating, Ptr pointer) -> mlir::Value {
    if (type.isIntegral() && mlir::isa<mlir::IntegerType>(lhs.getType()))
      return createOp<mlir::arith::CmpIOp>(builder, loc, integer, lhs, rhs)
          .getResult();
    if (type.isFloating() && mlir::isa<mlir::FloatType>(lhs.getType()))
      return createOp<mlir::arith::CmpFOp>(builder, loc, floating, lhs, rhs)
          .getResult();
    if (type.isPointer() && mlir::isa<tensorium::PtrType>(lhs.getType()))
      return createOp<tensorium::PtrCmpOp>(builder, loc, builder.getI1Type(),
                                           pointer, lhs, rhs)
          .getResult();
    diag.error(binary.loc,
               "MLIR comparison operands do not match the typed AST");
    return {};
  };

  // Of the six C comparisons, only != is true for unordered operands.
  switch (binary.op) {
  case BinaryOp::EQ:
    return compare(Int::eq, Float::OEQ, Ptr::eq);
  case BinaryOp::NEQ:
    return compare(Int::ne, Float::UNE, Ptr::ne);
  case BinaryOp::LT:
    return compare(type.isSigned() ? Int::slt : Int::ult, Float::OLT, Ptr::ult);
  case BinaryOp::GT:
    return compare(type.isSigned() ? Int::sgt : Int::ugt, Float::OGT, Ptr::ugt);
  case BinaryOp::LEQ:
    return compare(type.isSigned() ? Int::sle : Int::ule, Float::OLE, Ptr::ule);
  case BinaryOp::GEQ:
    return compare(type.isSigned() ? Int::sge : Int::uge, Float::OGE, Ptr::uge);
  default:
    diag.error(binary.loc, "expected a comparison operator");
    return {};
  }
}

mlir::Value MLIRGen::emitArithmeticBinary(BinaryOp op, mlir::Value lhs,
                                          mlir::Value rhs, const Type &type,
                                          SourceLoc sourceLoc) {
  if (type.isIntegral())
    return emitIntegerBinary(op, lhs, rhs, type, sourceLoc);

  using tensorium::createOp;
  auto resultType = lowerType(type, sourceLoc);
  if (!resultType)
    return {};
  if (!mlir::isa<mlir::FloatType>(resultType) || lhs.getType() != resultType ||
      rhs.getType() != resultType) {
    diag.error(sourceLoc, "MLIR floating operands do not match the typed AST");
    return {};
  }
  auto loc = builder.getUnknownLoc();
  switch (op) {
  case BinaryOp::ADD:
    return createOp<mlir::arith::AddFOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::SUB:
    return createOp<mlir::arith::SubFOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::MUL:
    return createOp<mlir::arith::MulFOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::DIV:
    return createOp<mlir::arith::DivFOp>(builder, loc, lhs, rhs).getResult();
  default:
    diag.error(sourceLoc, "invalid floating-point binary operator");
    return {};
  }
}

mlir::Value MLIRGen::emitIntegerBinary(BinaryOp op, mlir::Value lhs,
                                       mlir::Value rhs, const Type &type,
                                       SourceLoc sourceLoc) {
  using tensorium::createOp;
  auto loc = builder.getUnknownLoc();
  auto resultType = lowerType(type, sourceLoc);
  if (!lhs || !rhs || !resultType || lhs.getType() != resultType ||
      !mlir::isa<mlir::IntegerType>(lhs.getType()) ||
      !mlir::isa<mlir::IntegerType>(rhs.getType())) {
    diag.error(sourceLoc, "MLIR integer operands do not match the typed AST");
    return {};
  }
  if (op == BinaryOp::LSHIFT || op == BinaryOp::RSHIFT) {
    // C promotes the shift count independently. Valid counts fit in the lhs
    // width; normalize only at the MLIR boundary, where types must match.
    unsigned from = mlir::cast<mlir::IntegerType>(rhs.getType()).getWidth();
    unsigned to = mlir::cast<mlir::IntegerType>(lhs.getType()).getWidth();
    if (from < to)
      rhs = createOp<mlir::arith::ExtUIOp>(builder, loc, resultType, rhs)
                .getResult();
    else if (from > to)
      rhs = createOp<mlir::arith::TruncIOp>(builder, loc, resultType, rhs)
                .getResult();
  }
  if (lhs.getType() != rhs.getType()) {
    diag.error(sourceLoc, "MLIR integer operand types do not match");
    return {};
  }
  switch (op) {
  case BinaryOp::ADD:
    return createOp<mlir::arith::AddIOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::SUB:
    return createOp<mlir::arith::SubIOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::MUL:
    return createOp<mlir::arith::MulIOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::DIV:
    return type.isSigned()
               ? createOp<mlir::arith::DivSIOp>(builder, loc, lhs, rhs)
                     .getResult()
               : createOp<mlir::arith::DivUIOp>(builder, loc, lhs, rhs)
                     .getResult();
  case BinaryOp::MOD:
    return type.isSigned()
               ? createOp<mlir::arith::RemSIOp>(builder, loc, lhs, rhs)
                     .getResult()
               : createOp<mlir::arith::RemUIOp>(builder, loc, lhs, rhs)
                     .getResult();
  case BinaryOp::BITAND:
    return createOp<mlir::arith::AndIOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::BITOR:
    return createOp<mlir::arith::OrIOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::BITXOR:
    return createOp<mlir::arith::XOrIOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::LSHIFT:
    return createOp<mlir::arith::ShLIOp>(builder, loc, lhs, rhs).getResult();
  case BinaryOp::RSHIFT:
    return type.isSigned()
               ? createOp<mlir::arith::ShRSIOp>(builder, loc, lhs, rhs)
                     .getResult()
               : createOp<mlir::arith::ShRUIOp>(builder, loc, lhs, rhs)
                     .getResult();
  default:
    diag.error(sourceLoc,
               "MLIR generation does not support this binary operator yet");
    return {};
  }
}
