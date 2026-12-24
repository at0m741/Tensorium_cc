#include "cc1/CodeGen/LoopAnalysis.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/SCF/IR/SCF.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumAttrs.h"
#include "tensorium/Support/Builders.h"
#include <mlir/Support/LLVM.h>

namespace {

void attachLoopAttributes(mlir::scf::ForOp op, const ForStmt &stmt) {
  auto *ctx = op.getContext();

  for (const auto &pragma : stmt.pragmas) {
    switch (pragma.kind) {
    case LoopPragmaKind::Analyze:
      op->setAttr(tensorium::kAnalyzeAttrName, mlir::UnitAttr::get(ctx));
      break;

    case LoopPragmaKind::Preserve:
      op->setAttr(tensorium::kPreserveAttrName, mlir::UnitAttr::get(ctx));
      break;

    case LoopPragmaKind::Vectorize:
      op->setAttr(tensorium::kVectorizeAttrName,
                  tensorium::VectorizeAttr::get(ctx, pragma.resolvedWidth));
      break;
    }
  }
}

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

  auto op = createOp<mlir::scf::ForOp>(
      builder, loc, lower, upper, step.getResult(), mlir::ValueRange{},
      [&](mlir::OpBuilder &b, mlir::Location bodyLoc, mlir::Value iv,
          mlir::ValueRange) {
        values[&loop.induction] = iv;

        result = emitItems({loop.stmt.body}, function);

        values.erase(&loop.induction);

        createOp<mlir::scf::YieldOp>(b, bodyLoc);
      });
  if (mlir::succeeded(result))
    attachLoopAttributes(op, loop.stmt);
  return result;
}
