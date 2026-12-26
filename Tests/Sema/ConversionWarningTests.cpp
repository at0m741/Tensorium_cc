#include "cc1/Basic/LangOptions.hpp"
#include "cc1/Lex/Lexer.hpp"
#include "cc1/Parse/Parser.hpp"
#include "cc1/Sema/Sema.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
void expect(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

void check(const TargetInfo &target, const std::string &fixture, bool enabled) {
  const std::string path =
      std::string(CC1_CONVERSION_WARNING_SOURCE_DIR) + "/" + fixture + ".c";
  std::ifstream input(path);
  expect(static_cast<bool>(input), "cannot open conversion warning fixture");
  std::string source{std::istreambuf_iterator<char>(input),
                     std::istreambuf_iterator<char>()};
  std::vector<unsigned> expectedLines;
  std::istringstream lines(source);
  std::string line;
  for (unsigned index = 1; std::getline(lines, line); ++index)
    if (enabled && (line.find("/* warn */") != std::string::npos ||
                    (target.sizeofPointer == 8 &&
                     line.find("/* warn64 */") != std::string::npos)))
      expectedLines.push_back(index);

  std::ostringstream output;
  DiagnosticEngine diag(path, source, output, DiagnosticColor::Never);
  WarningOptions warnings;
  expect(warnings.parse(enabled ? "-Wimplicit-int-conversion"
                                : "-Wno-implicit-int-conversion"),
         "conversion warning option was rejected");
  diag.setWarningOptions(warnings);
  auto options = LangOptions::forc99();
  ASTContext ast;
  Lexer lexer(source, path.c_str(), diag, options);
  Parser parser(lexer, ast, diag, target, options);
  auto *unit = parser.parse();
  expect(unit && !diag.hasErrors(), output.str());
  Sema sema(ast, diag, target);
  expect(sema.analyze(*unit) && !diag.hasErrors(), output.str());
  const auto &records = diag.diagnostics();
  expect(records.size() == expectedLines.size() * 2,
         "wrong number of warnings/notes for " + fixture + ":\n" +
             output.str());
  for (size_t i = 0; i < expectedLines.size(); ++i) {
    const auto &warning = records[2 * i];
    const auto &note = records[2 * i + 1];
    expect(warning.id == DiagnosticID::ImplicitIntConversion &&
               warning.level == DiagnosticLevel::Warning &&
               warning.filename == path && warning.line == expectedLines[i] &&
               warning.col > 0 &&
               warning.message.find("[-Wimplicit-int-conversion]") !=
                   std::string::npos &&
               warning.message.find("-bit)") != std::string::npos,
           "missing warning location, option or target widths");
    expect(note.level == DiagnosticLevel::Note &&
               note.message.find("the range [") != std::string::npos &&
               note.message.find("use a wider") != std::string::npos,
           "missing conversion explanation");
  }
  if (fixture == "narrowing" && enabled) {
    expect(output.str().find("from 'long long' (64-bit) to 'int' (32-bit)") !=
                   std::string::npos &&
               output.str().find("[-2147483648, 2147483647]") !=
                   std::string::npos &&
               output.str().find("constant value -1") != std::string::npos &&
               output.str().find("constant value 9223372036854775808") !=
                   std::string::npos &&
               output.str().find("constant value 256") != std::string::npos &&
               output.str().find("[0, 255]") != std::string::npos,
           "missing signed/unsigned range explanation:\n" + output.str());
    for (const char *context :
         {"return", "initializer", "assignment", "argument"})
      expect(output.str().find("implicit " + std::string(context) +
                               " conversion") != std::string::npos,
             "missing conversion context");
  }
}
} // namespace

int main() {
  try {
    for (auto target :
         {TargetInfo::i386(), TargetInfo::x86_64(), TargetInfo::aarch64()})
      for (bool enabled : {true, false}) {
        check(target, "narrowing", enabled);
        check(target, "preserving", enabled);
      }
    std::cout
        << "[PASSED] target-aware integer conversion warnings and notes\n";
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
  return 0;
}
