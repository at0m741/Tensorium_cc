#include "cc1/Sema/Sema.hpp"
#include <limits>

void Sema::completeArray(VarDecl *var, int size) {
  var->type->arraySize = size;
  if (!var->isGlobal)
    return;
  auto found = arrayDeclarations.find(var->canonicalDecl);
  if (found != arrayDeclarations.end())
    for (auto *declaration : found->second)
      if (declaration->type->arraySize < 0)
        declaration->type->arraySize = size;
}

bool Sema::initialize(VarDecl *var) {
  if (!var->init)
    return true;
  if (!var->type->isArray())
    return initializeScalar(var->init, var->type);

  if (auto *list = dynamic_cast<InitListExpr *>(var->init)) {
    // C99 also permits braces around a character-array string initializer.
    if (list->elements.size() == 1 && var->type->elemType->isCharacter() &&
        dynamic_cast<StringLitExpr *>(list->elements.front())) {
      var->init = list->elements.front();
    } else {
      if (!var->type->elemType->isArithmetic()) {
        fail(list->loc, "brace array initializers currently require a "
                        "one-dimensional array of arithmetic elements");
        return false;
      }
      if (list->elements.empty() ||
          list->elements.size() >
              static_cast<size_t>(std::numeric_limits<int>::max())) {
        fail(
            list->loc,
            "initializer list must have a representable nonzero element count");
        return false;
      }
      const bool inferBound = var->type->arraySize < 0;
      if (!inferBound &&
          list->elements.size() > static_cast<size_t>(var->type->arraySize)) {
        fail(list->elements[var->type->arraySize]->loc,
             "too many initializers for the array");
        return false;
      }
      list->type = var->type;
      bool valid = true;
      for (auto *&element : list->elements)
        valid = initializeScalar(element, var->type->elemType) && valid;
      // An unknown array bound is completed only at the end of its list.
      if (inferBound && valid)
        completeArray(var, static_cast<int>(list->elements.size()));
      return valid;
    }
  }
  if (!analyzeExpr(var->init))
    return false;

  auto *literal = dynamic_cast<StringLitExpr *>(var->init);
  if (!literal || !var->type->elemType->isCharacter()) {
    fail(var->init->loc, "array initializer requires a string literal and a "
                         "character element type");
    return false;
  }
  if (var->type->arraySize < 0) {
    if (literal->val.size() >=
        static_cast<size_t>(std::numeric_limits<int>::max())) {
      fail(literal->loc, "string initializer is too large");
      return false;
    }
    completeArray(var, static_cast<int>(literal->val.size() + 1));
  }
  // C99 permits an exact fit that omits only the final zero character.
  if (literal->val.size() > static_cast<size_t>(var->type->arraySize)) {
    fail(literal->loc,
         "string initializer is too long for the character array");
    return false;
  }
  // Retain the literal array in the typed AST; this is initialization, not
  // decay.
  return true;
}

bool Sema::initializeScalar(Expr *&initializer, Type *type) {
  if (auto *list = dynamic_cast<InitListExpr *>(initializer)) {
    if (list->elements.size() != 1 ||
        dynamic_cast<InitListExpr *>(list->elements.front())) {
      fail(list->loc, "scalar brace initializer requires one expression");
      return false;
    }
    list->type = type;
    return initializeScalar(list->elements.front(), type);
  }
  return analyzeExpr(initializer) && convert(initializer, type, "initializer");
}
