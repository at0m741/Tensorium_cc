#include "cc1/Basic/LangOptions.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "cc1/Lex/Lexer.hpp"
#include "cc1/Parse/Parser.hpp"
#include "cc1/Sema/Sema.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/Pass.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/Transforms/Passes.h"
#include "tensorium/Conversion/TensoriumToLLVM/TensoriumToLLVM.h"
#include "tensorium/Conversion/TensoriumToMemRef/TensoriumToMemRef.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
#include "llvm/Support/raw_ostream.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace {
void expect(bool condition, const char *message) {
  if (!condition)
    throw std::runtime_error(message);
}
void check(TargetInfo target) {
  std::string path = std::string(CC1_VARIADIC_TEST_SOURCE_DIR) + "/ir.c";
  std::ifstream input(path);
  expect(static_cast<bool>(input), "cannot open variadic IR fixture");
  std::string source{std::istreambuf_iterator<char>(input),
                     std::istreambuf_iterator<char>()};
  std::ostringstream output;
  DiagnosticEngine diag(path, source, output, DiagnosticColor::Never);
  auto options = LangOptions::forc99();
  ASTContext ast;
  Lexer lexer(source, path.c_str(), diag, options);
  Parser parser(lexer, ast, diag, target, options);
  auto *unit = parser.parse();
  Sema sema(ast, diag, target);
  if (!unit || diag.hasErrors() || !sema.analyze(*unit))
    throw std::runtime_error(output.str());
  mlir::MLIRContext context;
  MLIRGen generator(context, diag, target);
  auto previous = generator.generate(*unit);
  auto module = generator.generate(*unit);
  if (!previous || !module || diag.hasErrors())
    throw std::runtime_error(output.str());
  expect(mlir::succeeded(mlir::verify(module.get())),
         "invalid raw variadic IR");
  auto printf = module->lookupSymbol<tensorium::ExternFuncOp>("printf");
  expect(printf && printf.getVariadic() &&
             printf.getFunctionType().getNumInputs() == 1,
         "variadic signature was lost");
  expect(printf.getVisibility() == mlir::SymbolTable::Visibility::Private,
         "external declaration must have private MLIR symbol visibility");
  unsigned declarations = 0;
  for (auto external : module->getOps<tensorium::ExternFuncOp>()) {
    expect(external.getVariadic(), "expected variadic declarations");
    ++declarations;
  }
  expect(declarations == 3, "canonical declarations were duplicated");
  auto promoted = module->lookupSymbol<mlir::func::FuncOp>("promoted");
  unsigned signedExtensions = 0;
  unsigned unsignedExtensions = 0;
  promoted.walk([&](mlir::arith::ExtSIOp) { ++signedExtensions; });
  promoted.walk([&](mlir::arith::ExtUIOp) { ++unsignedExtensions; });
  expect(signedExtensions == 2 && unsignedExtensions == 2,
         "integer default promotions are incorrect");
  promoted.walk([&](tensorium::CallOp call) {
    expect(call.getArguments().size() == 5, "missing variadic arguments");
    for (unsigned i = 1; i < 5; ++i)
      expect(call.getArguments()[i].getType().isInteger(32),
             "narrow vararg was not promoted to int");
  });
  auto longValue = module->lookupSymbol<mlir::func::FuncOp>("long_value");
  longValue.walk([&](tensorium::CallOp call) {
    expect(call.getArguments()[1].getType().isInteger(target.sizeofLong * 8),
           "long vararg lost target width");
  });
  auto floating = module->lookupSymbol<mlir::func::FuncOp>("floating_values");
  unsigned floatingCalls = 0;
  floating.walk([&](tensorium::CallOp call) {
    ++floatingCalls;
    auto args = call.getArguments();
    expect(args.size() == 3 && args[1].getType().isF64() &&
               args[2] == floating.getArgument(1),
           "expected promoted float and unchanged double arguments");
    auto ext = args[1].getDefiningOp<mlir::arith::ExtFOp>();
    expect(ext && ext.getIn() == floating.getArgument(0),
           "missing float-to-double promotion at the call site");
  });
  expect(floatingCalls == 1, "missing floating variadic call");
  std::string printed;
  llvm::raw_string_ostream stream(printed);
  module->print(stream);
  auto reparsed = mlir::parseSourceString<mlir::ModuleOp>(printed, &context);
  expect(reparsed && mlir::succeeded(mlir::verify(reparsed.get())),
         "variadic IR does not round trip");
  {
    bool diagnosed = false;
    mlir::ScopedDiagnosticHandler handler(
        &context, [&](mlir::Diagnostic &diagnostic) {
          std::string message;
          llvm::raw_string_ostream stream(message);
          diagnostic.print(stream);
          diagnosed |= message.find("calls require Tensorium-to-LLVM") !=
                       std::string::npos;
          return mlir::success();
        });
    mlir::PassManager compatibility(&context);
    compatibility.addPass(tensorium::createTensoriumToMemRefPass());
    expect(mlir::failed(compatibility.run(reparsed.get())) && diagnosed,
           "MemRef compatibility conversion must reject native variadic calls");
  }
  mlir::PassManager cleanup(&context);
  cleanup.addPass(mlir::createCanonicalizerPass());
  expect(mlir::succeeded(cleanup.run(module.get())),
         "variadic canonicalization failed");
  auto discarded = module->lookupSymbol<mlir::func::FuncOp>("discarded");
  unsigned effects = 0;
  discarded.walk([&](tensorium::CallOp) { ++effects; });
  expect(effects == 2,
         "unused call results caused observable calls to disappear");
  mlir::PassManager manager(&context);
  manager.addPass(tensorium::createTensoriumToLLVMPass());
  expect(mlir::succeeded(manager.run(module.get())),
         "variadic LLVM conversion failed");
  auto external = module->lookupSymbol<mlir::LLVM::LLVMFuncOp>("printf");
  expect(external && external.getFunctionType().isVarArg() &&
             external.getFunctionType().getNumParams() == 1,
         "LLVM declaration must retain the variadic boundary");
  auto zero = module->lookupSymbol<mlir::LLVM::LLVMFuncOp>("zero_tail");
  unsigned zeroCalls = 0;
  zero.walk([&](mlir::LLVM::CallOp call) {
    ++zeroCalls;
    auto signature = call.getVarCalleeType();
    expect(signature && signature->isVarArg() && signature->getNumParams() == 1,
           "zero-tail call lost its variadic LLVM type");
  });
  expect(zeroCalls == 1, "missing zero-tail variadic call");
  auto lowered =
      module->lookupSymbol<mlir::LLVM::LLVMFuncOp>("floating_values");
  unsigned loweredCalls = 0;
  lowered.walk([&](mlir::LLVM::CallOp call) {
    ++loweredCalls;
    auto signature = call.getVarCalleeType();
    auto args = call.getCalleeOperands();
    expect(signature && signature->isVarArg() &&
               signature->getNumParams() == 1 && args.size() == 3 &&
               args[1].getType().isF64() && args[2].getType().isF64(),
           "LLVM call must retain both doubles after the fixed parameter");
  });
  expect(loweredCalls == 1, "missing LLVM floating variadic call");
  module->walk([&](mlir::Operation *op) {
    expect(op->getName().getDialectNamespace() != "tensorium",
           "residual Tensorium call or type");
  });
}
} // namespace
int main() {
  try {
    check(TargetInfo::i386());
    check(TargetInfo::x86_64());
    check(TargetInfo::aarch64());
    std::cout
        << "[PASSED] variadic signatures, promotions, effects and LLVM calls\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
