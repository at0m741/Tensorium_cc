#pragma once

#include "cc1/Basic/SourceLocation.hpp"

#include <optional>
#include <string_view>

#include <cstdint>
struct Expr;

enum class LoopPragmaKind {
#define TENSORIUM_LOOP_PRAGMA(Name, Spelling) Name,
#include "cc1/Basic/PragmaKinds.def"
#undef TENSORIUM_LOOP_PRAGMA
};

inline constexpr std::string_view loopPragmaName(LoopPragmaKind kind) {
  switch (kind) {
#define TENSORIUM_LOOP_PRAGMA(Name, Spelling)                                  \
  case LoopPragmaKind::Name:                                                   \
    return Spelling;
#include "cc1/Basic/PragmaKinds.def"
#undef TENSORIUM_LOOP_PRAGMA
  }

  return "<unknown>";
}

inline std::optional<LoopPragmaKind> lookupLoopPragma(std::string_view name) {
#define TENSORIUM_LOOP_PRAGMA(Name, Spelling)                                  \
  if (name == Spelling)                                                        \
    return LoopPragmaKind::Name;
#include "cc1/Basic/PragmaKinds.def"
#undef TENSORIUM_LOOP_PRAGMA

  return std::nullopt;
}

struct LoopPragma {
  LoopPragmaKind kind;
  SourceLoc loc;

  Expr *width = nullptr;

  std::optional<std::int64_t> resolvedWidth = std::nullopt;
};
