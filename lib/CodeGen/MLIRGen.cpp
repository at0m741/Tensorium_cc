#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/ControlFlow/IR/ControlFlowOps.h"
#include "mlir/Dialect/SCF/IR/SCF.h"
#include "mlir/IR/Verifier.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumDialect.h"
#include "llvm/ADT/SmallVector.h"

MLIRGen::MLIRGen(mlir::MLIRContext &context, DiagnosticEngine &diagnostics,
                 const TargetInfo &targetInfo)
    : builder(&context), diag(diagnostics), target(targetInfo) {
  context.loadDialect<mlir::arith::ArithDialect, mlir::func::FuncDialect,
                      tensorium::TensoriumDialect, mlir::cf::ControlFlowDialect,
                      mlir::scf::SCFDialect>();
}

mlir::OwningOpRef<mlir::ModuleOp>
MLIRGen::generate(const TranslationUnit &unit) {
  mlir::OwningOpRef<mlir::ModuleOp> module(
      mlir::ModuleOp::create(builder.getUnknownLoc()));
  module->getOperation()->setAttr("llvm.data_layout",
                                  builder.getStringAttr(target.datalayout));
  module->getOperation()->setAttr("llvm.target_triple",
                                  builder.getStringAttr(target.triple));

  globals.clear();
  records.clear();
  stringLiterals.clear();
  arrayInitializers.clear();
  nextStringId = 0;
  builder.setInsertionPointToEnd(module->getBody());
  if (mlir::failed(emitGlobals(unit)))
    return {};
  functions.clear();
  externalFunctions.clear();
  values.clear();
  storage.clear();
  llvm::DenseMap<const Decl *, const FuncDecl *> selected;
  llvm::SmallVector<const Decl *> order;
  for (const Decl *decl : unit.decls) {
    if (dynamic_cast<const RecordDecl *>(decl) ||
        dynamic_cast<const EnumDecl *>(decl) ||
        dynamic_cast<const TypedefDecl *>(decl) ||
        dynamic_cast<const VarDecl *>(decl))
      continue;
    auto *function = dynamic_cast<const FuncDecl *>(decl);
    if (!function) {
      diag.error(decl->loc, "MLIR generation is not implemented "
                            "for this declaration yet");
      return {};
    }
    const Decl *key =
        function->canonicalDecl ? function->canonicalDecl : function;
    if (function->loc.systemHeader && !function->body && !key->referenced)
      continue;
    auto found = selected.find(key);
    if (found == selected.end()) {
      order.push_back(key);
      selected[key] = function;
    } else if (function->body ||
               (!found->second->body && function->type->hasPrototype)) {
      selected[key] = function;
    }
  }
  for (const Decl *key : order) {
    builder.setInsertionPointToEnd(module->getBody());
    if (mlir::failed(declareFunction(*selected[key])))
      return {};
  }
  for (const Decl *key : order) {
    const FuncDecl &function = *selected[key];
    if (function.body && mlir::failed(emitFunction(function)))
      return {};
  }

  if (mlir::failed(mlir::verify(module.get()))) {
    diag.error(unit.loc, "generated MLIR module is invalid");
    return {};
  }

  return module;
}
