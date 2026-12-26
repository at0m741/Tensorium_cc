#include "cc1/AST/AST.hpp"
#include "cc1/AST/ConstantExpr.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumTypes.h"
#include "tensorium/Support/Builders.h"
#include "llvm/ADT/SmallVector.h"

mlir::Value MLIRGen::emitPointerConversion(const Expr &operand, const Type &to,
                                           SourceLoc loc, bool explicitCast) {
  auto value = emitExpr(operand);
  if (!value)
    return {};
  auto destination = lowerType(to, loc);
  if (!destination)
    return {};
  auto from = mlir::dyn_cast<tensorium::PtrType>(value.getType());
  auto targetType = mlir::dyn_cast<tensorium::PtrType>(destination);
  if (!from || !targetType) {
    diag.error(loc, "MLIR pointer conversion requires object pointers");
    return {};
  }
  // C qualifiers and integer signedness do not change the MLIR type.
  if (from == targetType)
    return value;
  bool reinterpret =
      explicitCast && !mlir::isa<tensorium::VoidType>(from.getPointeeType()) &&
      !mlir::isa<tensorium::VoidType>(targetType.getPointeeType());
  return tensorium::createOp<tensorium::PtrCastOp>(
             builder, builder.getUnknownLoc(), destination, value, reinterpret)
      .getResult();
}

