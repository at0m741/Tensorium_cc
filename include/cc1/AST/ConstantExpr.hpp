#pragma once
#include <cstdint>
#include <optional>

struct Expr;
struct TargetInfo;

struct IntegerConstant {
  std::uint64_t bits;
  unsigned bitWidth;
  bool isUnsigned;
  std::optional<std::int64_t> asInt64() const;
};

enum class ConstantEvalError {
  None,
  NotConstant,
  Unsupported,
  SignedOverflow,
  DivisionByZero,
  InvalidShift
};

struct IntegerConstantResult {
  std::optional<IntegerConstant> value;
  ConstantEvalError error = ConstantEvalError::NotConstant;
};

// Evaluate a typed AST using target widths, independently of MLIR.
// Supports integer operators and lazy logical/conditional evaluation.
// Unsupported expressions never silently become zero.
IntegerConstantResult evaluateIntegerConstant(const Expr &expr,
                                              const TargetInfo &target);
