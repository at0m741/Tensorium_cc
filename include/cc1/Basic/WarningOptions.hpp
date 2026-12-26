#pragma once

#include "cc1/Basic/DiagnosticIDs.hpp"
#include <array>
#include <optional>
#include <string>
#include <vector>

class WarningOptions {
public:
  bool parse(std::string_view option);
  bool enabled(DiagnosticID id) const;
  bool treatAsError(std::optional<DiagnosticID> id) const;
  void appendTo(std::vector<std::string> &arguments) const;

private:
  bool warningsAsErrors = false;

  struct Setting {
    std::optional<bool> value;
    bool individual = false;

    void set(bool on, bool specific) {
      if (individual && !specific)
        return;
      value = on;
      individual = specific;
    }
  };
  struct Rule {
    Setting enabled;
    Setting asError;
  };
  std::array<Rule, static_cast<std::size_t>(DiagnosticID::Count)> settings{};
};
