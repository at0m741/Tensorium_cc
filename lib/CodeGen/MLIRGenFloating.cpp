#include "cc1/AST/ConstantExpr.hpp"
#include "cc1/CodeGen/MLIRGen.hpp"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "tensorium/Support/Builders.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/Support/Error.h"

namespace {
using llvm::APFloat;
constexpr auto rounding = APFloat::rmNearestTiesToEven;

std::optional<APFloat> parseLiteral(const FloatLitExpr &literal,
                                    const llvm::fltSemantics &semantics,
                                    DiagnosticEngine &diag) {
  // Parse the spelling directly at the target precision. Going through the
  // lexer's double value can round a float twice near a halfway point.
  llvm::StringRef spelling(literal.spelling);
  if (literal.type->kind == Type::FLOAT)
    spelling = spelling.drop_back(); // Sema validated the f/F suffix.
  APFloat value(semantics);
  auto status = value.convertFromString(spelling, rounding);
  if (!status) {
    diag.error(literal.loc,
               "invalid floating literal: " +
                   llvm::toString(status.takeError()),
               literal.spelling.size());
    return {};
  }
  // A nonzero subnormal can be inexact and still be representable.
  if ((*status & llvm::APFloat::opOverflow) ||
      ((*status & llvm::APFloat::opUnderflow) && value.isZero())) {
    diag.error(literal.loc,
               "floating literal is out of range for '" + literal.type->str() +
                   "'",
               literal.spelling.size());
    return {};
  }
  return value;
}
} // namespace

mlir::Value MLIRGen::emitFloatingLiteral(const FloatLitExpr &literal) {
  auto type = lowerType(*literal.type, literal.loc);
  if (!type)
    return {};
  auto value = parseLiteral(
      literal, mlir::cast<mlir::FloatType>(type).getFloatSemantics(), diag);
  if (!value)
    return {};
  return tensorium::createOp<mlir::arith::ConstantOp>(
             builder, builder.getUnknownLoc(),
             builder.getFloatAttr(type, *value))
      .getResult();
}

// Evaluate the typed expression at each node's precision. In particular,
// widening a float literal must preserve its original binary32 rounding.
std::optional<APFloat> MLIRGen::evaluateFloatingConstant(const Expr &expr) {
  auto type = lowerType(*expr.type, expr.loc);
  if (!type)
    return {};
  const auto &semantics = mlir::cast<mlir::FloatType>(type).getFloatSemantics();
  if (auto *literal = dynamic_cast<const FloatLitExpr *>(&expr))
    return parseLiteral(*literal, semantics, diag);
  if (auto *list = dynamic_cast<const InitListExpr *>(&expr))
    return evaluateFloatingConstant(*list->elements.front());

  auto invalid = [&](const char *message) -> std::optional<APFloat> {
    diag.error(expr.loc, message);
    return {};
  };
  const char *nonconstant =
      "global floating initializer requires a supported constant expression";
  if (auto *cast = dynamic_cast<const ImplicitCastExpr *>(&expr)) {
    if (cast->kind != ImplicitCastKind::Arithmetic)
      return invalid(nonconstant);
    if (cast->operand->type->isIntegral()) {
      auto integer = evaluateIntegerConstant(*cast->operand, target);
      if (!integer.value) {
        if (integer.error == ConstantEvalError::DivisionByZero)
          return invalid("division by zero in global floating initializer");
        if (integer.error == ConstantEvalError::SignedOverflow)
          return invalid("signed overflow in global floating initializer");
        if (integer.error == ConstantEvalError::InvalidShift)
          return invalid("invalid shift in global floating initializer");
        return invalid(nonconstant);
      }
      APFloat result(semantics);
      result.convertFromAPInt(
          llvm::APInt(integer.value->bitWidth, integer.value->bits),
          !integer.value->isUnsigned, rounding);
      return result;
    }
    auto value = evaluateFloatingConstant(*cast->operand);
    if (!value)
      return {};
    bool losesInfo;
    if (value->convert(semantics, rounding, &losesInfo) & APFloat::opOverflow)
      return invalid("floating conversion out of range in global initializer");
    return value;
  }
  if (auto *unary = dynamic_cast<const UnaryExpr *>(&expr)) {
    if (unary->op != UnaryOp::POS && unary->op != UnaryOp::NEG)
      return invalid(nonconstant);
    auto value = evaluateFloatingConstant(*unary->operand);
    if (value && unary->op == UnaryOp::NEG)
      value->changeSign();
    return value;
  }
  if (auto *ternary = dynamic_cast<const TernaryExpr *>(&expr)) {
    if (ternary->cond->type->isFloating()) {
      auto condition = evaluateFloatingConstant(*ternary->cond);
      if (!condition)
        return {};
      return evaluateFloatingConstant(condition->isZero() ? *ternary->els
                                                           : *ternary->then);
    }
    auto condition = evaluateIntegerConstant(*ternary->cond, target);
    if (!condition.value)
      return invalid(nonconstant);
    return evaluateFloatingConstant(condition.value->bits ? *ternary->then
                                                          : *ternary->els);
  }
  auto *binary = dynamic_cast<const BinaryExpr *>(&expr);
  if (!binary || (binary->op != BinaryOp::ADD && binary->op != BinaryOp::SUB &&
                  binary->op != BinaryOp::MUL && binary->op != BinaryOp::DIV))
    return invalid(nonconstant);
  auto lhs = evaluateFloatingConstant(*binary->lhs);
  if (!lhs)
    return {};
  auto rhs = evaluateFloatingConstant(*binary->rhs);
  if (!rhs)
    return {};
  APFloat::opStatus status;
  switch (binary->op) {
  case BinaryOp::ADD:
    status = lhs->add(*rhs, rounding);
    break;
  case BinaryOp::SUB:
    status = lhs->subtract(*rhs, rounding);
    break;
  case BinaryOp::MUL:
    status = lhs->multiply(*rhs, rounding);
    break;
  case BinaryOp::DIV:
    if (rhs->isZero())
      return invalid("division by zero in global floating initializer");
    status = lhs->divide(*rhs, rounding);
    break;
  default:
    return invalid(nonconstant);
  }
  if (status & APFloat::opOverflow)
    return invalid("floating overflow in global initializer");
  return lhs;
}
