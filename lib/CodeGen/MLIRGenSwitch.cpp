#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/ControlFlow/IR/ControlFlowOps.h"
#include "tensorium/Support/Builders.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/SmallVector.h"

mlir::LogicalResult MLIRGen::emitSwitch(const SwitchStmt &stmt,
                                        mlir::func::FuncOp function) {
  auto flag = emitExpr(*stmt.cond);
  if (!flag)
    return mlir::failure();
  if (stmt.labels.empty())
    return mlir::success();

  auto loc = builder.getUnknownLoc();
  auto dispatch = builder.saveInsertionPoint();
  auto &region = function.getBody();
  auto *exit = builder.createBlock(&region);
  auto *fallback = exit;

  // cf.switch prints case bits as unsigned decimal, but its parser reads
  // signed values. Keep each printed value in the positive signed range.
  struct Cases {
    llvm::SmallVector<llvm::APInt> values;
    llvm::SmallVector<mlir::Block *> targets;
  } low, high;
  auto mask = llvm::APInt::getSignMask(flag.getType().getIntOrFloatBitWidth());
  mlir::Block *block = nullptr;
  const SwitchLabel *previous = nullptr;
  for (auto *label : stmt.labels) {
    // Consecutive labels share a block without an extra branch.
    if (!previous || previous->stmt != label)
      block = builder.createBlock(&region);
    previous = label;
    pendingLabels[label] = block;
    auto *item = dynamic_cast<const CaseStmt *>(label);
    if (!item) {
      fallback = block;
      continue;
    }
    llvm::APInt value(mask.getBitWidth(), item->convertedValue);
    auto &group = value.isNegative() ? high : low;
    group.values.push_back(value & ~mask);
    group.targets.push_back(block);
  }
  auto emitGroup = [&](mlir::Value key, const Cases &group, mlir::Block *miss) {
    llvm::SmallVector<mlir::ValueRange> operands(group.values.size());
    tensorium::createOp<mlir::cf::SwitchOp>(
        builder, loc, key, miss, mlir::ValueRange{},
        llvm::ArrayRef<llvm::APInt>(group.values),
        mlir::BlockRange(group.targets),
        llvm::ArrayRef<mlir::ValueRange>(operands));
  };

  builder.restoreInsertionPoint(dispatch);
  if (low.values.empty() && high.values.empty()) {
    tensorium::createOp<mlir::cf::BranchOp>(builder, loc, fallback);
  } else if (high.values.empty()) {
    emitGroup(flag, low, fallback);
  } else {
    if (!low.values.empty()) {
      auto *upper = builder.createBlock(&region);
      builder.restoreInsertionPoint(dispatch);
      emitGroup(flag, low, upper);
      builder.setInsertionPointToStart(upper);
    }
    // XOR maps high cases to low keys and unmatched low inputs to high
    // keys, so a failed low lookup can never falsely match a high case.
    auto bit = tensorium::createOp<mlir::arith::ConstantOp>(
        builder, loc, builder.getIntegerAttr(flag.getType(), mask));
    auto key = tensorium::createOp<mlir::arith::XOrIOp>(builder, loc, flag,
                                                        bit.getResult());
    emitGroup(key.getResult(), high, fallback);
  }

  // A switch changes the destination of break but inherits the nearest loop.
  auto *next =
      controlTargets.empty() ? nullptr : controlTargets.back().continueTarget;
  controlTargets.push_back({exit, next});
  auto result = emitItems({stmt.body}, function);
  controlTargets.pop_back();
  if (mlir::failed(result))
    return mlir::failure();

  auto *last = builder.getInsertionBlock();
  if (last->empty() || !last->back().hasTrait<mlir::OpTrait::IsTerminator>())
    tensorium::createOp<mlir::cf::BranchOp>(builder, loc, exit);
  if (exit->hasNoPredecessors())
    exit->erase();
  else
    builder.setInsertionPointToStart(exit);
  return mlir::success();
}
