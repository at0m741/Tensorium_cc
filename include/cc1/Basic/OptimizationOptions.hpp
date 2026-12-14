#pragma once

#include <string_view>

inline bool isOptimizationOption(std::string_view option) {
  return option == "-O0" || option == "-O1" || option == "-O2" ||
         option == "-O3" || option == "-Os" || option == "-Oz";
}
