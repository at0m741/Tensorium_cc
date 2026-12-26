#include "cc1/Basic/Diagnostic.hpp"
#include "cc1/Lex/Lexer.hpp"
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
void check(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

void checkLexError(const std::string &source, const std::string &message,
                   uint32_t line, uint32_t col, const std::string &excerpt) {
  std::ostringstream output;
  DiagnosticEngine diagnostics("test.c", source, output,
                               DiagnosticColor::Never);
  Lexer lexer(source, "test.c", diagnostics);
  const auto tokens = lexer.tokenizeAll();
  check(!tokens.empty() && tokens.back().isError(), "missing ERROR token");
  check(tokens.back().loc.line == line && tokens.back().loc.col == col,
        "incorrect ERROR token location");
  check(diagnostics.hasErrors() && diagnostics.errorCount() == 1,
        "error was not registered exactly once");
  const auto &record = diagnostics.diagnostics().front();
  check(record.message == message && record.line == line && record.col == col,
        "incorrect stored diagnostic");
  const std::string header = "test.c:" + std::to_string(line) + ":" +
                             std::to_string(col) + ": error: " + message + "\n";
  check(output.str() == header + excerpt,
        "incorrect diagnostic:\n" + output.str());
}

void testLocations() {
  checkLexError("int x = @;\n", "unknown character", 1, 9,
                "    1 | int x = @;\n      |         ^\n");
  checkLexError("int x;\n/* comment\nmore", "unterminated block comment", 2, 1,
                "    2 | /* comment\n      | ^~\n");
  checkLexError("/*", "unterminated block comment", 1, 1,
                "    1 | /*\n      | ^~\n");
  checkLexError("/*x", "unterminated block comment", 1, 1,
                "    1 | /*x\n      | ^~\n");
  checkLexError("\"hello\n", "unterminated string literal", 1, 1,
                "    1 | \"hello\n      | ^\n");
  checkLexError("'x", "unterminated character literal", 1, 1,
                "    1 | 'x\n      | ^\n");
  checkLexError("\"a\\q\"", "invalid escape sequence", 1, 3,
                "    1 | \"a\\q\"\n      |   ^~\n");
  checkLexError("'\\q'", "invalid escape sequence", 1, 2,
                "    1 | '\\q'\n      |  ^~\n");
  checkLexError("\t@\r\n", "unknown character", 1, 2,
                "    1 |         @\n      |         ^\n");
}

void testNumbers() {
  checkLexError("0x", "invalid numeric literal", 1, 1,
                "    1 | 0x\n      | ^~\n");
  checkLexError("1e+", "invalid numeric literal", 1, 1,
                "    1 | 1e+\n      | ^~~\n");
  checkLexError("999999999999999999999999999999",
                "numeric literal is out of range", 1, 1,
                "    1 | 999999999999999999999999999999\n"
                "      | ^~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n");
  checkLexError("1e9999", "numeric literal is out of range", 1, 1,
                "    1 | 1e9999\n      | ^~~~~~\n");
  checkLexError("1e-9999", "numeric literal is out of range", 1, 1,
                "    1 | 1e-9999\n      | ^~~~~~~\n");

  std::ostringstream output;
  const std::string source = "/* ok */ .5 1. 1.5 . ... 5e-324";
  DiagnosticEngine diagnostics("test.c", source, output);
  Lexer lexer(source, "test.c", diagnostics);
  const auto tokens = lexer.tokenizeAll();
  check(tokens.size() == 7 && tokens[0].kind == TokenKind::FLOAT_LIT &&
            tokens[0].float_val == 0.5 &&
            tokens[1].kind == TokenKind::FLOAT_LIT &&
            tokens[1].float_val == 1.0 &&
            tokens[2].kind == TokenKind::FLOAT_LIT &&
            tokens[2].float_val == 1.5 && tokens[3].kind == TokenKind::DOT &&
            tokens[4].kind == TokenKind::ELLIPSIS &&
            tokens[5].kind == TokenKind::FLOAT_LIT &&
            tokens[5].float_val == std::numeric_limits<double>::denorm_min() &&
            tokens[6].isEof(),
        "valid floats or punctuation changed");
  check(!diagnostics.hasErrors() && output.str().empty(),
        "valid input produced diagnostics");
}

void testLineComments() {
  {
    const std::string source = "// @ \" ' /* ignored\nint x; // tail\n// final";
    std::ostringstream output;
    DiagnosticEngine diagnostics("test.c", source, output);
    Lexer lexer(source, "test.c", diagnostics);
    const auto tokens = lexer.tokenizeAll();
    check(tokens.size() == 4 && tokens[0].kind == TokenKind::KW_INT &&
              tokens[1].kind == TokenKind::IDENT && tokens[1].text == "x" &&
              tokens[2].kind == TokenKind::SEMICOLON && tokens[3].isEof(),
          "line comments were not skipped");
    check(tokens[0].loc.line == 2 && tokens[0].loc.col == 1,
          "incorrect source position after a line comment");
    check(!diagnostics.hasErrors() && output.str().empty(),
          "comment contents produced diagnostics");
  }
  for (const char *source : {"//", "// comment", "// comment\n"}) {
    std::ostringstream output;
    DiagnosticEngine diagnostics("test.c", source, output);
    Lexer lexer(source, "test.c", diagnostics);
    const auto tokens = lexer.tokenizeAll();
    check(tokens.size() == 1 && tokens[0].isEof() && !diagnostics.hasErrors(),
          "line comment at end of file did not produce EOF");
  }
  {
    const std::string source = "/* block */ // line\r\n  int x;\n";
    std::ostringstream output;
    DiagnosticEngine diagnostics("test.c", source, output);
    Lexer lexer(source, "test.c", diagnostics);
    const auto tokens = lexer.tokenizeAll();
    check(tokens.size() == 4 && tokens[0].kind == TokenKind::KW_INT &&
              tokens[0].loc.line == 2 && tokens[0].loc.col == 3 &&
              !diagnostics.hasErrors(),
          "mixed comments or CRLF positions changed");
  }
  {
    const std::string source = "8 / 2; x /= 2; \"// not a comment\";";
    std::ostringstream output;
    DiagnosticEngine diagnostics("test.c", source, output);
    Lexer lexer(source, "test.c", diagnostics);
    const auto tokens = lexer.tokenizeAll();
    check(tokens.size() == 11 && tokens[1].kind == TokenKind::DIV &&
              tokens[5].kind == TokenKind::DIV_ASSIGN &&
              tokens[8].kind == TokenKind::STRING_LIT &&
              tokens[8].str_val == "// not a comment" &&
              !diagnostics.hasErrors(),
          "division operators or strings were treated as comments");
  }
  {
    std::ostringstream output;
    DiagnosticEngine diagnostics("test.c", "// text", output);
    Lexer lexer("// text", "test.c", diagnostics, LangOptions::forC89());
    check(lexer.next().kind == TokenKind::DIV &&
              lexer.next().kind == TokenKind::DIV,
          "allowLineComments=false was ignored");
  }
}

void testStringEscapes() {
  struct Case {
    const char *source;
    std::string decoded;
  };
  const Case cases[] = {
      {R"c("a\nb")c", "a\nb"},
      {R"c("\t\r\0")c", std::string("\t\r\0", 3)},
      {R"c("\\\"\'")c", "\\\"'"},
      {R"c("plain // text")c", "plain // text"},
      {R"c("")c", ""},
  };
  for (const auto &test : cases) {
    const std::string source = test.source;
    std::ostringstream output;
    DiagnosticEngine diagnostics("test.c", source, output);
    Lexer lexer(source, "test.c", diagnostics);
    const auto tokens = lexer.tokenizeAll();
    check(tokens.size() == 2 && tokens[0].kind == TokenKind::STRING_LIT &&
              tokens[1].isEof(),
          "incorrect string literal token sequence");
    check(tokens[0].str_val == test.decoded, "incorrect decoded string bytes");
    check(tokens[0].text == source.substr(1, source.size() - 2),
          "raw string spelling was not preserved");
    check(!diagnostics.hasErrors() && output.str().empty(),
          "valid string literal produced diagnostics");
  }
}

void testLevelsAndColor() {
  std::ostringstream plain;
  DiagnosticEngine diagnostics("test.c", "x", plain);
  diagnostics.warning({"test.c", 1, 1}, "a warning");
  diagnostics.note({"test.c", 1, 1}, "a note");
  check(!diagnostics.hasErrors(), "warning or note counted as an error");
  diagnostics.error({"test.c", 1, 1}, "an error");
  check(diagnostics.errorCount() == 1 && diagnostics.diagnostics().size() == 3,
        "incorrect diagnostic counts");
  diagnostics.fatal({}, "a fatal error");
  check(diagnostics.errorCount() == 2 &&
            plain.str().find("fatal error: a fatal error") != std::string::npos,
        "fatal diagnostic was not counted or rendered");
  check(plain.str().find("warning: a warning") != std::string::npos &&
            plain.str().find("note: a note") != std::string::npos &&
            plain.str().find("\033[") == std::string::npos,
        "auto color should be disabled for an injected stream");

  std::ostringstream colored;
  DiagnosticEngine forced("test.c", "@", colored, DiagnosticColor::Always);
  forced.error({"test.c", 1, 1}, "unknown character");
  check(colored.str().find("\033[1;31merror: ") != std::string::npos &&
            colored.str().find("\033[1;32m^\033[0m") != std::string::npos,
        "forced error or caret color is missing");
}

void testWarningIDs() {
  std::ostringstream stream;
  DiagnosticEngine engine("test.c", "local", stream, DiagnosticColor::Never);
  const SourceLoc loc{"test.c", 1, 1};
  engine.report(loc, DiagnosticID::UnusedVariable, {"local"}, 5);
  check(engine.diagnostics().empty() && stream.str().empty(),
        "disabled warning produced a diagnostic");

  WarningOptions options;
  check(options.parse("-Wall") && options.parse("-Werror"),
        "failed to enable warning group");
  engine.setWarningOptions(options);
  engine.report(loc, DiagnosticID::UnusedVariable, {"local"}, 5);
  check(engine.errorCount() == 1 && engine.diagnostics().size() == 1,
        "promoted warning was not counted exactly once");
  const auto &record = engine.diagnostics().front();
  check(record.id == DiagnosticID::UnusedVariable &&
            record.level == DiagnosticLevel::Error && record.length == 5 &&
            record.message == "unused variable 'local' [-Wunused-variable]",
        "promotion lost diagnostic metadata");

  engine.report(loc, DiagnosticID::PreprocessorWarning, {"#warning %0"});
  check(engine.diagnostics().back().message == "#warning %0" &&
            engine.errorCount() == 2,
        "preprocessor warning text or severity changed");
}

void testRenderingBounds() {
  std::ostringstream output;
  DiagnosticEngine diagnostics("test.c", "x\n", output, DiagnosticColor::Never);
  diagnostics.error({"test.c", 1, 1}, "long range", 100);
  diagnostics.error({"test.c", 2, 1}, "at end of file");
  diagnostics.error({}, "without a source location");
  diagnostics.error({"other.c", 1, 1}, "another file");
  check(output.str() ==
            "test.c:1:1: error: long range\n    1 | x\n      | ^\n"
            "test.c:2:1: error: at end of file\n    2 | \n      | ^\n"
            "test.c: error: without a source location\n"
            "other.c:1:1: error: another file\n",
        "range clipping or missing source handling failed");
}

void testPeek() {
  std::ostringstream output;
  DiagnosticEngine diagnostics("test.c", "@", output);
  Lexer lexer("@", "test.c", diagnostics);
  check(lexer.peek().isError() && lexer.peek().isError() &&
            lexer.next().isError(),
        "peek did not preserve the error token");
  check(diagnostics.errorCount() == 1 && lexer.next().isEof(),
        "peek emitted a duplicate diagnostic");
}
} // namespace

int main() {
  try {
    testLocations();
    testNumbers();
    testLineComments();
    testStringEscapes();
    testLevelsAndColor();
    testWarningIDs();
    testRenderingBounds();
    testPeek();
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}
