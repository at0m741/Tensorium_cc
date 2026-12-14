#pragma once
#include "cc1/Frontend/CompilerInvocation.hpp"

struct SystemHeaders {
  std::vector<std::string> directories;
  std::string predefines;
};

SystemHeaders getSystemHeaders(const CompilerInvocation &invocation,
                               const TargetInfo &target);
