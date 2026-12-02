#include "cc1/Basic/LangOptions.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "cc1/Lex/Lexer.hpp"
#include "cc1/Parse/Parser.hpp"
#include "cc1/Sema/Sema.hpp"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Pass/Pass.h"
#include "mlir/Pass/PassManager.h"
#include "tensorium/Conversion/TensoriumToLLVM/TensoriumToLLVM.h"
#include "tensorium/Dialect/Tensorium/IR/TensoriumOps.h"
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
  std::string path = std::string(CC1_LITERAL_TEST_SOURCE_DIR) + "/array_ir.c";
  std::ifstream input(path);
  expect(static_cast<bool>(input), "cannot open array initializer fixture");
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
         "invalid raw array initializer MLIR");
  struct Case {
    const char *name;
    llvm::StringRef bytes;
  };
  const Case globals[] = {
      {"inherited", llvm::StringRef("Hi\0\0\0\0\0\0", 8)},
      {"inferred", llvm::StringRef("Hi\0", 3)},
      {"message", llvm::StringRef("Hello\0", 6)},
      {"exact", llvm::StringRef("Hello", 5)},
      {"readonly", llvm::StringRef("fixed\0", 6)},
      {"high", llvm::StringRef("\xff\0\0\0", 4)},
      {"short_text", llvm::StringRef("A\0", 2)},
      {"long_text", llvm::StringRef("Hello\0", 6)},
  };
  for (const auto &test : globals) {
    auto global = module->lookupSymbol<tensorium::GlobalOp>(test.name);
    expect(static_cast<bool>(global), "missing initialized array");
    auto bytes = mlir::dyn_cast<mlir::StringAttr>(*global.getInitialValue());
    expect(bytes && bytes.getValue() == test.bytes,
           "incorrect array initializer bytes");
    expect(global.getConstant() == (std::string(test.name) == "readonly"),
           "incorrect array mutability");
  }
  unsigned templates = 0;
  for (auto global : module->getOps<tensorium::GlobalOp>()) {
    expect(!global.getSymName().starts_with(".tensorium.str."),
           "array initialization emitted an unnecessary literal object");
    if (!global.getSymName().starts_with(".tensorium.array_init."))
      continue;
    ++templates;
    expect(global.getConstant() &&
               global.getLinkage() == tensorium::GlobalLinkage::internal,
           "copy template must be an internal constant");
  }
  expect(templates == 3,
         "identical local byte initializers must share copy templates");
  auto local = module->lookupSymbol<mlir::func::FuncOp>("local_copy");
  unsigned localCopies = 0;
  mlir::Value firstSlot;
  local.walk([&](tensorium::StoreOp store) {
    if (!mlir::isa<tensorium::ArrayType>(store->getOperand(0).getType()))
      return;
    ++localCopies;
    expect(static_cast<bool>(
               store->getOperand(0).getDefiningOp<tensorium::LoadOp>()),
           "initializer needs a value copy");
    if (!firstSlot)
      firstSlot = store.getAddress();
    else
      expect(firstSlot != store.getAddress(),
             "local arrays must have distinct storage");
  });
  expect(localCopies == 2, "expected one initialization copy per local array");
  auto loop = module->lookupSymbol<mlir::func::FuncOp>("loop_copy");
  unsigned loopCopies = 0;
  loop.walk([&](tensorium::AllocaOp slot) {
    expect(slot->getBlock() == &loop.getBody().front(),
           "array allocation was left inside a loop");
  });
  loop.walk([&](tensorium::StoreOp store) {
    if (!mlir::isa<tensorium::ArrayType>(store->getOperand(0).getType()))
      return;
    ++loopCopies;
    auto load = store->getOperand(0).getDefiningOp<tensorium::LoadOp>();
    expect(load && store->getBlock() != &loop.getBody().front() &&
               load->getBlock() == store->getBlock(),
           "loop initialization must remain at the declaration");
  });
  expect(loopCopies == 1, "missing loop initialization copy");
  auto large = module->lookupSymbol<mlir::func::FuncOp>("large_copy");
  unsigned operations = 0;
  unsigned largeCopies = 0;
  large.walk([&](mlir::Operation *) { ++operations; });
  large.walk([&](tensorium::StoreOp store) {
    if (auto array = mlir::dyn_cast<tensorium::ArrayType>(
            store->getOperand(0).getType())) {
      ++largeCopies;
      expect(array.getSize() == 4096, "large initializer lost its extent");
    }
  });
  expect(largeCopies == 1 && operations < 32,
         "large initialization expanded into per-byte operations");
  mlir::PassManager manager(&context);
  manager.addPass(tensorium::createTensoriumToLLVMPass());
  expect(mlir::succeeded(manager.run(module.get())),
         "array initializer LLVM lowering failed");
  for (const auto &test : globals) {
    auto global = module->lookupSymbol<mlir::LLVM::GlobalOp>(test.name);
    auto value = global ? global.getValue() : std::nullopt;
    auto bytes =
        value ? mlir::dyn_cast<mlir::StringAttr>(*value) : mlir::StringAttr{};
    expect(bytes && bytes.getValue() == test.bytes,
           "LLVM global initializer bytes changed");
    expect(global.getConstant() == (std::string(test.name) == "readonly"),
           "LLVM array mutability changed");
  }
  auto loweredLoop = module->lookupSymbol<mlir::LLVM::LLVMFuncOp>("loop_copy");
  unsigned loweredCopies = 0;
  loweredLoop.walk([&](mlir::LLVM::StoreOp store) {
    if (!mlir::isa<mlir::LLVM::LLVMArrayType>(store->getOperand(0).getType()))
      return;
    ++loweredCopies;
    expect(store->getBlock() != &loweredLoop.getBody().front(),
           "LLVM initialization moved outside the loop");
  });
  expect(loweredCopies == 1, "LLVM lowering lost the complete-array copy");
}
} // namespace
int main() {
  try {
    check(TargetInfo::i386());
    check(TargetInfo::x86_64());
    check(TargetInfo::aarch64());
    std::cout
        << "[PASSED] character array data, copies and loop initialization\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
