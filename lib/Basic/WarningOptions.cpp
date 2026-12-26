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
  if (option.empty())
    return false;
  if (option == "error") {
    warningsAsErrors = enable;
    return true;
  }

  for (std::size_t i = 0; i < settings.size(); ++i) {
    if (getDiagnosticInfo(static_cast<DiagnosticID>(i)).option == option) {
      settings[i] = enable ? Setting::On : Setting::Off;
      return true;
    }
  }
  for (const auto &group : groups) {
    if (group.name != option)
      continue;
    for (auto id : group.members) {
      auto &setting = settings[static_cast<std::size_t>(id)];
      // Explicit switches take precedence regardless of argument order.
      if (setting != Setting::On && setting != Setting::Off)
        setting = enable ? Setting::GroupOn : Setting::GroupOff;
    }
    return true;
  }
  return false;
}

bool WarningOptions::enabled(DiagnosticID id) const {
  auto setting = settings[static_cast<std::size_t>(id)];
  if (setting == Setting::Default)
    return getDiagnosticInfo(id).enabledByDefault;
  return setting == Setting::On || setting == Setting::GroupOn;
}

void WarningOptions::appendTo(std::vector<std::string> &arguments) const {
  for (std::size_t i = 0; i < settings.size(); ++i) {
    auto id = static_cast<DiagnosticID>(i);
    auto option = getDiagnosticInfo(id).option;
    if (!option.empty() && settings[i] != Setting::Default)
      arguments.push_back(
          std::string(enabled(id) ? "-W" : "-Wno-").append(option));
  }
  if (warningsAsErrors)
    arguments.emplace_back("-Werror");
}
