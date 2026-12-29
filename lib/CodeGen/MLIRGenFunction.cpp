#include "cc1/CodeGen/LocalStorageAnalysis.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/MemRef/IR/MemRef.h"
#include "mlir/IR/RegionGraphTraits.h"
#include "tensorium/Support/Builders.h"
#include "llvm/ADT/DepthFirstIterator.h"
#include "llvm/ADT/SmallVector.h"

mlir::LogicalResult MLIRGen::emitFunction(const FuncDecl &function) {
  const Decl *key = function.canonicalDecl ? function.canonicalDecl : &function;
  auto op = functions.lookup(key);
  mlir::OpBuilder::InsertionGuard guard(builder);
  mlir::Block *entry = op.addEntryBlock();
  builder.setInsertionPointToStart(entry);
  if (function.sc != StorageClass::STATIC &&
      static_cast<const FuncDecl *>(key)->sc != StorageClass::STATIC)
    op.setPublic();
  values.clear();
  storage.clear();
  controlTargets.clear();
  pendingLabels.clear();
  hasDetachedBlocks = false;
  if (function.params.size() != entry->getNumArguments()) {
    diag.error(function.loc, "MLIR parameter count mismatch");
    return mlir::failure();
  }
  storageAnalysis.analyze(function);
  for (unsigned i = 0; i < function.params.size(); ++i) {
    const auto *parameter = function.params[i];
    mlir::Value value = entry->getArgument(i);
    if (storageAnalysis.needsStorage(parameter)) {
      // All parameter storage must dominate every use, including addresses
      // first requested inside a branch or loop.
      auto address = createObjectStorage(op, value.getType(), *parameter->type);
      emitStore(value, address);
      storage[parameter] = address;
    } else {
      values[parameter] = value;
    }
  }
  if (mlir::failed(emitBlock(*function.body, op))) {
    values.clear();
    storage.clear();
    return mlir::failure();
  }
  auto *exitBlock = builder.getInsertionBlock();
  if (hasDetachedBlocks) {
    // A case can enter the middle of a statement. Only discard unreachable
    // prefixes after every label and back edge in the function is connected.
    llvm::df_iterator_default_set<mlir::Block *, 16> reachable;
    for (auto *block : llvm::depth_first_ext(entry, reachable))
      (void)block;
    bool fallsThrough = reachable.contains(exitBlock);
    builder.clearInsertionPoint();
    for (auto &block : llvm::make_early_inc_range(op.getBody())) {
      if (!reachable.contains(&block)) {
        block.dropAllDefinedValueUses();
        block.erase();
      }
    }
    if (!fallsThrough) {
      values.clear();
      storage.clear();
      return mlir::success();
    }
    builder.setInsertionPointToEnd(exitBlock);
  }

  if (exitBlock->empty() ||
      !exitBlock->back().hasTrait<mlir::OpTrait::IsTerminator>()) {
    llvm::SmallVector<mlir::Value> results;
    if (function.type->retType->isVoid()) {
    } else if (function.name == "main") {
#if LLVM_VERSION_MAJOR >= 22
      results.push_back(
          mlir::arith::ConstantIntOp::create(builder, builder.getUnknownLoc(),
                                             op.getResultTypes().front(), 0)
              .getResult());
#elif LLVM_VERSION_MAJOR == 21
      results.push_back(
          builder
              .create<mlir::arith::ConstantIntOp>(
                  builder.getUnknownLoc(), op.getResultTypes().front(), 0)
              .getResult());
#else
      results.push_back(
          builder
              .create<mlir::arith::ConstantIntOp>(builder.getUnknownLoc(), 0,
                                                  op.getResultTypes().front())
              .getResult());
#endif
    } else {
      diag.error(function.loc,
                 "MLIR generation requires a return in a non-void function");
      values.clear();
      storage.clear();
      return mlir::failure();
    }
#if LLVM_VERSION_MAJOR >= 22
    mlir::func::ReturnOp::create(builder, builder.getUnknownLoc(), results);
#else
    builder.create<mlir::func::ReturnOp>(builder.getUnknownLoc(), results);
#endif
  }
  values.clear();
  storage.clear();
  return mlir::success();
}