mlir::Value MLIRGen::emitExpr(const Expr &expr) {
  using tensorium::createOp;
  if (auto *list = dynamic_cast<const InitListExpr *>(&expr)) {
    if (!expr.type->isArray() && list->elements.size() == 1)
      return emitExpr(*list->elements.front());
    diag.error(expr.loc, "initializer list cannot be used as an expression");
    return {};
  }
  if (expr.type && expr.type->isArray() && expr.isLval) {
    Address address = emitLValue(expr);
    return address ? address.base : mlir::Value{};
  }
  if (dynamic_cast<const SizeofExpr *>(&expr)) {
    auto type = lowerType(*expr.type, expr.loc);
    auto bytes = evaluateIntegerConstant(expr, target).value;
    if (!type || !bytes) {
      diag.error(expr.loc,
                 "MLIR sizeof requires a supported complete object type");
      return {};
    }
    return createOp<mlir::arith::ConstantOp>(
               builder, builder.getUnknownLoc(),
               builder.getIntegerAttr(type, bytes->bits))
        .getResult();
  }
  if (dynamic_cast<const IndexExpr *>(&expr) ||
      dynamic_cast<const MemberExpr *>(&expr)) {
    Address address = emitLValue(expr);
    return address ? emitLoad(address) : mlir::Value{};
  }
  if (auto *literal = dynamic_cast<const CharLitExpr *>(&expr)) {
    auto type = lowerType(*literal->type, literal->loc);
    return type ? createOp<mlir::arith::ConstantOp>(
                      builder, builder.getUnknownLoc(),
                      builder.getIntegerAttr(type, literal->value()))
                      .getResult()
                : mlir::Value{};
  }
  if (auto *literal = dynamic_cast<const FloatLitExpr *>(&expr))
    return emitFloatingLiteral(*literal);
  if (auto *literal = dynamic_cast<const IntLitExpr *>(&expr)) {
    if (literal->type && literal->type->isIntegral()) {
      mlir::Type type = lowerType(*literal->type, literal->loc);
      if (!type)
        return {};

      auto intType = mlir::dyn_cast<mlir::IntegerType>(type);
      if (!intType) {
        diag.error(literal->loc,
                   "integer literal lowered to a non-integer MLIR type");
        return {};
      }

#if LLVM_VERSION_MAJOR >= 22
      return mlir::arith::ConstantIntOp::create(
                 builder, builder.getUnknownLoc(),
                 static_cast<int64_t>(literal->val), intType.getWidth())
          .getResult();
#else
      return builder
          .create<mlir::arith::ConstantIntOp>(
              builder.getUnknownLoc(), static_cast<int64_t>(literal->val),
              intType.getWidth())
          .getResult();
#endif
    }
  }

  if (auto *ref = dynamic_cast<const IdentExpr *>(&expr)) {
    const Decl *key = ref->decl && ref->decl->canonicalDecl
                          ? ref->decl->canonicalDecl
                          : ref->decl;
    if (auto *item = dynamic_cast<const EnumConstantDecl *>(key)) {
      auto type = builder.getIntegerType(target.sizeofInt * 8);
      return createOp<mlir::arith::ConstantOp>(
                 builder, builder.getUnknownLoc(),
                 builder.getIntegerAttr(type, item->value))
          .getResult();
    }
    if (globals.count(key)) {
      auto address = emitLValue(expr);
      return address ? emitLoad(address) : mlir::Value{};
    }
    auto slot = storage.find(ref->decl);
    if (slot != storage.end())
      return emitLoad(slot->second);
    auto it = values.find(ref->decl);
    if (it == values.end()) {
      diag.error(ref->loc, "unresolved declaration in MLIR generation");
      return {};
    }
    return it->second;
  }

  if (auto *unary = dynamic_cast<const UnaryExpr *>(&expr)) {
    if (unary->op == UnaryOp::PRE_INC || unary->op == UnaryOp::PRE_DEC ||
        unary->op == UnaryOp::POST_INC || unary->op == UnaryOp::POST_DEC)
      return emitUpdate(*unary);
    if (unary->op == UnaryOp::BITNOT && expr.type->isIntegral()) {
      auto value = emitExpr(*unary->operand);
      if (!value)
        return {};
      auto ones = createOp<mlir::arith::ConstantOp>(
          builder, builder.getUnknownLoc(),
          builder.getIntegerAttr(value.getType(), -1));
      return createOp<mlir::arith::XOrIOp>(builder, builder.getUnknownLoc(),
                                           value, ones.getResult())
          .getResult();
    }
    if (unary->op == UnaryOp::NOT) {
      auto condition = emitCondition(*unary->operand);
      if (!condition)
        return {};
      auto loc = builder.getUnknownLoc();
      auto zero = createOp<mlir::arith::ConstantOp>(
          builder, loc, builder.getIntegerAttr(builder.getI1Type(), 0));
      auto inverted = createOp<mlir::arith::CmpIOp>(
          builder, loc, mlir::arith::CmpIPredicate::eq, condition,
          zero.getResult());
      return createOp<mlir::arith::ExtUIOp>(builder, loc,
                                            lowerType(*expr.type, expr.loc),
                                            inverted.getResult())
          .getResult();
    }
    if ((unary->op == UnaryOp::NEG || unary->op == UnaryOp::POS) &&
        expr.type->isArithmetic()) {
      auto value = emitExpr(*unary->operand);
      if (!value || unary->op == UnaryOp::POS)
        return value;
      auto loc = builder.getUnknownLoc();
      if (expr.type->isFloating())
        return createOp<mlir::arith::NegFOp>(builder, loc, value).getResult();
      auto zero = createOp<mlir::arith::ConstantOp>(
          builder, loc, builder.getIntegerAttr(value.getType(), 0));
      return createOp<mlir::arith::SubIOp>(builder, loc, zero.getResult(),
                                           value)
          .getResult();
    }
    if (unary->op == UnaryOp::ADDR) {
      Address address = emitLValue(*unary->operand);
      return address ? address.base : mlir::Value{};
    }

    if (unary->op == UnaryOp::DEREF) {
      Address address = emitLValue(expr);
      return address ? emitLoad(address) : mlir::Value{};
    }
  }

  if (auto *cast = dynamic_cast<const CastExpr *>(&expr)) {
    if (cast->type->isPointer() && cast->operand->type->isPointer())
      return emitPointerConversion(*cast->operand, *cast->type, cast->loc,
                                   true);
    if (cast->type->isPointer() || cast->operand->type->isPointer()) {
      diag.error(cast->loc, "MLIR generation does not support non-null "
                            "integer/pointer casts yet");
      return {};
    }
  }
  if (auto *cast = dynamic_cast<const ImplicitCastExpr *>(&expr)) {
    if (!cast->operand || !cast->operand->type || !cast->type) {
      diag.error(cast->loc, "untyped implicit conversion in MLIR generation");
      return {};
    }
    if (cast->kind == ImplicitCastKind::LValueToRValue)
      return emitExpr(*cast->operand);

    if (cast->kind == ImplicitCastKind::ArrayToPointer) {
      Address array = emitLValue(*cast->operand);
      auto type = lowerType(*cast->type, cast->loc);
      if (!array || !type)
        return {};
      return createOp<tensorium::ArrayDecayOp>(builder, builder.getUnknownLoc(),
                                               type, array.base)
          .getResult();
    }
    if (cast->kind == ImplicitCastKind::NullToPointer) {
      auto type = lowerType(*cast->type, cast->loc);
      return type ? createOp<tensorium::NullOp>(builder,
                                                builder.getUnknownLoc(), type)
                        .getResult()
                  : mlir::Value{};
    }

    if (cast->kind == ImplicitCastKind::Pointer)
      return emitPointerConversion(*cast->operand, *cast->type, cast->loc, false);
    if ((cast->kind == ImplicitCastKind::Arithmetic ||
         cast->kind == ImplicitCastKind::DefaultArgumentPromotion) &&
        cast->operand->type->isArithmetic() && cast->type->isArithmetic()) {
      return emitArithmeticConversion(emitExpr(*cast->operand),
                                      *cast->operand->type, *cast->type,
                                      cast->loc);
    }
    diag.error(cast->loc,
               "MLIR generation does not support this implicit conversion yet");
    return {};
  }

  if (auto *call = dynamic_cast<const CallExpr *>(&expr)) {
    mlir::Value result;
    if (mlir::failed(emitCall(*call, &result)))
      return {};
    return result;
  }

  if (auto *conditional = dynamic_cast<const TernaryExpr *>(&expr)) {
    mlir::Value result;
    return mlir::succeeded(emitConditional(*conditional, &result))
               ? result
               : mlir::Value{};
  }

  if (auto *binary = dynamic_cast<const BinaryExpr *>(&expr))
    return emitBinary(*binary);

  diag.error(expr.loc, "MLIR generation does not support this expression yet");
  return {};
}
