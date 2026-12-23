#include "cc1/AST/Pragma.hpp"
#include "cc1/Sema/Sema.hpp"

#include <string>
#include <unordered_map>

void Sema::analyzeVectorizePragma(LoopPragma &pragma) {
  pragma.resolvedWidth.reset();

  if (!pragma.width)
    return;

  auto width = requireIntegerConstant(pragma.width, "vectorization width");

  if (!width)
    return;

  if (*width <= 0) {
    fail(pragma.width->loc, "vectorization width must be positive");
    return;
  }

  pragma.resolvedWidth = *width;
}

void Sema::analyzeLoopPragmas(ForStmt &stmt) {
  if (stmt.pragmas.empty())
    return;

  std::unordered_map<LoopPragmaKind, SourceLoc> seen;

  for (auto &pragma : stmt.pragmas) {
    auto [previous, inserted] = seen.emplace(pragma.kind, pragma.loc);

    if (!inserted) {
      fail(pragma.loc, "duplicate Tensorium loop directive '" +
                           std::string(loopPragmaName(pragma.kind)) + "'");

      diag.note(previous->second, "previous directive is here");

      continue;
    }

    switch (pragma.kind) {
    case LoopPragmaKind::Analyze:
    case LoopPragmaKind::Preserve:
      break;

    case LoopPragmaKind::Vectorize:
      analyzeVectorizePragma(pragma);
      break;
    }
  }
}
