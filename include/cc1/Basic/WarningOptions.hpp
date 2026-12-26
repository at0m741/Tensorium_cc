#pragma once

#include "cc1/Basic/DiagnosticIDs.hpp"
#include <array>
#include <string>
#include <vector>

class WarningOptions {
public:
  bool parse(std::string_view option);
  bool enabled(DiagnosticID id) const;
  void appendTo(std::vector<std::string> &arguments) const;

  bool warningsAsErrors = false;

private:
  enum class Setting { Default, GroupOn, GroupOff, On, Off };
  std::array<Setting, static_cast<std::size_t>(DiagnosticID::Count)> settings{};
};
