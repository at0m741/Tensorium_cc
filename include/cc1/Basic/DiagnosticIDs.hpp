#pragma once

#include <cstddef>
#include <string_view>

enum class DiagnosticLevel { Note, Warning, Error, Fatal };

enum class DiagnosticID : std::size_t {
#define DIAG(ID, LEVEL, OPTION, DEFAULT, MESSAGE) ID,
#include "cc1/Basic/DiagnosticKinds.def"
#undef DIAG
  Count
};

struct DiagnosticInfo {
  DiagnosticLevel level;
  std::string_view option;
  bool enabledByDefault;
  std::string_view message;
};

const DiagnosticInfo &getDiagnosticInfo(DiagnosticID id);
