#include "cc1/Lex/Lexer.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace {
void expect(bool condition, const char *message) {
  if (!condition)
    throw std::runtime_error(message);
}
std::string read(const std::string &path) {
  std::ifstream input(path);
  expect(static_cast<bool>(input), "cannot open literal lexer fixture");
  return {std::istreambuf_iterator<char>(input),
          std::istreambuf_iterator<char>()};
}
void rejects(const char *file, const char *message) {
  std::string path =
      std::string(CC1_LITERAL_TEST_SOURCE_DIR) + "/invalid/" + file + ".c";
  std::string source = read(path);
  std::ostringstream output;
  DiagnosticEngine diagnostics(path, source, output, DiagnosticColor::Never);
  Lexer lexer(source, path.c_str(), diagnostics);
  auto tokens = lexer.tokenizeAll();
  expect(!tokens.empty() && tokens.back().isError(),
         "expected a lexical rejection");
  expect(diagnostics.errorCount() == 1, "literal error must be reported once");
  expect(output.str().find(message) != std::string::npos,
         "incorrect literal diagnostic");
}
void validBytes() {
  std::string path = std::string(CC1_LITERAL_TEST_SOURCE_DIR) + "/tokens.c";
  std::string source = read(path);
  std::ostringstream output;
  DiagnosticEngine diagnostics(path, source, output, DiagnosticColor::Never);
  Lexer lexer(source, path.c_str(), diagnostics);
  auto tokens = lexer.tokenizeAll();
  expect(!diagnostics.hasErrors() && tokens.size() == 9,
         "literal tokens failed to decode");
  const unsigned expected[] = {65, 10, 0, 65, 255};
  for (unsigned i = 0; i < 5; ++i)
    expect(tokens[i].kind == TokenKind::CHAR_LIT &&
               static_cast<unsigned char>(tokens[i].char_val) == expected[i],
           "incorrect character byte");
  expect(tokens[5].str_val == std::string("A\0B", 3), "embedded zero was lost");
  expect(tokens[6].str_val == std::string("\a\b\f\n\r\t\v\\\"\'?", 11),
         "incorrect simple escapes");
  expect(tokens[7].str_val == std::string("AB\xff", 3),
         "incorrect numeric escapes");
}
} // namespace
int main() {
  try {
    validBytes();
    rejects("hex_empty", "hex escape requires at least one hexadecimal digit");
    for (const char *name :
         {"hex_overflow", "hex_long_overflow", "octal_overflow"})
      rejects(name, "escape sequence is out of range for an 8-bit character");
    rejects("unknown_escape", "invalid escape sequence");
    rejects("empty_character", "empty character literal");
    std::cout << "[PASSED] literal byte decoding and diagnostics\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
