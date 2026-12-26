#pragma once
#include "cc1/Basic/SourceLocation.hpp"
#include "cc1/Basic/WarningOptions.hpp"
#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

enum class DiagnosticColor { Auto, Always, Never };

struct Diagnostic {
  DiagnosticLevel level;
  std::string filename;
  uint32_t line;
  uint32_t col;
  std::string message;
  size_t length;
  std::optional<DiagnosticID> id;
};

class DiagnosticEngine {
public:
  DiagnosticEngine(std::string filename, std::string source,
                   std::ostream &output = std::cerr,
                   DiagnosticColor color = DiagnosticColor::Auto);

  void report(DiagnosticLevel level, SourceLoc loc, const std::string &message,
              size_t length = 1);
  void report(SourceLoc loc, DiagnosticID id,
              std::initializer_list<std::string_view> arguments = {},
              size_t length = 1);
  void addSource(const std::string &filename, const std::string &source);
  void setWarningOptions(WarningOptions options) { _warnings = options; }
  const WarningOptions &warningOptions() const { return _warnings; }
  void error(SourceLoc loc, const std::string &message, size_t length = 1) {
    report(DiagnosticLevel::Error, loc, message, length);
  }
  void warning(SourceLoc loc, const std::string &message, size_t length = 1) {
    report(DiagnosticLevel::Warning, loc, message, length);
  }
  void note(SourceLoc loc, const std::string &message, size_t length = 1) {
    report(DiagnosticLevel::Note, loc, message, length);
  }
  void fatal(SourceLoc loc, const std::string &message, size_t length = 1) {
    report(DiagnosticLevel::Fatal, loc, message, length);
  }

  bool hasErrors() const { return _errorCount != 0; }
  size_t errorCount() const { return _errorCount; }
  const std::vector<Diagnostic> &diagnostics() const { return _diagnostics; }

private:
  void emit(DiagnosticLevel level, SourceLoc loc, std::string message,
            size_t length, std::optional<DiagnosticID> id);
  void render(const Diagnostic &diagnostic);

  std::string _filename;
  std::ostream &_output;
  bool _useColor;
  size_t _errorCount = 0;
  WarningOptions _warnings;
  struct SourceText {
    std::string text;
    std::vector<size_t> lineStarts;
  };
  std::unordered_map<std::string, SourceText> _sources;
  std::vector<Diagnostic> _diagnostics;
};
