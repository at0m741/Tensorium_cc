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
  std::string path = std::string(CC1_INIT_LIST_SOURCE_DIR) + "/ir.c";
  std::ifstream input(path);
  expect(static_cast<bool>(input), "cannot open initializer IR fixture");
  std::string source{std::istreambuf_iterator<char>(input),
                     std::istreambuf_iterator<char>()};
  std::ostringstream errors;
  DiagnosticEngine diag(path, source, errors, DiagnosticColor::Never);
  auto options = LangOptions::forc99();
  ASTContext ast;
  Lexer lexer(source, path.c_str(), diag, options);
  Parser parser(lexer, ast, diag, target, options);
  auto *unit = parser.parse();
  Sema sema(ast, diag, target);
  if (!unit || diag.hasErrors() || !sema.analyze(*unit))
    throw std::runtime_error(errors.str());
  mlir::MLIRContext context;
  MLIRGen generator(context, diag, target);
  auto module = generator.generate(*unit);
  if (!module || diag.hasErrors())
    throw std::runtime_error(errors.str());
  expect(mlir::succeeded(mlir::verify(module.get())),
         "invalid raw initializer IR");
  auto global = [&](const char *name) {
    return module->lookupSymbol<tensorium::GlobalOp>(name);
  };
  auto dense = mlir::cast<mlir::DenseIntElementsAttr>(
      *global("inherited").getInitialValue());
  expect(dense.getNumElements() == 8, "global extent was not inherited");
  unsigned index = 0;
  for (auto value : dense.getValues<llvm::APInt>()) {
    expect(value.getZExtValue() == (index == 0   ? 1U
                                    : index == 1 ? 2U
                                                 : 0U),
           "global zero padding is incorrect");
    ++index;
  }
  auto bytes = mlir::cast<mlir::DenseIntElementsAttr>(
      *global("bytes").getInitialValue());
  const unsigned expected[] = {1, 255, 0, 0};
  index = 0;
  for (auto value : bytes.getValues<llvm::APInt>())
    expect(value.getBitWidth() == 8 &&
               value.getZExtValue() == expected[index++],
           "narrow global values changed");
  expect(global("readonly").getConstant() && !global("inferred").getConstant(),
         "incorrect array constness");
  expect(mlir::isa<mlir::UnitAttr>(*global("zeros").getInitialValue()),
         "all-zero global should use a compact initializer");
  auto nearTie =
      mlir::cast<mlir::FloatAttr>(*global("near_tie").getInitialValue());
  expect(global("near_tie").getConstant() && nearTie.getType().isF32() &&
             nearTie.getValue().bitcastToAPInt().getZExtValue() == 0x3f800001,
         "global float literal was rounded twice");
  auto negativeZero =
      mlir::cast<mlir::FloatAttr>(*global("negative_zero").getInitialValue());
  expect(negativeZero.getType().isF64() && negativeZero.getValue().isNegZero(),
         "scalar negative zero lost its sign");
  auto widened = mlir::cast<mlir::DenseFPElementsAttr>(
      *global("widened").getInitialValue());
  expect(widened.getNumElements() == 3 && widened.getElementType().isF64() &&
             (*widened.getValues<llvm::APFloat>().begin())
                     .bitcastToAPInt()
                     .getZExtValue() == 0x3fb99999a0000000ULL,
         "global initializer did not widen the rounded float");
  auto signs =
      mlir::cast<mlir::DenseFPElementsAttr>(*global("signs").getInitialValue());
  index = 0;
  for (auto value : signs.getValues<llvm::APFloat>())
    expect(index++ == 0 ? value.isNegZero() : value.isPosZero(),
           "explicit or implicit floating zero has the wrong sign");
  expect(index == 3 && mlir::isa<mlir::UnitAttr>(
                           *global("float_zeros").getInitialValue()),
         "missing floating padding or compact zero initializer");
  auto wide =
      mlir::cast<mlir::DenseIntElementsAttr>(*global("wide").getInitialValue());
  expect(wide.getType().getElementType().isInteger(target.sizeofLong * 8),
         "global long width was inferred from host");
  auto function = [&](const char *name) {
    return module->lookupSymbol<mlir::func::FuncOp>(name);
  };
  auto scalar = function("scalar_ssa");
  scalar.walk([&](tensorium::AllocaOp) {
    expect(false, "braced readonly scalar unexpectedly spilled to memory");
  });
  unsigned updateSlots = 0;
  function("update").walk([&](tensorium::AllocaOp) { ++updateSlots; });
  expect(updateSlots == 2,
         "write inside initializer did not materialize the parameter");
  auto local = function("local_copy");
  unsigned localFills = 0;
  local.walk([&](tensorium::ZeroFillOp fill) {
    ++localFills;
    expect(fill.getCount() == 4094, "incorrect implicit element count");
    auto effects =
        mlir::cast<mlir::MemoryEffectOpInterface>(fill.getOperation());
    llvm::SmallVector<mlir::MemoryEffects::EffectInstance> writes;
    effects.getEffects(writes);
    expect(writes.size() == 1 &&
               mlir::isa<mlir::MemoryEffects::Write>(writes[0].getEffect()),
           "zero fill lost its write effect");
  });
  unsigned calls = 0;
  local.walk([&](mlir::func::CallOp) { ++calls; });
  unsigned operations = 0;
  local.walk([&](mlir::Operation *) { ++operations; });
  expect(localFills == 1 && calls == 1 && operations < 40,
         "local initialization duplicated evaluation or expanded the padding");
  auto loop = function("loop_copy");
  unsigned loopFills = 0;
  loop.walk([&](tensorium::AllocaOp allocation) {
    expect(allocation->getBlock() == &loop.getBody().front(),
           "loop allocation was not hoisted");
  });
  loop.walk([&](tensorium::ZeroFillOp fill) {
    ++loopFills;
    expect(fill.getCount() == 4095 &&
               fill->getBlock() != &loop.getBody().front(),
           "padding initialization moved outside the loop");
  });
  expect(loopFills == 1, "missing loop initialization");
  mlir::PassManager manager(&context);
  manager.addPass(tensorium::createTensoriumToLLVMPass());
  expect(mlir::succeeded(manager.run(module.get())),
         "initializer LLVM lowering failed");
  auto lowered = module->lookupSymbol<mlir::LLVM::LLVMFuncOp>("local_copy");
  unsigned memsets = 0;
  lowered.walk([&](mlir::LLVM::MemsetOp fill) {
    ++memsets;
    auto length = fill.getLen().getDefiningOp<mlir::LLVM::ConstantOp>();
    auto amount = mlir::cast<mlir::IntegerAttr>(length.getValue());
    expect(amount.getInt() == 4094 * 4 &&
               amount.getType().isInteger(target.sizeofPointer * 8),
           "LLVM zero fill has the wrong byte count or width");
  });
  expect(memsets == 1, "padding did not lower to a single LLVM memset");
  auto doubles = module->lookupSymbol<mlir::LLVM::LLVMFuncOp>("local_double");
  unsigned doubleFills = 0;
  doubles.walk([&](mlir::LLVM::MemsetOp fill) {
    ++doubleFills;
    auto length = fill.getLen().getDefiningOp<mlir::LLVM::ConstantOp>();
    auto amount = mlir::cast<mlir::IntegerAttr>(length.getValue());
    expect(amount.getInt() == 6 * 8 &&
               amount.getType().isInteger(target.sizeofPointer * 8),
           "double array padding needs six target-sized double slots");
  });
  expect(doubleFills == 1, "missing double array padding");
}
} // namespace
int main() {
  try {
    check(TargetInfo::i386());
    check(TargetInfo::x86_64());
    check(TargetInfo::aarch64());
    std::cout << "[PASSED] global numeric data, local evaluation and bulk zero "
                 "fill\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
