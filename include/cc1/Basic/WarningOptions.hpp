#pragma once
#include <string_view>

struct WarningOptions {
  bool implicitIntConversion = true;
  bool warningsAsErrors = false;
  bool unusedVariable = false;
  bool unusedParameter = false;
};

// Shared by the frontend and native driver; unknown options remain errors.
inline bool parseWarningOption(std::string_view option,
                               WarningOptions &options) {
  if (option == "-Wimplicit-int-conversion")
    options.implicitIntConversion = true;
  else if (option == "-Wno-implicit-int-conversion")
    options.implicitIntConversion = false;
  else if (option == "-Werror")
    options.warningsAsErrors = true;
  else if (option == "-Wno-error")
    options.warningsAsErrors = false;
  else if (option == "-Wunused-variable")
    options.unusedVariable = true;
  else if (option == "-Wno-unused-variable")
    options.unusedVariable = false;
  else if (option == "-Wunused-parameter")
    options.unusedParameter = true;
  else if (option == "-Wno-unused-parameter")
    options.unusedParameter = false;
  else
    return false;
  return true;
}
