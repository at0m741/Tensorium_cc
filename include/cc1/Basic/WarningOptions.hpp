#pragma once
#include <string_view>

struct WarningOptions {
  bool implicitIntConversion = true;
};

// Shared by the frontend and native driver; unknown options remain errors.
inline bool parseWarningOption(std::string_view option,
                               WarningOptions &options) {
  if (option == "-Wimplicit-int-conversion")
    options.implicitIntConversion = true;
  else if (option == "-Wno-implicit-int-conversion")
    options.implicitIntConversion = false;
  else
    return false;
  return true;
}
