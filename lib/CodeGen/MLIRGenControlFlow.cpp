#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/ControlFlow/IR/ControlFlowOps.h"
#include <mlir/Support/LLVM.h>

mlir::Value MLIRGen::emitCondition(const Expr &expr) {
  if (auto *binary = dynamic_cast<const BinaryExpr *>(&expr)) {
    if (binary->isComparison())
      return emitComparison(*binary);
    if (binary->op == BinaryOp::AND || binary->op == BinaryOp::OR)
      return emitShortCircuit(*binary);
  }
  return emitScalarToBool(emitExpr(expr), expr.loc);
}

mlir::LogicalResult MLIRGen::emitIf(const IfStmt &stmt,
                                    mlir::func::FuncOp function) {
  auto loc = builder.getUnknownLoc();

  mlir::Value condition = emitCondition(*stmt.cond);
  if (!condition)
    return mlir::failure();

  auto parentPoint = builder.saveInsertionPoint();

  auto *thenBlock = builder.createBlock(&function.getBody());
  auto *elseBlock =
      stmt.els ? builder.createBlock(&function.getBody()) : nullptr;
  auto *mergeBlock = builder.createBlock(&function.getBody());

  builder.restoreInsertionPoint(parentPoint);

#if LLVM_VERSION_MAJOR >= 22
  mlir::cf::CondBranchOp::create(builder, loc, condition, thenBlock,
                                 elseBlock ? elseBlock : mergeBlock);
#else
  builder.create<mlir::cf::CondBranchOp>(loc, condition, thenBlock,
                                         elseBlock ? elseBlock : mergeBlock);
#endif

  auto emitBranch = [&](Stmt *branch) -> mlir::LogicalResult {
    CompoundStmt wrapper;
    wrapper.items.push_back(branch);
    return emitBlock(wrapper, function);
  };

  auto terminated = [&]() {
    auto *block = builder.getInsertionBlock();
    return !block->empty() &&
           block->back().hasTrait<mlir::OpTrait::IsTerminator>();
  };

  builder.setInsertionPointToStart(thenBlock);
  if (mlir::failed(emitBranch(stmt.then)))
    return mlir::failure();

  bool thenContinues = !terminated();
  if (thenContinues)
#if LLVM_VERSION_MAJOR >= 22
    mlir::cf::BranchOp::create(builder, loc, mergeBlock);
#else
    builder.create<mlir::cf::BranchOp>(loc, mergeBlock);
#endif

  bool elseContinues = true;
  if (elseBlock) {
    builder.setInsertionPointToStart(elseBlock);

    if (mlir::failed(emitBranch(stmt.els)))
      return mlir::failure();

    elseContinues = !terminated();
    if (elseContinues)
#if LLVM_VERSION_MAJOR >= 22
      mlir::cf::BranchOp::create(builder, loc, mergeBlock);
#else
      builder.create<mlir::cf::BranchOp>(loc, mergeBlock);
#endif
  }

  if (!thenContinues && !elseContinues) {
    mergeBlock->erase();
    return mlir::success();
  }

  builder.setInsertionPointToStart(mergeBlock);
  return mlir::success();
}

