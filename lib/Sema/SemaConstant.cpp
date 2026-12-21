#include "cc1/AST/ConstantExpr.hpp"
#include "cc1/Sema/Sema.hpp"
#include <limits>

std::optional<IntegerConstant> Sema::checkIntegerConstant(Expr *&expr,
                                                          const char *context,
                                                          Type *destination) {
  auto *type = analyzeExpr(expr);
  if (!type)
    return std::nullopt;
  // Evaluate the expression in its own type before converting the result.
  if (destination && type->isIntegral() && !compatible(type, destination))
    cast(expr, destination, ImplicitCastKind::Arithmetic);
  auto result = evaluateIntegerConstant(*expr, target);
  if (result.value)
    return result.value;
  switch (result.error) {
  case ConstantEvalError::SignedOverflow:
    fail(expr->loc, std::string("signed overflow in ") + context);
    break;
  case ConstantEvalError::DivisionByZero:
    fail(expr->loc, std::string("division by zero in ") + context);
    break;
  case ConstantEvalError::InvalidShift:
    fail(expr->loc, std::string("invalid shift in ") + context);
    break;
  default:
    fail(expr->loc,
         std::string(context) + " requires an integer constant expression");
    break;
  }
  return std::nullopt;
}

std::optional<std::int64_t> Sema::requireIntegerConstant(Expr *&expr,
                                                         const char *context) {
  auto constant = checkIntegerConstant(expr, context);
  if (!constant)
    return std::nullopt;
  auto value = constant->asInt64();
  if (!value)
    fail(expr->loc, std::string(context) + " is too large");
  return value;
}

bool Sema::checkArrayBound(Type &array) {
  if (!array.arrayBound)
    return true;
  auto &bound = *array.arrayBound;
  if (bound.size > 0) {
    array.arraySize = bound.size;
    return true;
  }
  auto size = requireIntegerConstant(bound.expr, "array bound");
  if (!size)
    return false;
  if (*size <= 0 || *size > std::numeric_limits<int>::max()) {
    fail(bound.loc, *size <= 0 ? "array size must be positive"
                               : "array bound is too large");
    return false;
  }
  bound.size = static_cast<int>(*size);
  array.arraySize = bound.size;
  return true;
}

bool Sema::checkEnumBody(EnumDecl &decl) {
  auto *canonical = decl.type->getEnumDecl();
  if (canonical->definition) {
    fail(decl.loc, "redefinition of 'enum " + decl.name + "'");
    diag.note(canonical->definition->loc, "previous definition is here");
    return false;
  }
  canonical->definition = &decl;

  const auto max =
      std::numeric_limits<std::int64_t>::max() >> (64 - target.sizeofInt * 8);
  const auto min = -max - 1;
  bool hasNegative = false;
  EnumConstantDecl *previous = nullptr;
  for (auto *item : decl.enumerators) {
    if (auto *prior = symbols.lookupCurrent(item->name)) {
      fail(item->loc, "conflicting declaration of '" + item->name + "'");
      diag.note(prior->loc, "previous declaration is here");
      return false;
    }
    if (item->init) {
      auto value = requireIntegerConstant(item->init, "enumerator value");
      if (!value)
        return false;
      if (*value < min || *value > max) {
        fail(item->init->loc, "enumerator value is outside the range of 'int'");
        return false;
      }
      item->value = *value;
    } else if (previous) {
      if (previous->value == max) {
        fail(item->loc, "implicit enumerator value overflows 'int'");
        return false;
      }
      item->value = previous->value + 1;
    }
    hasNegative |= item->value < 0;
    // C99 enumerators are int constants in the ordinary identifier namespace.
    item->type = types.intTy();
    item->canonicalDecl = item;
    symbols.bind(item);
    previous = item;
  }
  canonical->integerType = hasNegative ? types.intTy() : types.uintTy();
  return true;
}
