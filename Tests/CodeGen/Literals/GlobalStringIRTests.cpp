#include "cc1/Basic/LangOptions.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "cc1/Lex/Lexer.hpp"
#include "cc1/Parse/Parser.hpp"
#include "cc1/Sema/Sema.hpp"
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
struct Case {
  const char *name;
  llvm::StringRef bytes;
  std::vector<std::int64_t> indices;
};
void check(TargetInfo target) {
  std::string path = std::string(CC1_LITERAL_TEST_SOURCE_DIR) + "/global_ir.c";
  std::ifstream input(path);
  expect(static_cast<bool>(input), "cannot open global literal fixture");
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
         "invalid raw global string MLIR");
  const Case cases[] = {
      {"message", llvm::StringRef("Hello\0", 6), {0, 0}},
      {"empty", llvm::StringRef("\0", 1), {0, 0}},
      {"tail", llvm::StringRef("A\0B\0", 4), {0, 2}},
      {"end", llvm::StringRef("end\0", 4), {0, 4}},
      {"erased", llvm::StringRef("void\0", 5), {0, 0}},
      {"fixed", llvm::StringRef("fixed\0", 6), {0, 0}},
      {"whole", llvm::StringRef("Hello\0", 6), {}},
      {"whole_end", llvm::StringRef("Hello\0", 6), {1}},
  };
  auto globalObjects = module->getOps<tensorium::GlobalOp>();
  auto objects = std::distance(globalObjects.begin(), globalObjects.end());
  expect(objects == 16,
         "expected one pointer and one literal object per initializer");
  unsigned functions = 0;
  for (auto function : module->getOps<mlir::func::FuncOp>()) {
    ++functions;
    expect(function.getSymName() == "read_message",
           "unexpected runtime initializer function");
  }
  expect(functions == 1, "unexpected function count");
  for (auto &op : module->getBody()->getOperations())
    expect(mlir::isa<tensorium::GlobalOp, mlir::func::FuncOp>(op),
           "initializer emitted a module-level value");
  for (const auto &test : cases) {
    auto pointer = module->lookupSymbol<tensorium::GlobalOp>(test.name);
    expect(static_cast<bool>(pointer), "missing pointer global");
    auto address = mlir::dyn_cast<tensorium::GlobalAddressAttr>(
        *pointer.getInitialValue());
    expect(address &&
               address.getIndices() == llvm::ArrayRef<int64_t>(test.indices),
           "incorrect symbolic initializer path");
    auto literal = module->lookupSymbol<tensorium::GlobalOp>(
        address.getGlobal().getValue());
    expect(literal && literal.getConstant() &&
               literal.getLinkage() == tensorium::GlobalLinkage::internal,
           "literal root is not an internal constant");
    auto bytes = mlir::dyn_cast<mlir::StringAttr>(*literal.getInitialValue());
    expect(bytes && bytes.getValue() == test.bytes, "incorrect literal data");
    expect(pointer.getConstant() == (std::string(test.name) == "fixed"),
           "pointee const qualification changed pointer mutability");
    expect(pointer.getLinkage() == (std::string(test.name) == "empty"
                                        ? tensorium::GlobalLinkage::internal
                                        : tensorium::GlobalLinkage::external),
           "pointer linkage was lost");
  }
  std::string printed;
  llvm::raw_string_ostream stream(printed);
  module->print(stream);
  auto reparsed = mlir::parseSourceString<mlir::ModuleOp>(printed, &context);
  expect(reparsed && mlir::succeeded(mlir::verify(reparsed.get())),
         "global string IR does not round trip");
  mlir::PassManager manager(&context);
  manager.addPass(tensorium::createTensoriumToLLVMPass());
  expect(mlir::succeeded(manager.run(module.get())),
         "global string LLVM conversion failed");
  for (const auto &test : cases) {
    auto pointer = module->lookupSymbol<mlir::LLVM::GlobalOp>(test.name);
    expect(pointer && !pointer.getValue() &&
               !pointer.getInitializerRegion().empty(),
           "pointer needs a static LLVM initializer region");
    unsigned addresses = 0;
    unsigned geps = 0;
    pointer.getInitializerRegion().walk([&](mlir::Operation *op) {
      expect(!mlir::isa<mlir::LLVM::LoadOp, mlir::LLVM::StoreOp,
                        mlir::LLVM::PtrToIntOp>(op),
             "address initializer must remain symbolic");
      if (auto address = mlir::dyn_cast<mlir::LLVM::AddressOfOp>(op)) {
        ++addresses;
        auto literal =
            module->lookupSymbol<mlir::LLVM::GlobalOp>(address.getGlobalName());
        auto value = literal ? literal.getValue() : std::nullopt;
        auto bytes = value ? mlir::dyn_cast<mlir::StringAttr>(*value)
                           : mlir::StringAttr{};
        expect(bytes && bytes.getValue() == test.bytes,
               "LLVM address refers to incorrect bytes");
      }
      if (mlir::isa<mlir::LLVM::GEPOp>(op))
        ++geps;
      if (auto constant = mlir::dyn_cast<mlir::LLVM::ConstantOp>(op))
        expect(
            constant.getResult().getType().isInteger(target.sizeofPointer * 8),
            "LLVM initializer uses the wrong index width");
    });
    expect(addresses == 1 && geps == (test.indices.empty() ? 0U : 1U),
           "incorrect LLVM address path");
  }
}
} // namespace
int main() {
  try {
    check(TargetInfo::i386());
    check(TargetInfo::x86_64());
    check(TargetInfo::aarch64());
    std::cout << "[PASSED] global string symbols, paths and static LLVM "
                 "initializers\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
