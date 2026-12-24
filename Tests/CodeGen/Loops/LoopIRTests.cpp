#include "cc1/Frontend/CompilerInstance.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/ControlFlow/IR/ControlFlowOps.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "mlir/Dialect/SCF/IR/SCF.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/Pass.h"
#include "mlir/Pass/PassManager.h"
#include "tensorium/Conversion/TensoriumToLLVM/TensoriumToLLVM.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumDialect.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include <cstdint>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void expect(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

mlir::func::FuncOp function(mlir::ModuleOp module, const char *name) {
  auto fn = module.lookupSymbol<mlir::func::FuncOp>(name);
  expect(bool(fn), std::string("missing function: ") + name);
  return fn;
}

template <typename Op> std::vector<Op> collect(mlir::Operation *root) {
  std::vector<Op> ops;
  root->walk([&](Op op) { ops.push_back(op); });
  return ops;
}

mlir::scf::ForOp singleLoop(mlir::func::FuncOp fn) {
  auto loops = collect<mlir::scf::ForOp>(fn);
  expect(loops.size() == 1, fn.getSymName().str() + ": expected one scf.for");
  return loops.front();
}

std::int64_t constant(mlir::Value value) {
  auto op = value.getDefiningOp<mlir::arith::ConstantOp>();
  expect(op && mlir::isa<mlir::IntegerAttr>(op.getValue()),
         "expected a constant integer loop bound or step");
  return mlir::cast<mlir::IntegerAttr>(op.getValue()).getInt();
}

bool hasDirective(mlir::Operation *op) {
  return op->hasAttr(tensorium::kAnalyzeAttrName) ||
         op->hasAttr(tensorium::kPreserveAttrName) ||
         op->hasAttr(tensorium::kVectorizeAttrName);
}

void checkBounds(mlir::ModuleOp module, const TargetInfo &target) {
  auto kernel = function(module, "kernel");
  auto loop = singleLoop(kernel);
  expect(constant(loop.getLowerBound()) == 0 &&
             constant(loop.getUpperBound()) == 64 &&
             constant(loop.getStep()) == 1,
         "kernel: expected [0, 64) with unit stride");
  expect(collect<tensorium::AllocaOp>(kernel).empty() &&
             collect<tensorium::LoadOp>(loop).size() == 2 &&
             collect<tensorium::StoreOp>(loop).size() == 1,
         "kernel: expected two array loads, one store and no stack slot");

  auto fn = function(module, "parameters");
  auto dynamic = singleLoop(fn);
  expect(dynamic.getLowerBound() == fn.getArgument(1) &&
             dynamic.getUpperBound() == fn.getArgument(2),
         "parameters: incorrect dynamic bounds for end > i");
  auto stores = collect<tensorium::StoreOp>(dynamic);
  expect(stores.size() == 1 &&
             stores.front().getValue() == dynamic.getInductionVar(),
         "parameters: expected a direct store of the SSA induction variable");

  auto wide = singleLoop(function(module, "long_stride"));
  expect(wide.getInductionVar().getType().isInteger(target.sizeofLong * 8) &&
             constant(wide.getStep()) == 3,
         "long_stride: wrong target width or step");
  expect(constant(singleLoop(function(module, "stride")).getStep()) == 2,
         "stride: expected folded step BLOCK / 2");
}

void checkDirectives(mlir::ModuleOp module) {
  auto fill = singleLoop(function(module, "fill"));
  auto width = fill->getAttrOfType<tensorium::VectorizeAttr>(
      tensorium::kVectorizeAttrName);
  expect(fill->getAttrOfType<mlir::UnitAttr>(tensorium::kAnalyzeAttrName) &&
             !fill->hasAttr(tensorium::kPreserveAttrName) && width &&
             width.getWidth() == 8,
         "fill: lost analyze or the folded vector width");

  auto loops = collect<mlir::scf::ForOp>(function(module, "update"));
  expect(loops.size() == 2, "update: expected two adjacent scf.for loops");
  auto automatic = loops[0]->getAttrOfType<tensorium::VectorizeAttr>(
      tensorium::kVectorizeAttrName);
  expect(
      loops[0]->getAttrOfType<mlir::UnitAttr>(tensorium::kPreserveAttrName) &&
          !loops[0]->hasAttr(tensorium::kAnalyzeAttrName) && automatic &&
          !automatic.getWidth(),
      "update: expected preserve and an unspecified vector width");
  expect(!hasDirective(loops[1]), "update: directives leaked to the next loop");
  singleLoop(function(module, "sum_stride"));
}

void checkFallback(mlir::ModuleOp module) {
  for (auto *name : {"short_circuit", "conditional", "early_exit"}) {
    auto fn = function(module, name);
    expect(collect<mlir::scf::ForOp>(fn).empty() &&
               !collect<mlir::cf::CondBranchOp>(fn).empty(),
           std::string(name) + ": expected CFG lowering");
  }
}

void check(const std::string &group, const TargetInfo &target) {
  CompilerInvocation invocation;
  invocation.inputFile =
      std::string(CC1_TEST_SOURCE_DIR) + "/CodeGen/Loops/" +
      (group == "bounds" ? "canonical/bounds.c" : "structured.c");
  invocation.target = target;
  invocation.action = FrontendAction::EmitMLIR;
  std::ostringstream output, diagnostics;
  CompilerInstance compiler(invocation, output, diagnostics);
  if (!compiler.execute())
    throw std::runtime_error(diagnostics.str());

  // Parse the emitted text in a fresh context, including the pragma attributes.
  mlir::MLIRContext context;
  context.loadDialect<mlir::arith::ArithDialect, mlir::cf::ControlFlowDialect,
                      mlir::func::FuncDialect, mlir::scf::SCFDialect,
                      tensorium::TensoriumDialect>();
  auto module = mlir::parseSourceString<mlir::ModuleOp>(output.str(), &context);
  expect(module && mlir::succeeded(mlir::verify(*module)),
         "invalid emitted MLIR");
  if (group == "bounds")
    checkBounds(*module, target);
  else if (group == "directives")
    checkDirectives(*module);
  else if (group == "fallback")
    checkFallback(*module);
  else
    throw std::runtime_error("unknown test group: " + group);

  mlir::PassManager passes(&context);
  passes.addPass(tensorium::createTensoriumToLLVMPass());
  expect(mlir::succeeded(passes.run(*module)) &&
             mlir::succeeded(mlir::verify(*module)),
         "conversion to LLVM failed");
  const char *name = group == "bounds" ? "kernel" : "fill";
  auto lowered = module->lookupSymbol<mlir::LLVM::LLVMFuncOp>(name);
  expect(lowered && !collect<mlir::LLVM::CondBrOp>(lowered).empty(),
         std::string(name) +
             ": expected an LLVM branch after lowering scf.for");
  module->walk([](mlir::Operation *op) {
    expect(mlir::isa<mlir::ModuleOp>(op) ||
               op->getName().getDialectNamespace() == "llvm",
           "unexpected operation after lowering: " +
               op->getName().getStringRef().str());
    expect(!hasDirective(op), "loop directive survived LLVM lowering");
  });
}
} // namespace

int main(int argc, char **argv) {
  try {
    expect(argc == 2, "expected one test group");
    check(argv[1], TargetInfo::i386());
    check(argv[1], TargetInfo::aarch64());
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
