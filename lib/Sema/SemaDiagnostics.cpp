#include "cc1/AST/ConstantExpr.hpp"
#include "cc1/Sema/Sema.hpp"
#include <cstdint>
#include <limits>

namespace {
unsigned integerWidth(const Type &type, const TargetInfo &target) {
  switch (type.kind) {
  case Type::BOOL:
    return 1;
  case Type::CHAR:
  case Type::SCHAR:
  case Type::UCHAR:
    return 8;
  case Type::SHORT:
  case Type::USHORT:
    return target.sizeofShort * 8;
  case Type::INT:
  case Type::UINT:
    return target.sizeofInt * 8;
  case Type::LONG:
  case Type::ULONG:
    return target.sizeofLong * 8;
  case Type::LONGLONG:
  case Type::ULONGLONG:
    return target.sizeofLonglong * 8;
  default:
    return 0;
  }
}

// Only suppress a sizeof diagnostic when the supported object size is known.
// This does not extend the static-initializer constant-expression rules.
std::optional<std::uint64_t> objectSize(const Type &type,
                                        const TargetInfo &target) {
  if (type.isIntegral()) {
    const unsigned width = integerWidth(type, target);
    return width ? std::optional<std::uint64_t>((width + 7) / 8) : std::nullopt;
  }
  if (type.isPointer())
    return target.sizeofPointer;
  if (type.kind == Type::FLOAT)
    return target.sizeofFloat;
  if (type.kind == Type::DOUBLE)
    return target.sizeofDouble;
  if (type.isArray() && type.arraySize > 0) {
    auto element = objectSize(*type.elemType, target);
    if (element && *element <= std::numeric_limits<std::uint64_t>::max() /
                                   static_cast<unsigned>(type.arraySize))
      return *element * static_cast<unsigned>(type.arraySize);
  }
  return std::nullopt;
}

bool negative(const IntegerConstant &value) {
  return !value.isUnsigned &&
         (value.bits & (std::uint64_t{1} << (value.bitWidth - 1)));
}

std::uint64_t magnitude(const IntegerConstant &value) {
  if (!negative(value))
    return value.bits;
  const auto mask = value.bitWidth == 64
                        ? ~std::uint64_t{0}
                        : (std::uint64_t{1} << value.bitWidth) - 1;
  return ((~value.bits) & mask) + 1;
}

bool fits(const IntegerConstant &value, unsigned width, bool isSigned) {
  if (negative(value))
    return isSigned && magnitude(value) <= (std::uint64_t{1} << (width - 1));
  const auto maximum = (std::uint64_t{1} << (width - (isSigned ? 1 : 0))) - 1;
  return value.bits <= maximum;
}

bool booleanResult(const Expr &expr) {
  if (auto *unary = dynamic_cast<const UnaryExpr *>(&expr))
    return unary->op == UnaryOp::NOT;
  if (auto *binary = dynamic_cast<const BinaryExpr *>(&expr))
    return (binary->op >= BinaryOp::EQ && binary->op <= BinaryOp::GEQ) ||
           binary->op == BinaryOp::AND || binary->op == BinaryOp::OR;
  return false;
}
} // namespace

void Sema::diagnoseIntegerConversion(const Expr &expr, Type *from, Type *to,
                                     const std::string &context) {
  if (!diag.warningOptions().implicitIntConversion || unevaluatedDepth ||
      !from->isIntegral() || !to->isIntegral() || to->kind == Type::BOOL)
    return;
  const unsigned sourceWidth = integerWidth(*from, target);
  const unsigned destinationWidth = integerWidth(*to, target);
  if (!destinationWidth || destinationWidth >= sourceWidth || sourceWidth > 64)
    return;
  if (booleanResult(expr))
    return;

  // Inspect the value before the conversion, using target rather than host
  // widths.
  auto constant = evaluateIntegerConstant(expr, target).value;
  if (!constant) {
    if (auto *size = dynamic_cast<const SizeofExpr *>(&expr)) {
      if (auto bytes = objectSize(*size->operandType, target))
        constant = IntegerConstant{*bytes, sourceWidth, true};
    }
  }
  if (constant && fits(*constant, destinationWidth, to->isSigned()))
    return;

  diag.warning(expr.loc, "implicit " + context + " conversion from '" +
                             from->str() + "' (" + std::to_string(sourceWidth) +
                             "-bit) to '" + to->str() + "' (" +
                             std::to_string(destinationWidth) +
                             "-bit) may lose integer precision "
                             "[-Wimplicit-int-conversion]");
  const auto maximum =
      (std::uint64_t{1} << (destinationWidth - (to->isSigned() ? 1 : 0))) - 1;
  const std::string minimum =
      to->isSigned()
          ? "-" + std::to_string(std::uint64_t{1} << (destinationWidth - 1))
          : "0";
  std::string explanation;
  if (constant)
    explanation = "the constant value " +
                  std::string(negative(*constant) ? "-" : "") +
                  std::to_string(magnitude(*constant)) + " is outside ";
  else
    explanation = "values outside ";
  explanation += "the range [" + minimum + ", " + std::to_string(maximum) +
                 "] of '" + to->str() + "'";
  explanation += constant ? "; conversion cannot preserve this value; "
                          : " may change during conversion; ";
  explanation +=
      context == "return"
          ? "use a wider return type if the full value is needed"
          : "use a wider destination type if the full value is needed";
  diag.note(context == "return" && currentFunction ? currentFunction->loc
                                                   : expr.loc,
            explanation);
}
