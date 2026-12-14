#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/ControlFlow/IR/ControlFlowOps.h"
#include "tensorium/Support/Builders.h"

using tensorium::createOp;

mlir::LogicalResult MLIRGen::emitDiscardedExpr(const Expr &expr) {
  if (auto *cast = dynamic_cast<const CastExpr *>(&expr))
    if (cast->toType->isVoid())
      return emitDiscardedExpr(*cast->operand);
  if (auto *call = dynamic_cast<const CallExpr *>(&expr))
    return emitCall(*call);
  if (auto *binary = dynamic_cast<const BinaryExpr *>(&expr)) {
    if (binary->op == BinaryOp::COMMA) {
      if (mlir::failed(emitDiscardedExpr(*binary->lhs)))
        return mlir::failure();
      return emitDiscardedExpr(*binary->rhs);
    }
  }
  if (auto *conditional = dynamic_cast<const TernaryExpr *>(&expr))
    if (expr.type->isVoid())
      return emitConditional(*conditional);
  return mlir::success(static_cast<bool>(emitExpr(expr)));
}

mlir::Value MLIRGen::emitShortCircuit(const BinaryExpr &binary) {
  auto condition = emitCondition(*binary.lhs);
  if (!condition)
    return {};
  auto loc = builder.getUnknownLoc();
  const bool conjunction = binary.op == BinaryOp::AND;
  auto shortcut = createOp<mlir::arith::ConstantOp>(
      builder, loc,
      builder.getIntegerAttr(builder.getI1Type(), conjunction ? 0 : 1));
  auto insertion = builder.saveInsertionPoint();
  auto *region = builder.getInsertionBlock()->getParent();
  auto *rhsBlock = builder.createBlock(region);
  auto *merge = builder.createBlock(region);
  auto result = merge->addArgument(builder.getI1Type(), loc);
  builder.restoreInsertionPoint(insertion);
  if (conjunction)
    createOp<mlir::cf::CondBranchOp>(builder, loc, condition, rhsBlock,
                                     mlir::ValueRange{}, merge,
                                     mlir::ValueRange{shortcut.getResult()});
  else
    createOp<mlir::cf::CondBranchOp>(builder, loc, condition, merge,
                                     mlir::ValueRange{shortcut.getResult()},
                                     rhsBlock, mlir::ValueRange{});
  builder.setInsertionPointToStart(rhsBlock);
  auto rhs = emitCondition(*binary.rhs);
  if (!rhs)
    return {};
  createOp<mlir::cf::BranchOp>(builder, loc, merge, mlir::ValueRange{rhs});
  builder.setInsertionPointToStart(merge);
  return result;
}

mlir::LogicalResult MLIRGen::emitConditional(const TernaryExpr &expr,
                                             mlir::Value *result) {
  auto condition = emitCondition(*expr.cond);
  if (!condition)
    return mlir::failure();
  const bool isVoid = expr.type->isVoid();
  mlir::Type type;
  if (!isVoid) {
    type = lowerType(*expr.type, expr.loc);
    if (!type)
      return mlir::failure();
  }
  auto loc = builder.getUnknownLoc();
  auto insertion = builder.saveInsertionPoint();
  auto *region = builder.getInsertionBlock()->getParent();
  auto *thenBlock = builder.createBlock(region);
  auto *elseBlock = builder.createBlock(region);
  auto *merge = builder.createBlock(region);
  if (!isVoid)
    merge->addArgument(type, loc);
  builder.restoreInsertionPoint(insertion);
  createOp<mlir::cf::CondBranchOp>(builder, loc, condition, thenBlock,
                                   elseBlock);
  auto emitArm = [&](mlir::Block *block, const Expr &arm) {
    builder.setInsertionPointToStart(block);
    if (isVoid) {
      if (mlir::failed(emitDiscardedExpr(arm)))
        return mlir::failure();
      createOp<mlir::cf::BranchOp>(builder, loc, merge);
    } else {
      auto value = emitExpr(arm);
      if (!value)
        return mlir::failure();
      if (value.getType() != type) {
        diag.error(arm.loc,
                   "MLIR conditional arm type does not match the typed AST");
        return mlir::failure();
      }
      createOp<mlir::cf::BranchOp>(builder, loc, merge,
                                   mlir::ValueRange{value});
    }
    return mlir::success();
  };
  if (mlir::failed(emitArm(thenBlock, *expr.then)) ||
      mlir::failed(emitArm(elseBlock, *expr.els)))
    return mlir::failure();
  builder.setInsertionPointToStart(merge);
  if (result)
    *result = isVoid ? mlir::Value{} : merge->getArgument(0);
  return mlir::success();
}
