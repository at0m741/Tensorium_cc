#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/ControlFlow/IR/ControlFlowOps.h"
#include "mlir/Dialect/MemRef/IR/MemRef.h"
#include "tensorium/Support/Builders.h"
#include "llvm/ADT/SmallVector.h"

mlir::LogicalResult MLIRGen::emitBlock(const CompoundStmt &block,
                                       mlir::func::FuncOp function) {
  return emitItems(block.items, function);
}

mlir::LogicalResult MLIRGen::emitItems(const std::vector<Node *> &items,
                                       mlir::func::FuncOp function) {
  for (const Node *item : items) {
    auto *insertionBlock = builder.getInsertionBlock();
    bool terminated =
        !insertionBlock->empty() &&
        insertionBlock->back().hasTrait<mlir::OpTrait::IsTerminator>();
    if (terminated && pendingLabels.empty())
      break;
    if (auto *nested = dynamic_cast<const CompoundStmt *>(item)) {
      if (mlir::failed(emitBlock(*nested, function)))
        return mlir::failure();
      continue;
    }
    if (auto *destination = pendingLabels.lookup(item)) {
      pendingLabels.erase(item);
      if (!terminated && insertionBlock != destination)
        tensorium::createOp<mlir::cf::BranchOp>(
            builder, builder.getUnknownLoc(), destination);
      builder.setInsertionPointToStart(destination);
      auto *label = static_cast<const SwitchLabel *>(item);
      if (mlir::failed(emitItems({label->stmt}, function)))
        return mlir::failure();
      continue;
    }
    if (terminated) {
      // A later label may enter a nested if or loop, or bypass a declaration.
      builder.createBlock(&function.getBody());
      hasDetachedBlocks = true;
    }
    if (auto *var = dynamic_cast<const VarDecl *>(item)) {
      if (var->isGlobal || var->type->quals.isVolatile ||
          var->sc == StorageClass::STATIC || var->sc == StorageClass::EXTERN) {
        diag.error(var->loc, "MLIR generation currently supports only "
                             "automatic scalar local storage");
        return mlir::failure();
      }
      mlir::Type type = lowerType(*var->type, var->loc);
      if (!type)
        return mlir::failure();
      if (var->init && !storageAnalysis.needsStorage(var)) {
        mlir::Value value = emitExpr(*var->init);
        if (!value)
          return mlir::failure();

        if (value.getType() != type) {
          diag.error(var->loc,
                     "MLIR initializer type does not match the local variable");
          return mlir::failure();
        }

        values[var] = value;
        continue;
      }
      auto address = createObjectStorage(function, type, *var->type);
      storage[var] = address;
      if (var->init) {
        if (var->type->isArray()) {
          auto initialized = dynamic_cast<const InitListExpr *>(var->init)
                                 ? emitIntegerArrayInitializer(*var, address)
                                 : emitStringArrayInitializer(*var, address);
          if (mlir::failed(initialized))
            return mlir::failure();
          continue;
        }
        mlir::Value value = emitExpr(*var->init);
        if (!value)
          return mlir::failure();
        if (value.getType() != type) {
          diag.error(var->loc,
                     "MLIR initializer type does not match the local variable");
          return mlir::failure();
        }
        emitStore(value, address);
      }
    } else if (dynamic_cast<const RecordDecl *>(item) ||
               dynamic_cast<const EnumDecl *>(item) ||
               dynamic_cast<const TypedefDecl *>(item)) {
      continue;
    } else if (auto *stmt = dynamic_cast<const SwitchStmt *>(item)) {
      if (mlir::failed(emitSwitch(*stmt, function)))
        return mlir::failure();
    } else if (auto *stmt = dynamic_cast<const ExprStmt *>(item)) {
      if (!stmt->expr)
        continue;
      if (mlir::failed(emitDiscardedExpr(*stmt->expr)))
        return mlir::failure();
    } else if (auto *stmt = dynamic_cast<const IfStmt *>(item)) {
      if (mlir::failed(emitIf(*stmt, function)))
        return mlir::failure();
    } else if (auto *stmt = dynamic_cast<const WhileStmt *>(item)) {
      if (mlir::failed(emitWhile(*stmt, function)))
        return mlir::failure();
    } else if (auto *stmt = dynamic_cast<const ForStmt *>(item)) {
      if (mlir::failed(emitFor(*stmt, function)))
        return mlir::failure();
    } else if (auto *stmt = dynamic_cast<const BreakStmt *>(item)) {
      if (controlTargets.empty()) {
        diag.error(stmt->loc, "MLIR break outside loop or switch");
        return mlir::failure();
      }
      tensorium::createOp<mlir::cf::BranchOp>(
          builder, builder.getUnknownLoc(), controlTargets.back().breakTarget);
    } else if (auto *stmt = dynamic_cast<const ContinueStmt *>(item)) {
      if (controlTargets.empty() || !controlTargets.back().continueTarget) {
        diag.error(stmt->loc, "MLIR continue outside loop");
        return mlir::failure();
      }
      tensorium::createOp<mlir::cf::BranchOp>(
          builder, builder.getUnknownLoc(),
          controlTargets.back().continueTarget);
    } else if (auto *ret = dynamic_cast<const ReturnStmt *>(item)) {
      llvm::SmallVector<mlir::Value> operands;
      if (ret->value) {
        mlir::Value value = emitExpr(*ret->value);
        if (!value)
          return mlir::failure();
        operands.push_back(value);
      }
      if (operands.size() != function.getNumResults() ||
          (!operands.empty() &&
           operands.front().getType() != function.getResultTypes().front())) {
        diag.error(ret->loc,
                   "MLIR return types do not match the function signature");
        return mlir::failure();
      }
#if LLVM_VERSION_MAJOR >= 22
      mlir::func::ReturnOp::create(builder, builder.getUnknownLoc(), operands);
#else
      builder.create<mlir::func::ReturnOp>(builder.getUnknownLoc(), operands);
#endif
    } else {
      diag.error(item->loc,
                 "MLIR generation does not support this block item yet");
      return mlir::failure();
    }
  }
  return mlir::success();
}
