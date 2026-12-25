#include "cc1/Sema/Sema.hpp"

namespace {

void diagnoseUnusedVariables(DiagnosticEngine &diag,
                             const std::vector<Node *> &items) {

  if (!diag.warningOptions().unusedVariable)
    return;

  for (auto *item : items) {
    auto *var = dynamic_cast<VarDecl *>(item);

    if (!var || !var->type)
      continue;

    if (var->isGlobal || var->sc == StorageClass::EXTERN ||
        var->type->quals.isVolatile || var->loc.systemHeader ||
        var->name.empty())
      continue;

    if (var->usedInSource)
      continue;

    diag.warning(var->loc,
                 "unused variable '" + var->name + "' [-Wunused-variable]",
                 var->name.size());
  }
}

} // namespace

void Sema::analyzeBlock(CompoundStmt *block, bool nested) {
  if (nested)
    symbols.push();

  for (auto *item : block->items)
    analyzeNode(item);

  diagnoseUnusedVariables(diag, block->items);

  if (nested)
    symbols.pop();
}

void Sema::analyzeNode(Node *node) {
  if (auto *block = dynamic_cast<CompoundStmt *>(node))
    analyzeBlock(block);

  else if (auto *s = dynamic_cast<ExprStmt *>(node)) {
    if (s->expr && analyzeExpr(s->expr))
      value(s->expr);

  } else if (auto *s = dynamic_cast<ReturnStmt *>(node)) {
    if (!currentFunction) {
      fail(s->loc, "return outside function");
      return;
    }
    Type *ret = currentFunction->type->retType;
    if (s->value) {
      if (analyzeExpr(s->value)) {
        if (ret->isVoid())
          fail(s->loc, "void function cannot return a value");
        else
          convert(s->value, ret, "return");
      }
    } else if (!ret->isVoid())
      fail(s->loc, "non-void function must return a value");

  } else if (auto *stmt = dynamic_cast<IfStmt *>(node)) {
    Type *condition = analyzeExpr(stmt->cond);

    if (condition) {
      condition = value(stmt->cond);

      if (!condition->isScalar())
        fail(stmt->cond->loc, "if requieres a scalar operand");
    }

    if (stmt->then)
      analyzeNode(stmt->then);
    if (stmt->els)
      analyzeNode(stmt->els);

  } else if (auto *stmt = dynamic_cast<SwitchStmt *>(node)) {
    analyzeSwitch(stmt);
  } else if (auto *label = dynamic_cast<CaseStmt *>(node)) {
    analyzeCase(label);
  } else if (auto *label = dynamic_cast<DefaultStmt *>(node)) {
    analyzeDefault(label);
  } else if (auto *stmt = dynamic_cast<BreakStmt *>(node)) {
    if (loopDepth == 0 && !currentSwitch)
      fail(stmt->loc, "break outside loop or switch");

  } else if (auto *stmt = dynamic_cast<ContinueStmt *>(node)) {
    if (loopDepth == 0)
      fail(stmt->loc, "continue outside loop");
  } else if (auto *stmt = dynamic_cast<WhileStmt *>(node)) {
    Type *condition = analyzeExpr(stmt->cond);

    if (condition) {
      condition = value(stmt->cond);

      if (!condition->isScalar())
        fail(stmt->cond->loc, "while requieres a scalar condition");
    }

    ++loopDepth;

    if (stmt->body)
      analyzeNode(stmt->body);

    --loopDepth;
  } else if (auto *stmt = dynamic_cast<ForStmt *>(node)) {
    analyzeLoopPragmas(*stmt);

    symbols.push();

    for (auto *init : stmt->init) {
      if (auto *decl = dynamic_cast<Decl *>(init)) {
        auto *var = dynamic_cast<VarDecl *>(decl);
        if (!var ||
            (var->sc != StorageClass::NONE && var->sc != StorageClass::AUTO &&
             var->sc != StorageClass::REGISTER)) {
          fail(decl->loc,
               "for initializer declaration requires an automatic or "
               "register object");
          continue;
        }
      }
      analyzeNode(init);
    }

    if (stmt->cond && analyzeExpr(stmt->cond)) {
      Type *condition = value(stmt->cond);
      if (!condition->isScalar())
        fail(stmt->cond->loc, "for requires a scalar condition");
    }

    if (stmt->incr && analyzeExpr(stmt->incr))
      value(stmt->incr);

    ++loopDepth;

    if (stmt->body)
      analyzeNode(stmt->body);

    --loopDepth;

    diagnoseUnusedVariables(diag, stmt->init);

    symbols.pop();

  } else if (auto *d = dynamic_cast<Decl *>(node)) {
    if (declare(d, false))
      if (auto *v = dynamic_cast<VarDecl *>(d))
        initialize(v);
  } else
    fail(node->loc, "unsupported statement in semantic analysis");
}
