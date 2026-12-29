#pragma once

#include "cc1/AST/AST.hpp"
#include "cc1/AST/Type.hpp"
#include "cc1/Basic/Diagnostic.hpp"
#include "cc1/Basic/TargetInfo.hpp"
#include "cc1/CodeGen/Address.hpp"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OwningOpRef.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"

#include "cc1/CodeGen/LocalStorageAnalysis.hpp"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/Config/llvm-config.h"
#include <mlir/IR/Value.h>
#include <optional>
#include <vector>

struct CanonicalLoop;
class MLIRGen {
public:
  MLIRGen(mlir::MLIRContext &context, DiagnosticEngine &diag,
          const TargetInfo &target);

  mlir::OwningOpRef<mlir::ModuleOp> generate(const TranslationUnit &unit);

private:
  mlir::OpBuilder builder;
  DiagnosticEngine &diag;
  const TargetInfo &target;

  struct ControlTargets {
    mlir::Block *breakTarget;
    mlir::Block *continueTarget;
  };

  std::vector<ControlTargets> controlTargets;
  llvm::DenseMap<const Node *, mlir::Block *> pendingLabels;
  bool hasDetachedBlocks = false;

  llvm::DenseMap<const Decl *, mlir::Value> values;
  llvm::DenseMap<const Decl *, Address> storage;
  llvm::DenseMap<const Decl *, mlir::func::FuncOp> functions;
  llvm::DenseMap<const Decl *, tensorium::ExternFuncOp> externalFunctions;
  llvm::DenseMap<const Decl *, const VarDecl *> globals;
  llvm::DenseMap<const RecordDecl *, tensorium::RecordType> records;
  llvm::DenseMap<const StringLitExpr *, mlir::FlatSymbolRefAttr> stringLiterals;
  llvm::DenseMap<mlir::StringAttr, mlir::FlatSymbolRefAttr> arrayInitializers;
  unsigned nextStringId = 0;
  LocalStorageAnalysis storageAnalysis;

  mlir::LogicalResult emitGlobals(const TranslationUnit &unit);
  mlir::FlatSymbolRefAttr getOrCreateStringGlobal(const StringLitExpr &literal);
  mlir::FlatSymbolRefAttr createByteGlobal(mlir::StringAttr bytes,
                                           const std::string &name);
  mlir::StringAttr getStringArrayInitializer(const VarDecl &var);
  mlir::LogicalResult emitStringArrayInitializer(const VarDecl &var,
                                                 Address address);
  mlir::Attribute getNumericArrayInitializer(const VarDecl &var);
  std::optional<llvm::APFloat> evaluateFloatingConstant(const Expr &expr);
  mlir::LogicalResult emitNumericArrayInitializer(const VarDecl &var,
                                                  Address address);
  Address emitStringLiteral(const StringLitExpr &literal);

  Address createObjectStorage(mlir::func::FuncOp function, mlir::Type type,
                              const Type &objectType);
  Address emitLValue(const Expr &expr);
  mlir::Value emitLoad(Address address);
  void emitStore(mlir::Value value, Address address);
  mlir::Value emitPointerOffset(mlir::Value base, const Expr &offset,
                                bool subtract = false);
  mlir::Value emitUpdate(const UnaryExpr &expr);

  mlir::Type lowerType(const ::Type &type, SourceLoc loc);
  mlir::Type lowerRecord(const ::Type &type, SourceLoc loc);
  mlir::Value emitScalarToBool(mlir::Value value, SourceLoc loc);
  mlir::Value emitArithmeticConversion(mlir::Value value, const Type &from,
                                       const Type &to, SourceLoc loc);
  mlir::Value emitIntegerConversion(mlir::Value value, const Type &from,
                                    const Type &to, SourceLoc loc);
  mlir::Value emitPointerConversion(const Expr &operand, const Type &to,
                                    SourceLoc loc, bool explicitCast);
  mlir::Value emitExpr(const Expr &expr);
  mlir::Value emitFloatingLiteral(const FloatLitExpr &literal);
  mlir::Value emitBinary(const BinaryExpr &binary);
  mlir::Value emitComparison(const BinaryExpr &binary);
  mlir::Value emitArithmeticBinary(BinaryOp op, mlir::Value lhs,
                                   mlir::Value rhs, const Type &type,
                                   SourceLoc loc);
  mlir::Value emitIntegerBinary(BinaryOp op, mlir::Value lhs, mlir::Value rhs,
                                const Type &type, SourceLoc loc);
  mlir::Value emitShortCircuit(const BinaryExpr &binary);
  mlir::LogicalResult emitConditional(const TernaryExpr &expr,
                                      mlir::Value *result = nullptr);
  mlir::LogicalResult emitDiscardedExpr(const Expr &expr);

  // Function declarations, definitions and calls.
  mlir::LogicalResult declareFunction(const FuncDecl &function);
  mlir::LogicalResult emitFunction(const FuncDecl &function);
  mlir::LogicalResult emitCall(const CallExpr &call,
                               mlir::Value *result = nullptr);

  // Statements and control flow.
  mlir::LogicalResult emitItems(const std::vector<Node *> &items,
                                mlir::func::FuncOp function);
  mlir::LogicalResult emitBlock(const CompoundStmt &block,
                                mlir::func::FuncOp function);
  mlir::LogicalResult emitSwitch(const SwitchStmt &stmt,
                                 mlir::func::FuncOp function);
  mlir::LogicalResult emitIf(const IfStmt &stmt, mlir::func::FuncOp function);
  mlir::Value emitCondition(const Expr &expr);
  mlir::LogicalResult emitWhile(const WhileStmt &stmt,
                                mlir::func::FuncOp function);
  mlir::LogicalResult emitFor(const ForStmt &stmt, mlir::func::FuncOp function);
  mlir::LogicalResult emitCFGFor(const ForStmt &stmt,
                                 mlir::func::FuncOp function);
  mlir::LogicalResult emitStructuredFor(const CanonicalLoop &loop,
                                        mlir::func::FuncOp function);
};
