#include "cc1/AST/ConstantExpr.hpp"
#include "cc1/AST/AST.hpp"
#include "cc1/AST/Type.hpp"
#include "cc1/AST/TypeLayout.hpp"
#include "cc1/Basic/TargetInfo.hpp"
#include <limits>

namespace {
std::uint64_t mask(unsigned width) {
  return width == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << width) - 1;
}

std::int64_t signedValue(const IntegerConstant &value) {
  auto bits = value.bits & mask(value.bitWidth);
  if (!(bits & (std::uint64_t{1} << (value.bitWidth - 1))))
    return static_cast<std::int64_t>(bits);
  return -1 - static_cast<std::int64_t>((~bits) & mask(value.bitWidth));
}
} // namespace

std::optional<std::int64_t> IntegerConstant::asInt64() const {
  if (!isUnsigned)
    return signedValue(*this);
  if (bits > std::numeric_limits<std::int64_t>::max())
    return std::nullopt;
  return static_cast<std::int64_t>(bits);
}

IntegerConstantResult evaluateIntegerConstant(const Expr &expr,
                                              const TargetInfo &target) {
  if (!expr.type || !expr.type->isIntegral())
    return {{}, ConstantEvalError::Unsupported};
  unsigned width = 0;
  switch (expr.type->kind) {
  case Type::BOOL:
    width = 1;
    break;
  case Type::CHAR:
  case Type::SCHAR:
  case Type::UCHAR:
    width = 8;
    break;
  case Type::SHORT:
  case Type::USHORT:
    width = target.sizeofShort * 8;
    break;
  case Type::ENUM:
  case Type::INT:
  case Type::UINT:
    width = target.sizeofInt * 8;
    break;
  case Type::LONG:
  case Type::ULONG:
    width = target.sizeofLong * 8;
    break;
  case Type::LONGLONG:
  case Type::ULONGLONG:
    width = target.sizeofLonglong * 8;
    break;
  default:
    return {{}, ConstantEvalError::Unsupported};
  }
  if (!width || width > 64)
    return {{}, ConstantEvalError::Unsupported};
  const bool isUnsigned = !expr.type->isSigned();
  auto result = [&](std::uint64_t bits) -> IntegerConstantResult {
    return {IntegerConstant{bits & mask(width), width, isUnsigned},
            ConstantEvalError::None};
  };
  if (auto *size = dynamic_cast<const SizeofExpr *>(&expr)) {
    if (size->operandType)
      if (auto layout = getTypeLayout(*size->operandType, target))
        return result(layout->size);
    return {{}, ConstantEvalError::Unsupported};
  }
  if (auto *id = dynamic_cast<const IdentExpr *>(&expr))
    if (auto *item = dynamic_cast<const EnumConstantDecl *>(id->decl))
      return result(static_cast<std::uint64_t>(item->value));
  if (auto *literal = dynamic_cast<const IntLitExpr *>(&expr))
    return result(static_cast<std::uint64_t>(literal->val));
  if (auto *literal = dynamic_cast<const CharLitExpr *>(&expr))
    return result(static_cast<std::uint64_t>(literal->value()));
  if (auto *list = dynamic_cast<const InitListExpr *>(&expr)) {
    if (list->elements.size() == 1)
      return evaluateIntegerConstant(*list->elements.front(), target);
    return {{}, ConstantEvalError::Unsupported};
  }
  if (auto *cast = dynamic_cast<const ImplicitCastExpr *>(&expr)) {
    if (cast->kind != ImplicitCastKind::Arithmetic)
      return {{}, ConstantEvalError::NotConstant};
    auto operand = evaluateIntegerConstant(*cast->operand, target);
    if (!operand.value)
      return operand;
    auto value = *operand.value;
    if (expr.type->kind == Type::BOOL)
      return result(value.bits != 0);
    return result(value.isUnsigned
                      ? value.bits
                      : static_cast<std::uint64_t>(signedValue(value)));
  }
  const auto min = width == 64 ? std::numeric_limits<std::int64_t>::min()
                               : -(std::int64_t{1} << (width - 1));
  const auto max = width == 64 ? std::numeric_limits<std::int64_t>::max()
                               : (std::int64_t{1} << (width - 1)) - 1;
  if (auto *conditional = dynamic_cast<const TernaryExpr *>(&expr)) {
    auto condition = evaluateIntegerConstant(*conditional->cond, target);
    if (!condition.value)
      return condition;
    return evaluateIntegerConstant(
        condition.value->bits ? *conditional->then : *conditional->els, target);
  }
  if (auto *unary = dynamic_cast<const UnaryExpr *>(&expr)) {
    if (unary->op != UnaryOp::POS && unary->op != UnaryOp::NEG &&
        unary->op != UnaryOp::BITNOT && unary->op != UnaryOp::NOT)
      return {{}, ConstantEvalError::Unsupported};
    auto operand = evaluateIntegerConstant(*unary->operand, target);
    if (!operand.value)
      return operand;
    auto value = *operand.value;
    switch (unary->op) {
    case UnaryOp::POS:
      return result(value.bits);
    case UnaryOp::BITNOT:
      return result(~value.bits);
    case UnaryOp::NOT:
      return result(value.bits == 0);
    default:
      break;
    }
    if (!isUnsigned && signedValue(value) == min)
      return {{}, ConstantEvalError::SignedOverflow};
    return result(std::uint64_t{0} - value.bits);
  }
  if (auto *binary = dynamic_cast<const BinaryExpr *>(&expr)) {
    if (binary->op < BinaryOp::ADD || binary->op > BinaryOp::GEQ)
      return {{}, ConstantEvalError::Unsupported};
    auto lhs = evaluateIntegerConstant(*binary->lhs, target);
    if (!lhs.value)
      return lhs;
    if (binary->op == BinaryOp::AND && !lhs.value->bits)
      return result(0);
    if (binary->op == BinaryOp::OR && lhs.value->bits)
      return result(1);
    auto rhs = evaluateIntegerConstant(*binary->rhs, target);
    if (!rhs.value)
      return rhs;
    auto a = lhs.value->bits, b = rhs.value->bits;
    if (binary->op == BinaryOp::AND || binary->op == BinaryOp::OR)
      return result(b != 0);
    switch (binary->op) {
    case BinaryOp::BITAND:
      return result(a & b);
    case BinaryOp::BITOR:
      return result(a | b);
    case BinaryOp::BITXOR:
      return result(a ^ b);
    case BinaryOp::EQ:
      return result(a == b);
    case BinaryOp::NEQ:
      return result(a != b);
    default:
      break;
    }
    auto signedA = signedValue(*lhs.value), signedB = signedValue(*rhs.value);
    const bool unsignedOperands = lhs.value->isUnsigned;
    switch (binary->op) {
    case BinaryOp::LT:
      return result(unsignedOperands ? a < b : signedA < signedB);
    case BinaryOp::LEQ:
      return result(unsignedOperands ? a <= b : signedA <= signedB);
    case BinaryOp::GT:
      return result(unsignedOperands ? a > b : signedA > signedB);
    case BinaryOp::GEQ:
      return result(unsignedOperands ? a >= b : signedA >= signedB);
    default:
      break;
    }
    if (binary->op == BinaryOp::LSHIFT || binary->op == BinaryOp::RSHIFT) {
      if ((!rhs.value->isUnsigned && signedB < 0) || b >= width)
        return {{}, ConstantEvalError::InvalidShift};
      unsigned count = static_cast<unsigned>(b);
      if (binary->op == BinaryOp::LSHIFT) {
        if (!isUnsigned && signedA < 0)
          return {{}, ConstantEvalError::InvalidShift};
        if (!isUnsigned && a > (static_cast<std::uint64_t>(max) >> count))
          return {{}, ConstantEvalError::SignedOverflow};
        return result(a << count);
      }
      // Match the native targets' arithmetic signed right-shift convention,
      // without depending on the compiler host's signed-shift behavior.
      auto shifted = a >> count;
      if (!isUnsigned && signedA < 0 && count)
        shifted |= mask(width) ^ (mask(width) >> count);
      return result(shifted);
    }
    if (binary->op == BinaryOp::DIV || binary->op == BinaryOp::MOD) {
      if (!b)
        return {{}, ConstantEvalError::DivisionByZero};
      if (!unsignedOperands && signedA == min && signedB == -1)
        return {{}, ConstantEvalError::SignedOverflow};
      if (unsignedOperands)
        return result(binary->op == BinaryOp::DIV ? a / b : a % b);
      return result(static_cast<std::uint64_t>(
          binary->op == BinaryOp::DIV ? signedA / signedB : signedA % signedB));
    }
    if (binary->op != BinaryOp::ADD && binary->op != BinaryOp::SUB &&
        binary->op != BinaryOp::MUL)
      return {{}, ConstantEvalError::Unsupported};
    if (isUnsigned)
      return result(binary->op == BinaryOp::ADD   ? a + b
                    : binary->op == BinaryOp::SUB ? a - b
                                                  : a * b);
    std::int64_t value;
    bool overflow = binary->op == BinaryOp::ADD
                        ? __builtin_add_overflow(signedA, signedB, &value)
                    : binary->op == BinaryOp::SUB
                        ? __builtin_sub_overflow(signedA, signedB, &value)
                        : __builtin_mul_overflow(signedA, signedB, &value);
    if (overflow || value < min || value > max)
      return {{}, ConstantEvalError::SignedOverflow};
    return result(static_cast<std::uint64_t>(value));
  }
  return {{}, ConstantEvalError::NotConstant};
}
