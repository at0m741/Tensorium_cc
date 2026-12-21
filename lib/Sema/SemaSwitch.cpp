#include "cc1/Sema/Sema.hpp"

void Sema::analyzeSwitch(SwitchStmt *stmt) {
  symbols.push();
  if (analyzeExpr(stmt->cond)) {
    auto *type = value(stmt->cond);
    if (!type->isIntegral() || !type->isComplete()) {
      fail(stmt->cond->loc, "switch requires an integer expression");
    } else {
      auto *control = promoted(type);
      if (!compatible(type, control))
        cast(stmt->cond, control, ImplicitCastKind::Arithmetic);
      stmt->labels.clear();
      SwitchContext context{stmt, {}};
      auto *outer = currentSwitch;
      currentSwitch = &context;
      analyzeNode(stmt->body);
      currentSwitch = outer;
    }
  }
  symbols.pop();
}

void Sema::analyzeCase(CaseStmt *label) {
  if (!currentSwitch) {
    fail(label->loc, "case label outside switch");
    return;
  }
  auto *owner = currentSwitch->stmt;
  auto constant =
      checkIntegerConstant(label->value, "case label", owner->cond->type);
  if (constant) {
    label->convertedValue = constant->bits;
    auto [prior, inserted] =
        currentSwitch->values.emplace(label->convertedValue, label);
    if (!inserted) {
      fail(label->loc, "duplicate case value after conversion to '" +
                           owner->cond->type->str() + "'");
      diag.note(prior->second->loc, "previous case is here");
    } else {
      owner->labels.push_back(label);
    }
  }
  analyzeNode(label->stmt);
}

void Sema::analyzeDefault(DefaultStmt *label) {
  if (!currentSwitch) {
    fail(label->loc, "default label outside switch");
    return;
  }
  auto *owner = currentSwitch->stmt;
  if (currentSwitch->defaultLabel) {
    fail(label->loc, "multiple default labels in one switch");
    diag.note(currentSwitch->defaultLabel->loc, "previous default is here");
  } else {
    currentSwitch->defaultLabel = label;
    owner->labels.push_back(label);
  }
  analyzeNode(label->stmt);
}
