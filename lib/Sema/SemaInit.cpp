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
  if (!analyzeExpr(var->init))
    return false;
  if (!var->type->isArray())
    return convert(var->init, var->type, "initializer");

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
