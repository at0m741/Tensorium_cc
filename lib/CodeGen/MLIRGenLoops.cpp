#include "cc1/CodeGen/LoopAnalysis.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/SCF/IR/SCF.h"
#include "tensorium/Support/Builders.h"
namespace {

bool canEmitInOneBlock(const Node *node) {
  if (auto *block = dynamic_cast<const CompoundStmt *>(node)) {
    for (auto *item : block->items)
      if (!canEmitInOneBlock(item))
        return false;

    return true;
  }

  if (auto *stmt = dynamic_cast<const ExprStmt *>(node))
    return !stmt->expr || canEmitInOneBlock(stmt->expr);

  if (auto *cast = dynamic_cast<const ImplicitCastExpr *>(node))
    return canEmitInOneBlock(cast->operand);

  if (auto *cast = dynamic_cast<const CastExpr *>(node))
    return canEmitInOneBlock(cast->operand);

  if (auto *unary = dynamic_cast<const UnaryExpr *>(node))
    return canEmitInOneBlock(unary->operand);

  if (auto *index = dynamic_cast<const IndexExpr *>(node))
    return canEmitInOneBlock(index->base) && canEmitInOneBlock(index->index);

  if (auto *binary = dynamic_cast<const BinaryExpr *>(node))
    return binary->op != BinaryOp::AND && binary->op != BinaryOp::OR &&
           canEmitInOneBlock(binary->lhs) && canEmitInOneBlock(binary->rhs);

  return dynamic_cast<const IdentExpr *>(node) ||
         dynamic_cast<const IntLitExpr *>(node) ||
         dynamic_cast<const CharLitExpr *>(node) ||
         dynamic_cast<const SizeofExpr *>(node);
}

} // namespace

mlir::LogicalResult MLIRGen::emitFor(const ForStmt &stmt,
                                     mlir::func::FuncOp function) {

  auto loop = analyzeForLoop(stmt, target, storageAnalysis);

  if (loop && loop->induction.type->isSigned() && canEmitInOneBlock(stmt.body))
    return emitStructuredFor(*loop, function);

  return emitCFGFor(stmt, function);
}

mlir::LogicalResult MLIRGen::emitStructuredFor(const CanonicalLoop &loop,
                                               mlir::func::FuncOp function) {

  using tensorium::createOp;

  auto loc = builder.getUnknownLoc();

  auto lower = emitExpr(loop.lowerBound);
  if (!lower)
    return mlir::failure();

  auto upper = emitExpr(loop.upperBound);
  if (!upper)
    return mlir::failure();

  auto step = createOp<mlir::arith::ConstantOp>(
      builder, loc, builder.getIntegerAttr(lower.getType(), loop.step));

  auto result = mlir::failure();

  createOp<mlir::scf::ForOp>(builder, loc, lower, upper, step.getResult(),
                             mlir::ValueRange{},
                             [&](mlir::OpBuilder &b, mlir::Location bodyLoc,
                                 mlir::Value iv, mlir::ValueRange) {
                               values[&loop.induction] = iv;

                               result = emitItems({loop.stmt.body}, function);

                               values.erase(&loop.induction);

                               createOp<mlir::scf::YieldOp>(b, bodyLoc);
                             });

  return result;
}
