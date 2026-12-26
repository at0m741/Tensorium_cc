#include "cc1/Basic/WarningOptions.hpp"
#include <initializer_list>

namespace {
struct WarningGroup {
  std::string_view name;
  std::initializer_list<DiagnosticID> members;
};

constexpr WarningGroup groups[] = {
#define DIAG_GROUP(NAME, ...) {NAME, {__VA_ARGS__}},
#include "cc1/Basic/DiagnosticGroups.def"
#undef DIAG_GROUP
};
} // namespace

bool WarningOptions::parse(std::string_view option) {
  if (option.substr(0, 2) != "-W")
    return false;
  option.remove_prefix(2);
  const bool enable = option.substr(0, 3) != "no-";
  if (!enable)
    option.remove_prefix(3);
  if (option == "error") {
    warningsAsErrors = enable;
    return true;
  }

  const bool severity = option.substr(0, 6) == "error=";
  if (severity)
    option.remove_prefix(6);
  if (option.empty())
    return false;

  auto apply = [&](Rule &rule, bool individual) {
    if (severity)
      rule.asError.set(enable, individual);
    // -Werror=X enables X. -Wno-error=X only changes its severity.
    if (!severity || enable)
      rule.enabled.set(enable, individual);
  };
  for (std::size_t i = 0; i < settings.size(); ++i) {
    if (getDiagnosticInfo(static_cast<DiagnosticID>(i)).option == option) {
      apply(settings[i], true);
      return true;
    }
  }
  for (const auto &group : groups) {
    if (group.name != option)
      continue;
    for (auto id : group.members)
      apply(settings[static_cast<std::size_t>(id)], false);
    return true;
  }
  return false;
}

bool WarningOptions::enabled(DiagnosticID id) const {
  const auto &rule = settings[static_cast<std::size_t>(id)];
  return rule.enabled.value.value_or(getDiagnosticInfo(id).enabledByDefault);
}

bool WarningOptions::treatAsError(std::optional<DiagnosticID> id) const {
  if (!id)
    return warningsAsErrors;
  const auto &rule = settings[static_cast<std::size_t>(*id)];
  return rule.asError.value.value_or(warningsAsErrors);
}

void WarningOptions::appendTo(std::vector<std::string> &arguments) const {
  if (warningsAsErrors)
    arguments.emplace_back("-Werror");
  for (std::size_t i = 0; i < settings.size(); ++i) {
    auto id = static_cast<DiagnosticID>(i);
    auto option = getDiagnosticInfo(id).option;
    if (option.empty())
      continue;
    const auto &rule = settings[i];
    // Forward the effective state. A promotion must never re-enable a
    // diagnostic suppressed by a more specific or later switch.
    if (rule.asError.value == true && enabled(id)) {
      arguments.emplace_back("-Werror=").append(option);
      continue;
    }
    if (rule.enabled.value.has_value())
      arguments.emplace_back(enabled(id) ? "-W" : "-Wno-").append(option);
    if (rule.asError.value == false)
      arguments.emplace_back("-Wno-error=").append(option);
  }
}
