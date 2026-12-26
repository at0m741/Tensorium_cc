#include "cc1/Basic/DiagnosticIDs.hpp"
#include <cassert>

const DiagnosticInfo &getDiagnosticInfo(DiagnosticID id) {
  static constexpr DiagnosticInfo diagnostics[] = {
#define DIAG(ID, LEVEL, OPTION, DEFAULT, MESSAGE)                              \
  {DiagnosticLevel::LEVEL, OPTION, DEFAULT, MESSAGE},
#include "cc1/Basic/DiagnosticKinds.def"
#undef DIAG
  };
  assert(id < DiagnosticID::Count);
  return diagnostics[static_cast<std::size_t>(id)];
}
