#pragma once

#include "cc1/Basic/Diagnostic.hpp"
#include "cc1/Basic/LangOptions.hpp"
#include "cc1/Basic/TargetInfo.hpp"
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

enum class FrontendAction {
  CheckSyntax,
  Preprocess,
  DumpTokens,
  DumpAST,
  DumpSema,
  EmitMLIR
};

struct CompilerInvocation {
  std::string inputFile;
  FrontendAction action = FrontendAction::CheckSyntax;
  std::string optimization = "-O0";
  DiagnosticColor diagnosticColor = DiagnosticColor::Auto;
  WarningOptions warningOptions;
  LangOptions langOptions = LangOptions::forc99();
  std::vector<std::string> includeDirs;
  std::vector<std::string> systemIncludeDirs;
  std::string sysroot;
  bool noStdInc = false;
  std::optional<TargetInfo> target;
  std::string macroDirectives;
};

bool parseCompilerInvocation(int argc, char **argv,
                             CompilerInvocation &invocation,
                             std::ostream &diagnosticOutput);
