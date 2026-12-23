#pragma once

#include <cstdint>
#include <optional>

struct Expr;
struct ForStmt;
class LocalStorageAnalysis;
struct TargetInfo;
struct VarDecl;

// Non-owning view of a typed, ascending C loop. The original statement keeps
// the body and all pragmas, including widths resolved by Sema.
struct CanonicalLoop {
  const ForStmt &stmt;
  const VarDecl &induction;
  const Expr &lowerBound;
  const Expr &upperBound; // Exclusive.
  std::int64_t step;
};

// Run after Sema with storage information for the enclosing function.
// Recognition alone makes no claim about memory dependencies between
// iterations.
std::optional<CanonicalLoop>
analyzeForLoop(const ForStmt &stmt, const TargetInfo &target,
               const LocalStorageAnalysis &storage);