mlir::LogicalResult MLIRGen::emitWhile(const WhileStmt &stmt,
                                       mlir::func::FuncOp function) {
  auto loc = builder.getUnknownLoc();

  auto parentPoint = builder.saveInsertionPoint();

  auto *conditionBlock = builder.createBlock(&function.getBody());
  auto *bodyBlock = builder.createBlock(&function.getBody());
  auto *exitBlock = builder.createBlock(&function.getBody());

  builder.restoreInsertionPoint(parentPoint);
#if LLVM_VERSION_MAJOR >= 22
  mlir::cf::BranchOp::create(builder, loc, conditionBlock);
#else
  builder.create<mlir::cf::BranchOp>(loc, conditionBlock);
#endif

  builder.setInsertionPointToStart(conditionBlock);
  mlir::Value condition = emitCondition(*stmt.cond);
  if (!condition)
    return mlir::failure();

#if LLVM_VERSION_MAJOR >= 22
  mlir::cf::CondBranchOp::create(builder, loc, condition, bodyBlock, exitBlock);
#else
  builder.create<mlir::cf::CondBranchOp>(loc, condition, bodyBlock, exitBlock);
#endif

  builder.setInsertionPointToStart(bodyBlock);
  controlTargets.push_back({exitBlock, conditionBlock});
  CompoundStmt wrapper;
  wrapper.items.push_back(stmt.body);
  mlir::LogicalResult result = emitBlock(wrapper, function);

  controlTargets.pop_back();

  if (mlir::failed(result))
    return mlir::failure();
  auto *currentBlock = builder.getInsertionBlock();
  if (currentBlock->empty() ||
      !currentBlock->back().hasTrait<mlir::OpTrait::IsTerminator>()) {
#if LLVM_VERSION_MAJOR >= 22
    mlir::cf::BranchOp::create(builder, loc, conditionBlock);
#else
    builder.create<mlir::cf::BranchOp>(loc, conditionBlock);
#endif
  }

  builder.setInsertionPointToStart(exitBlock);
  return mlir::success();
}

mlir::LogicalResult MLIRGen::emitCFGFor(const ForStmt &stmt,
                                        mlir::func::FuncOp function) {
  auto loc = builder.getUnknownLoc();

  if (mlir::failed(emitItems(stmt.init, function)))
    return mlir::failure();
  auto parentPoint = builder.saveInsertionPoint();

  auto *conditionBlock = builder.createBlock(&function.getBody());
  auto *bodyBlock = builder.createBlock(&function.getBody());
  auto *incrementBlock = builder.createBlock(&function.getBody());
  auto *exitBlock = builder.createBlock(&function.getBody());

  auto branchTo = [&](mlir::Block *destination) {
#if LLVM_VERSION_MAJOR >= 22
    mlir::cf::BranchOp::create(builder, loc, destination);
#else
    builder.create<mlir::cf::BranchOp>(loc, destination);
#endif
  };

  builder.restoreInsertionPoint(parentPoint);
  branchTo(conditionBlock);

  builder.setInsertionPointToStart(conditionBlock);
  if (stmt.cond) {
    mlir::Value condition = emitCondition(*stmt.cond);
    if (!condition)
      return mlir::failure();

#if LLVM_VERSION_MAJOR >= 22
    mlir::cf::CondBranchOp::create(builder, loc, condition, bodyBlock,
                                   exitBlock);
#else
    builder.create<mlir::cf::CondBranchOp>(loc, condition, bodyBlock,
                                           exitBlock);
#endif
  } else {
    branchTo(bodyBlock);
  }

  builder.setInsertionPointToStart(bodyBlock);
  controlTargets.push_back({exitBlock, incrementBlock});

  CompoundStmt body;
  body.items.push_back(stmt.body);
  mlir::LogicalResult result = emitBlock(body, function);

  controlTargets.pop_back();
  if (mlir::failed(result))
    return mlir::failure();

  auto *currentBlock = builder.getInsertionBlock();
  if (currentBlock->empty() ||
      !currentBlock->back().hasTrait<mlir::OpTrait::IsTerminator>())
    branchTo(incrementBlock);

  builder.setInsertionPointToStart(incrementBlock);

  if (stmt.incr) {
    ExprStmt increment;
    increment.expr = stmt.incr;
    increment.loc = stmt.incr->loc;

    CompoundStmt incrementBody;
    incrementBody.items.push_back(&increment);
    if (mlir::failed(emitBlock(incrementBody, function)))
      return mlir::failure();
  }

  branchTo(conditionBlock);

  builder.setInsertionPointToStart(exitBlock);
  return mlir::success();
}
