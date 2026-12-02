#include "cc1/Basic/LangOptions.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "cc1/Lex/Lexer.hpp"
#include "cc1/Parse/Parser.hpp"
#include "cc1/Sema/Sema.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/ControlFlow/IR/ControlFlowOps.h"
#include "mlir/IR/Verifier.h"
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
std::string readSource(const std::string &path) {
  std::ifstream input(path);
  expect(static_cast<bool>(input), "cannot open operator fixture");
  return {std::istreambuf_iterator<char>(input),
          std::istreambuf_iterator<char>()};
}
struct Fixture {
  std::string path = std::string(CC1_OPERATOR_TEST_SOURCE_DIR) + "/ir.c";
  std::string source = readSource(path);
  std::ostringstream output;
  DiagnosticEngine diag{path, source, output, DiagnosticColor::Never};
  LangOptions options = LangOptions::forc99();
  TargetInfo target;
  ASTContext ast;
  Lexer lexer;
  Parser parser;
  Sema sema;
  mlir::MLIRContext context;
  MLIRGen generator;
  explicit Fixture(TargetInfo selected)
      : target(selected), lexer(source, path.c_str(), diag, options),
        parser(lexer, ast, diag, target, options), sema(ast, diag, target),
        generator(context, diag, target) {}
  mlir::OwningOpRef<mlir::ModuleOp> generate() {
    auto *unit = parser.parse();
    if (!unit || diag.hasErrors() || !sema.analyze(*unit))
      throw std::runtime_error(output.str());
    auto module = generator.generate(*unit);
    if (!module || diag.hasErrors())
      throw std::runtime_error(output.str());
    expect(mlir::succeeded(mlir::verify(module.get())),
           "invalid raw operator MLIR");
    return module;
  }
};
mlir::func::FuncOp function(mlir::ModuleOp module, const char *name) {
  auto fn = module.lookupSymbol<mlir::func::FuncOp>(name);
  expect(static_cast<bool>(fn), "missing operator function");
  return fn;
}
template <typename Op> unsigned count(mlir::func::FuncOp fn) {
  unsigned result = 0;
  fn.walk([&](Op) { ++result; });
  return result;
}
void check(TargetInfo target) {
  Fixture fixture(target);
  auto module = fixture.generate();
  auto fn = [&](const char *name) { return function(module.get(), name); };
  expect(count<mlir::arith::DivSIOp>(fn("signed_div")) == 1,
         "missing signed division");
  expect(count<mlir::arith::DivUIOp>(fn("unsigned_div")) == 1,
         "missing unsigned division");
  expect(count<mlir::arith::RemSIOp>(fn("signed_rem")) == 1,
         "missing signed remainder");
  expect(count<mlir::arith::RemUIOp>(fn("unsigned_rem")) == 1,
         "missing unsigned remainder");
  expect(count<mlir::arith::ShRSIOp>(fn("signed_shift")) == 1,
         "missing arithmetic shift");
  expect(count<mlir::arith::ShRUIOp>(fn("unsigned_shift")) == 1,
         "missing logical shift");
  expect(count<mlir::arith::TruncIOp>(fn("signed_shift")) ==
             (target.sizeofLong == 8 ? 1U : 0U),
         "shift count was not normalized to the lhs width");
  expect(count<mlir::arith::ExtUIOp>(fn("wide_shift")) ==
             (target.sizeofLong == 8 ? 1U : 0U),
         "wide shift requires independent count promotion");
  for (const char *name : {"lazy_and", "lazy_or", "choose"}) {
    auto current = fn(name);
    unsigned loads = 0;
    current.walk([&](tensorium::LoadOp load) {
      ++loads;
      expect(load->getBlock() != &current.getBody().front(),
             "speculated branch load");
    });
    expect(loads == (std::string(name) == "choose" ? 2U : 1U),
           "wrong branch load count");
    expect(count<mlir::cf::CondBranchOp>(current) == 1,
           "missing lazy control flow");
    expect(count<mlir::arith::SelectOp>(current) == 0,
           "conditional operands evaluated eagerly");
    bool merged = false;
    for (auto &block : current.getBody())
      if (&block != &current.getBody().front() && block.getNumArguments())
        merged = true;
    expect(merged, "branch value requires an SSA block argument");
    expect(count<tensorium::AllocaOp>(current) == 0,
           "temporary result spilled to memory");
  }
  expect(count<mlir::arith::ExtUIOp>(fn("lazy_condition")) == 0,
         "branch condition unnecessarily materialized as int");
  auto compound = fn("compound");
  expect(count<tensorium::LoadOp>(compound) == 1 &&
             count<tensorium::StoreOp>(compound) == 1 &&
             count<mlir::arith::DivSIOp>(compound) == 1,
         "compound assignment needs one load, one division and one store");
}
} // namespace
int main() {
  try {
    check(TargetInfo::x86_64());
    check(TargetInfo::i386());
    std::cout << "[PASSED] operator lowering and lazy SSA on LP64 and ILP32\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
