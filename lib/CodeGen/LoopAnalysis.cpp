#include "cc1/CodeGen/LoopAnalysis.hpp"
#include "cc1/AST/AST.hpp"
#include "cc1/AST/ConstantExpr.hpp"
#include "cc1/AST/Type.hpp"
#include "cc1/CodeGen/LocalStorageAnalysis.hpp"
#include <limits>

namespace {
// Preserve arithmetic casts. A promoted or unsigned comparison can have a
// different termination condition from a comparison in the induction type.
const Decl *directReference(const Expr *expr) {
  if (auto *cast = dynamic_cast<const ImplicitCastExpr *>(expr))
    if (cast->kind == ImplicitCastKind::LValueToRValue)
      expr = cast->operand;
  auto *id = dynamic_cast<const IdentExpr *>(expr);
  return id ? id->decl : nullptr;
}

bool isInductionType(const Type *type) {
  return type && !type->quals.isVolatile && !type->quals.isConst &&
         (type->kind == Type::INT || type->kind == Type::UINT ||
          type->kind == Type::LONG || type->kind == Type::ULONG ||
          type->kind == Type::LONGLONG || type->kind == Type::ULONGLONG);
}

const Expr *exclusiveBound(const Expr *condition, const VarDecl &iv) {
  auto *cmp = dynamic_cast<const BinaryExpr *>(condition);
  if (!cmp)
    return nullptr;
  if (cmp->op == BinaryOp::LT && directReference(cmp->lhs) == &iv)
    return cmp->rhs;
  if (cmp->op == BinaryOp::GT && directReference(cmp->rhs) == &iv)
    return cmp->lhs;
  return nullptr;
}

std::optional<std::int64_t> constantStep(const Expr *increment,
                                         const VarDecl &iv,
                                         const TargetInfo &target) {
  if (auto *unary = dynamic_cast<const UnaryExpr *>(increment)) {
    if ((unary->op == UnaryOp::PRE_INC || unary->op == UnaryOp::POST_INC) &&
        directReference(unary->operand) == &iv)
      return 1;
    return std::nullopt;
  }

  auto *update = dynamic_cast<const BinaryExpr *>(increment);
  if (!update || directReference(update->lhs) != &iv ||
      !update->computationType ||
      update->computationType->kind != iv.type->kind)
    return std::nullopt;

  const Expr *stride = nullptr;
  if (update->op == BinaryOp::ADD_ASSIGN) {
    stride = update->rhs;
  } else if (update->op == BinaryOp::ASSIGN) {
    auto *sum = dynamic_cast<const BinaryExpr *>(update->rhs);
    if (!sum || sum->op != BinaryOp::ADD)
      return std::nullopt;
    if (directReference(sum->lhs) == &iv)
      stride = sum->rhs;
    else if (directReference(sum->rhs) == &iv)
      stride = sum->lhs;
  }
  if (!stride)
    return std::nullopt;
  auto constant = evaluateIntegerConstant(*stride, target).value;
  return constant ? constant->asInt64() : std::nullopt;
}

// The final update must fit even when the last iteration starts at upper - 1.
// In particular, unsigned wraparound could make a C loop run indefinitely.
bool finalUpdateFits(const IntegerConstant &upper, std::int64_t step) {
  const unsigned valueBits = upper.bitWidth - (upper.isUnsigned ? 0 : 1);
  const auto max =
      std::numeric_limits<std::uint64_t>::max() >> (64 - valueBits);
  if (!upper.isUnsigned && upper.bits > max)
    return true; // Negative upper bound and a positive, representable step.
  return static_cast<std::uint64_t>(step - 1) <= max - upper.bits;
}

bool hasStructuredBody(const Node *node, bool nested = false) {
  if (auto *block = dynamic_cast<const CompoundStmt *>(node)) {
    for (auto *item : block->items)
      if (!hasStructuredBody(item, nested))
        return false;
    return true;
  }
  if (auto *branch = dynamic_cast<const IfStmt *>(node))
    return hasStructuredBody(branch->then, nested) &&
           (!branch->els || hasStructuredBody(branch->els, nested));
  if (auto *loop = dynamic_cast<const ForStmt *>(node))
    return hasStructuredBody(loop->body, true);
  if (auto *loop = dynamic_cast<const WhileStmt *>(node))
    return hasStructuredBody(loop->body, true);
  if (dynamic_cast<const BreakStmt *>(node) ||
      dynamic_cast<const ContinueStmt *>(node))
    return nested;
  // Reject returns, switch dispatch, labels and unknown control flow.
  return dynamic_cast<const ExprStmt *>(node) ||
         dynamic_cast<const Decl *>(node);
}
} // namespace

std::optional<CanonicalLoop>
analyzeForLoop(const ForStmt &stmt, const TargetInfo &target,
               const LocalStorageAnalysis &storage) {
  if (stmt.init.size() != 1)
    return std::nullopt;
  auto *iv = dynamic_cast<const VarDecl *>(stmt.init.front());
  if (!iv || !iv->init || !isInductionType(iv->type) ||
      !storage.hasSingleUnaliasedWrite(iv))
    return std::nullopt;

  const Expr *upper = exclusiveBound(stmt.cond, *iv);
  if (!upper || !upper->type || upper->type->kind != iv->type->kind)
    return std::nullopt;
  auto step = constantStep(stmt.incr, *iv, target);
  if (!step || *step <= 0)
    return std::nullopt;

  // Only fold target-typed constants or reuse read-only scalar SSA values.
  if (!evaluateIntegerConstant(*iv->init, target).value &&
      storage.needsStorage(directReference(iv->init)))
    return std::nullopt;
  auto bound = evaluateIntegerConstant(*upper, target).value;
  if (bound) {
    if (!finalUpdateFits(*bound, *step))
      return std::nullopt;
  } else if (*step != 1 || storage.needsStorage(directReference(upper))) {
    return std::nullopt;
  }

  if (!hasStructuredBody(stmt.body))
    return std::nullopt;
  return CanonicalLoop{stmt, *iv, *iv->init, *upper, *step};
}
