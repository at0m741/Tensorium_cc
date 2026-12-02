#include "cc1/Basic/LangOptions.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "cc1/Lex/Lexer.hpp"
#include "cc1/Parse/Parser.hpp"
#include "cc1/Sema/Sema.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/Pass.h"
#include "mlir/Pass/PassManager.h"
#include "tensorium/Conversion/TensoriumToLLVM/TensoriumToLLVM.h"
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
std::string readSource(const std::string &path) {
  std::ifstream input(path);
  expect(static_cast<bool>(input), "cannot open literal fixture");
  return {std::istreambuf_iterator<char>(input),
          std::istreambuf_iterator<char>()};
}
void check(TargetInfo target) {
  std::string path = std::string(CC1_LITERAL_TEST_SOURCE_DIR) + "/ir.c";
  std::string source = readSource(path);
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
  // Reusing the generator must not retain symbols from the preceding module.
  auto previous = generator.generate(*unit);
  auto module = generator.generate(*unit);
  if (!previous || !module || diag.hasErrors())
    throw std::runtime_error(output.str());
  expect(mlir::succeeded(mlir::verify(module.get())),
         "invalid raw literal MLIR");
  unsigned globals = 0;
  for (auto global : module->getOps<tensorium::GlobalOp>()) {
    ++globals;
    auto initial = global.getInitialValue();
    auto bytes = initial ? mlir::dyn_cast<mlir::StringAttr>(*initial)
                         : mlir::StringAttr{};
    auto array = mlir::dyn_cast<tensorium::ArrayType>(global.getObjectType());
    expect(bytes && array && array.getElementType().isInteger(8),
           "expected byte array storage");
    expect(array.getSize() == bytes.getValue().size() &&
               bytes.getValue().back() == '\0',
           "incorrect string extent or missing terminator");
    expect(global.getConstant() &&
               global.getLinkage() == tensorium::GlobalLinkage::internal &&
               global.getVisibility() == mlir::SymbolTable::Visibility::Private,
           "literal storage must be an internal constant");
  }
  expect(
      globals == 3,
      "sizeof must not emit storage; each evaluated literal needs one global");
  auto bytesFn = module->lookupSymbol<mlir::func::FuncOp>("bytes");
  unsigned references = 0;
  bytesFn.walk([&](tensorium::GetGlobalOp address) {
    ++references;
    auto global = module->lookupSymbol<tensorium::GlobalOp>(address.getName());
    auto initial = mlir::cast<mlir::StringAttr>(*global.getInitialValue());
    expect(initial.getValue() == llvm::StringRef("A\0B\0", 4),
           "embedded zero truncated the string");
  });
  expect(references == 1, "literal expression needs one address");
  auto character = module->lookupSymbol<mlir::func::FuncOp>("character");
  auto ret =
      mlir::cast<mlir::func::ReturnOp>(character.getBody().front().back());
  auto constant =
      ret.getOperands().front().getDefiningOp<mlir::arith::ConstantOp>();
  expect(constant &&
             mlir::cast<mlir::IntegerAttr>(constant.getValue()).getInt() ==
                 10 &&
             constant.getResult().getType().isInteger(32),
         "character constant must be a C int");
  auto loop = module->lookupSymbol<mlir::func::FuncOp>("loop_string");
  unsigned allocations = 0;
  loop.walk([&](tensorium::AllocaOp allocation) {
    ++allocations;
    expect(allocation->getBlock() == &loop.getBody().front(),
           "allocation inside a loop");
    expect(!mlir::isa<tensorium::ArrayType>(
               allocation.getResult().getType().getPointeeType()),
           "string storage must not use a stack array");
  });
  expect(allocations == 2,
         "only the pointer and loop counter need stack storage");
  std::string printed;
  llvm::raw_string_ostream stream(printed);
  module->print(stream);
  auto reparsed = mlir::parseSourceString<mlir::ModuleOp>(printed, &context);
  expect(reparsed && mlir::succeeded(mlir::verify(reparsed.get())),
         "literal IR does not round trip");
  mlir::PassManager manager(&context);
  manager.addPass(tensorium::createTensoriumToLLVMPass());
  expect(mlir::succeeded(manager.run(module.get())),
         "literal LLVM lowering failed");
  unsigned lowered = 0;
  for (auto global : module->getOps<mlir::LLVM::GlobalOp>()) {
    ++lowered;
    auto value = global.getValue();
    auto bytes =
        value ? mlir::dyn_cast<mlir::StringAttr>(*value) : mlir::StringAttr{};
    expect(bytes && global.getConstant() &&
               global.getLinkage() == mlir::LLVM::Linkage::Internal,
           "LLVM lowering lost literal contents or linkage");
    if (global.getSymName() == ".tensorium.str.0")
      expect(bytes.getValue() == llvm::StringRef("A\0B\0", 4),
             "LLVM lowering changed string bytes");
  }
  expect(lowered == globals, "LLVM lowering lost a literal global");
}
} // namespace
int main() {
  try {
    check(TargetInfo::i386());
    check(TargetInfo::x86_64());
    check(TargetInfo::aarch64());
    std::cout
        << "[PASSED] literal storage, byte preservation and LLVM lowering\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
