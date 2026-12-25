#include "cc1/Sema/Sema.hpp"

Type *Sema::fail(SourceLoc loc, const std::string &message) {
  diag.error(loc, message);
  return nullptr;
}

bool Sema::analyze(TranslationUnit &unit) {
  if (diag.hasErrors())
    return false;
  symbols.clear();
  symbols.push();
  resolvedTags.clear();
  definingRecords.clear();
  definitions.clear();
  globalObjectDefinitions.clear();
  arrayDeclarations.clear();

  for (auto *d : unit.decls) {
    Scope parameters;
    if (!declare(d, true, &parameters))
      continue;
    if (auto *fn = dynamic_cast<FuncDecl *>(d)) {
      if (fn->body)
        analyzeFunction(fn, std::move(parameters));
    } else if (auto *v = dynamic_cast<VarDecl *>(d)) {
      initialize(v);
    }
  }
  // C completes an otherwise incomplete tentative array definition to one
  // element.
  for (auto *d : unit.decls)
    if (auto *v = dynamic_cast<VarDecl *>(d))
      if (v->sc != StorageClass::EXTERN && v->type->isArray() &&
          v->type->arraySize < 0)
        completeArray(v, 1);
  return !diag.hasErrors();
}

void Sema::analyzeFunction(FuncDecl *fn, Scope parameters) {
  currentFunction = fn;
  loopDepth = 0;
  symbols.push(std::move(parameters));
  if (fn->params.size() != fn->type->params.size())
    fail(fn->loc, "parameter names required in function definition");
  if (!fn->type->retType->isVoid() && !fn->type->retType->isComplete())
    fail(fn->loc, "function definition has incomplete return type");
  for (size_t i = 0; i < fn->params.size(); ++i) {
    auto *p = fn->params[i];
    p->type = fn->type->params[i];
    if (p->name.empty())
      fail(p->loc, "parameter name required in function definition");
    else if (!p->type->isComplete())
      fail(p->loc, "parameter '" + p->name + "' has incomplete type");
  }
  analyzeBlock(fn->body, false);

  if (diag.warningOptions().unusedParameter) {
    for (const auto *param : fn->params) {
      if (param->name.empty() || param->usedInSource || param->loc.systemHeader)
        continue;

      diag.warning(param->loc,
                   "unused parameter '" + param->name +
                       "' [-Wunused-parameter]",
                   param->name.size());
    }
  }

  symbols.pop();
  currentFunction = nullptr;
}