mlir::LogicalResult MLIRGen::emitCall(const CallExpr &call,
                                      mlir::Value *result) {
  const Expr *callee = call.callee;
  if (auto *cast = dynamic_cast<const ImplicitCastExpr *>(callee))
    if (cast->kind == ImplicitCastKind::FunctionToPointer)
      callee = cast->operand;
  auto *ref = dynamic_cast<const IdentExpr *>(callee);
  auto *decl = ref ? dynamic_cast<const FuncDecl *>(ref->decl) : nullptr;
  const Decl *key = decl && decl->canonicalDecl ? decl->canonicalDecl : decl;
  auto found = functions.find(key);
  auto external = externalFunctions.find(key);
  if (!decl ||
      (found == functions.end() && external == externalFunctions.end())) {
    diag.error(call.loc,
               "MLIR generation currently supports only direct function calls");
    return mlir::failure();
  }
  const bool externalCall = external != externalFunctions.end();
  const bool variadic = externalCall && external->second.getVariadic();
  auto signature = externalCall ? external->second.getFunctionType()
                                : found->second.getFunctionType();
  if (call.args.size() < signature.getNumInputs() ||
      (!variadic && call.args.size() != signature.getNumInputs())) {
    diag.error(
        call.loc,
        "MLIR call argument count does not match the function signature");
    return mlir::failure();
  }
  llvm::SmallVector<mlir::Value> args;
  for (size_t i = 0; i < call.args.size(); ++i) {
    // Sema has already applied the default argument promotions, including
    // float to double, to the arguments following the fixed parameters.
    const Type &type = *call.args[i]->type;
    if (variadic && i >= signature.getNumInputs() && !type.isIntegral() &&
        type.kind != Type::DOUBLE && !type.isPointer()) {
      diag.error(call.args[i]->loc,
                 "variadic arguments currently require "
                 "promoted integers, double or object pointers");
      return mlir::failure();
    }
    mlir::Value value = emitExpr(*call.args[i]);
    if (!value)
      return mlir::failure();
    if (i < signature.getNumInputs() &&
        value.getType() != signature.getInput(i)) {
      diag.error(
          call.args[i]->loc,
          "MLIR call argument type does not match the function signature");
      return mlir::failure();
    }
    args.push_back(value);
  }
  if (externalCall) {
    auto op = tensorium::createOp<tensorium::CallOp>(
        builder, builder.getUnknownLoc(), signature.getResults(),
        mlir::FlatSymbolRefAttr::get(builder.getContext(),
                                     external->second.getSymName()),
        args);
    if (result)
      *result = op.getNumResults() ? op.getResult(0) : mlir::Value{};
  } else {
    auto op = tensorium::createOp<mlir::func::CallOp>(
        builder, builder.getUnknownLoc(), found->second, args);
    if (result)
      *result = op.getNumResults() ? op.getResult(0) : mlir::Value{};
  }
  return mlir::success();
}

mlir::LogicalResult MLIRGen::declareFunction(const FuncDecl &function) {
  const Decl *key = function.canonicalDecl ? function.canonicalDecl : &function;
  const auto kind = function.type->retType->kind;
  // Small integer returns require additional native ABI extension attributes.
  const bool integerReturn =
      (kind >= Type::INT && kind <= Type::ULONGLONG) || kind == Type::ENUM;
  if (function.type->retType->isFloating() && function.name == "main") {
    diag.error(function.loc, "main cannot have a floating-point return type");
    return mlir::failure();
  }
  if (function.type->retType->isFloating() && function.type->variadic) {
    diag.error(function.loc, "variadic functions with floating-point results "
                             "are not supported yet");
    return mlir::failure();
  }
  if (!integerReturn && !function.type->retType->isFloating() &&
      !function.type->retType->isVoid() &&
      !function.type->retType->isPointer()) {
    diag.error(function.loc, "MLIR generation is not implemented "
                             "for this declaration yet");
    return mlir::failure();
  }
  if (function.type->variadic &&
      (function.body || function.sc == StorageClass::STATIC ||
       static_cast<const FuncDecl *>(key)->sc == StorageClass::STATIC)) {
    diag.error(function.loc, "MLIR generation currently supports only external "
                             "variadic declarations");
    return mlir::failure();
  }
  llvm::SmallVector<mlir::Type> params, results;
  for (const Type *param : function.type->params) {
    if (param->getRecordDecl()) {
      diag.error(function.loc,
                 "passing records by value requires ABI lowering");
      return mlir::failure();
    }
    if (param->quals.isVolatile) {
      diag.error(
          function.loc,
          "MLIR generation does not support volatile parameter storage yet");
      return mlir::failure();
    }
    mlir::Type type = lowerType(*param, function.loc);
    if (!type)
      return mlir::failure();
    if (function.type->variadic && !type.isInteger(32) && !type.isInteger(64) &&
        !mlir::isa<tensorium::PtrType>(type)) {
      diag.error(function.loc, "variadic fixed parameters currently require "
                               "full-width integers or object pointers");
      return mlir::failure();
    }
    params.push_back(type);
  }
  if (!function.type->retType->isVoid()) {
    mlir::Type type = lowerType(*function.type->retType, function.loc);
    if (!type)
      return mlir::failure();
    results.push_back(type);
  }
  auto signature = builder.getFunctionType(params, results);
  if (function.type->variadic) {
    auto op = tensorium::createOp<tensorium::ExternFuncOp>(
        builder, builder.getUnknownLoc(), builder.getStringAttr(function.name),
        mlir::TypeAttr::get(signature), builder.getUnitAttr());
    op.setVisibility(mlir::SymbolTable::Visibility::Private);
    externalFunctions[key] = op;
    return mlir::success();
  }
#if LLVM_VERSION_MAJOR >= 22
  auto op = mlir::func::FuncOp::create(builder, builder.getUnknownLoc(),
                                       function.name, signature);
#else
  auto op = builder.create<mlir::func::FuncOp>(builder.getUnknownLoc(),
                                               function.name, signature);
#endif
  op.setPrivate();
  functions[key] = op;
  return mlir::success();
}
