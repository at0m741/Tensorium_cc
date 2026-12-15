#pragma once

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

struct Expr;
struct Type;
struct VarDecl;
struct StringLitExpr;
struct TargetInfo;

struct AddressConstant {
  // The AST owns both kinds of static-storage objects. No IR symbol is needed.
  std::variant<const VarDecl *, const StringLitExpr *> base;
  const Type *pointeeType;
  // Typed GEP path: object offset, then one index per array dimension.
  // An empty path denotes the start of the complete object.
  std::vector<std::int64_t> indices;
  bool explicitPointerCast = false;
  // Residual displacement within the last element of the typed path.
  std::int64_t byteOffset = 0;

  const VarDecl *getObject() const {
    auto *object = std::get_if<const VarDecl *>(&base);
    return object ? *object : nullptr;
  }
  const StringLitExpr *getStringLiteral() const {
    auto *literal = std::get_if<const StringLitExpr *>(&base);
    return literal ? *literal : nullptr;
  }
};

enum class AddressConstantError {
  None,
  NotConstant,
  InvalidOffset,
  OutOfBounds
};

struct AddressConstantResult {
  std::optional<AddressConstant> value;
  AddressConstantError error = AddressConstantError::NotConstant;
  const Expr *errorExpr = nullptr;
};

// Requires a typed AST. Pointer-valued object reads are not address constants.
// Roots may be file-scope objects or string literals with static storage.
AddressConstantResult evaluateAddressConstant(const Expr &expr,
                                              const TargetInfo &target);
