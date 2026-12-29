#include "cc1/Frontend/CompilerInstance.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/ControlFlow/IR/ControlFlowOps.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Parser/Parser.h"
#include <cstdint>
#include <iostream>
#include <sstream>

namespace {
bool checkScalarIR(const char *source, TargetInfo target) {
  CompilerInvocation invocation;
  invocation.inputFile = source;
  invocation.action = FrontendAction::EmitMLIR;
  invocation.target = target;
  std::ostringstream output;
  CompilerInstance compiler(invocation, output, std::cerr);
  if (!compiler.execute())
    return false;

  mlir::MLIRContext context;
  context.loadDialect<mlir::arith::ArithDialect, mlir::cf::ControlFlowDialect,
                      mlir::func::FuncDialect>();
  auto module = mlir::parseSourceString<mlir::ModuleOp>(output.str(), &context);
  if (!module)
    return false;

  auto returned = [&](const char *name) -> mlir::Value {
    auto fn = module->lookupSymbol<mlir::func::FuncOp>(name);
    if (!fn || !fn.getBody().hasOneBlock() || fn.getNumResults() != 1)
      return {};
    auto ret =
        mlir::dyn_cast<mlir::func::ReturnOp>(fn.getBody().front().back());
    return ret ? ret.getOperand(0) : mlir::Value{};
  };
  auto single = returned("identity_f32");
  auto wide = returned("identity_f64");
  if (!single || !single.getType().isF32() ||
      !mlir::isa<mlir::BlockArgument>(single) || !wide ||
      !wide.getType().isF64() || !mlir::isa<mlir::BlockArgument>(wide))
    return false;
  struct Literal {
    const char *name;
    unsigned width;
    std::uint64_t bits;
  };
  const Literal literals[] = {{"half", 32, 0x3f000000},
                              {"exponent", 64, 0x405f400000000000},
                              {"fraction", 64, 0x3fb999999999999a},
                              {"smallest_f32", 32, 1},
                              {"smallest_f64", 64, 1},
                              {"tie", 32, 0x3f800000},
                              {"above_tie", 32, 0x3f800001}};
  for (const auto &literal : literals) {
    auto value = returned(literal.name);
    auto op = value ? value.getDefiningOp<mlir::arith::ConstantOp>() : nullptr;
    auto attr = op ? mlir::dyn_cast<mlir::FloatAttr>(op.getValue()) : nullptr;
    if (!attr || attr.getType().getIntOrFloatBitWidth() != literal.width ||
        attr.getValue().bitcastToAPInt().getZExtValue() != literal.bits) {
      std::cerr << "Unexpected floating constant in " << literal.name << '\n';
      return false;
    }
  }
  struct Operation {
    const char *name;
    const char *opcode;
    unsigned width;
  };
  const Operation operations[] = {
      {"from_float", "arith.extf", 64},
      {"from_double", "arith.truncf", 32},
      {"from_signed", "arith.sitofp", 32},
      {"from_unsigned", "arith.uitofp", 64},
      {"to_signed", "arith.fptosi", 32},
      {"to_unsigned", "arith.fptoui", 32},
      {"to_long", "arith.fptosi", unsigned(target.sizeofLong * 8)},
      {"from_ull", "arith.uitofp", 64},
      {"to_ull", "arith.fptoui", 64},
      {"add_f32", "arith.addf", 32},
      {"sub_f64", "arith.subf", 64},
      {"mul_f32", "arith.mulf", 32},
      {"div_f64", "arith.divf", 64},
      {"negate_f32", "arith.negf", 32},
      {"negate_f64", "arith.negf", 64}};
  for (const auto &expected : operations) {
    auto value = returned(expected.name);
    auto *op = value ? value.getDefiningOp() : nullptr;
    if (!op || op->getName().getStringRef() != expected.opcode ||
        value.getType().getIntOrFloatBitWidth() != expected.width) {
      std::cerr << "Expected " << expected.opcode << " in " << expected.name
                << '\n';
      return false;
    }
  }
  auto positive = returned("positive_f32");
  if (!positive || !mlir::isa<mlir::BlockArgument>(positive)) {
    std::cerr << "Expected unary plus to preserve its operand\n";
    return false;
  }
  using Predicate = mlir::arith::CmpFPredicate;
  struct Comparison {
    const char *name;
    Predicate predicate;
    unsigned width;
  };
  const Comparison comparisons[] = {
      {"eq_f32", Predicate::OEQ, 32}, {"ne_f64", Predicate::UNE, 64},
      {"lt_f32", Predicate::OLT, 32}, {"gt_f64", Predicate::OGT, 64},
      {"le_f32", Predicate::OLE, 32}, {"ge_f64", Predicate::OGE, 64}};
  for (const auto &expected : comparisons) {
    auto value = returned(expected.name);
    auto ext = value ? value.getDefiningOp<mlir::arith::ExtUIOp>() : nullptr;
    auto cmp = ext ? ext.getIn().getDefiningOp<mlir::arith::CmpFOp>() : nullptr;
    if (!cmp || cmp.getPredicate() != expected.predicate ||
        cmp.getLhs().getType().getIntOrFloatBitWidth() != expected.width ||
        !value.getType().isInteger(target.sizeofInt * 8)) {
      std::cerr << "Unexpected comparison or C result type in " << expected.name
                << '\n';
      return false;
    }
  }
  for (const char *name : {"condition_f32", "condition_f64"}) {
    auto fn = module->lookupSymbol<mlir::func::FuncOp>(name);
    if (!fn || fn.getBody().empty())
      return false;
    auto branch =
        mlir::dyn_cast<mlir::cf::CondBranchOp>(fn.getBody().front().back());
    auto cmp = branch
                   ? branch.getCondition().getDefiningOp<mlir::arith::CmpFOp>()
                   : nullptr;
    auto constant =
        cmp ? cmp.getRhs().getDefiningOp<mlir::arith::ConstantOp>() : nullptr;
    auto zero = constant ? mlir::dyn_cast<mlir::FloatAttr>(constant.getValue())
                         : nullptr;
    if (!cmp || cmp.getPredicate() != Predicate::UNE ||
        cmp.getLhs() != fn.getArgument(0) || !zero ||
        !zero.getValue().isZero()) {
      std::cerr << "Expected a direct floating nonzero test in " << name
                << '\n';
      return false;
    }
  }
  auto truth = returned("to_bool");
  auto ext = truth ? truth.getDefiningOp<mlir::arith::ExtUIOp>() : nullptr;
  auto cmp = ext ? ext.getIn().getDefiningOp<mlir::arith::CmpFOp>() : nullptr;
  if (!cmp || cmp.getPredicate() != mlir::arith::CmpFPredicate::UNE) {
    std::cerr << "Expected unordered nonzero comparison for _Bool\n";
    return false;
  }
  return true;
}
} // namespace

int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  for (auto target :
       {TargetInfo::i386(), TargetInfo::x86_64(), TargetInfo::aarch64()})
    if (!checkScalarIR(argv[1], target)) {
      std::cerr << "Incorrect floating IR for " << target.triple << '\n';
      return 1;
    }
  return 0;
}
