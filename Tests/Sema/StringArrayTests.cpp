#include "cc1/Basic/LangOptions.hpp"
#include "cc1/Lex/Lexer.hpp"
#include "cc1/Parse/Parser.hpp"
#include "cc1/Sema/Sema.hpp"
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
  expect(static_cast<bool>(input), "cannot open string array fixture");
  return {std::istreambuf_iterator<char>(input),
          std::istreambuf_iterator<char>()};
}
void check(TargetInfo target) {
  std::string path =
      std::string(CC1_STRING_ARRAY_TEST_SOURCE_DIR) + "/array_ir.c";
  std::string source = read(path);
  std::ostringstream output;
  DiagnosticEngine diag(path, source, output, DiagnosticColor::Never);
  auto options = LangOptions::forc99();
  ASTContext ast;
  Lexer lexer(source, path.c_str(), diag, options);
  Parser parser(lexer, ast, diag, target, options);
  auto *unit = parser.parse();
  Sema sema(ast, diag, target);
  if (!unit || diag.hasErrors() || !sema.analyze(*unit))
    throw std::runtime_error(output.str());
  unsigned inherited = 0;
  unsigned inferred = 0;
  unsigned initializers = 0;
  for (auto *decl : unit->decls) {
    if (auto *var = dynamic_cast<VarDecl *>(decl)) {
      expect(var->type->isArray() && var->type->elemType->isCharacter(),
             "expected a character array");
      if (var->name == "inherited") {
        ++inherited;
        expect(var->type->arraySize == 8, "lost inherited extern bound");
      }
      if (var->name == "inferred") {
        ++inferred;
        expect(var->type->arraySize == 3,
               "inference did not complete prior declarations");
      }
      if (var->name == "short_text" || var->name == "long_text")
        expect(var->type->arraySize == (var->name == "short_text" ? 2 : 6),
               "typedef bound leaked between variables");
      if (var->name == "exact")
        expect(var->type->arraySize == 5, "exact bound changed");
      if (var->name == "readonly")
        expect(var->type->elemType->quals.isConst, "lost element qualifiers");
      if (var->init) {
        ++initializers;
        auto *literal = dynamic_cast<StringLitExpr *>(var->init);
        expect(literal && literal->type->isArray() && literal->isLval,
               "array initializer decayed to a pointer");
        expect(literal->type->arraySize ==
                   static_cast<int>(literal->val.size() + 1),
               "literal type lost its terminator");
      }
    } else if (auto *alias = dynamic_cast<TypedefDecl *>(decl)) {
      expect(alias->type->arraySize == -1, "completion mutated the typedef");
    }
  }
  expect(inherited == 2 && inferred == 3 && initializers == 8,
         "fixture declarations changed unexpectedly");

  for (const char *name :
       {"array_too_small", "array_local_too_small", "array_embedded_too_small",
        "array_wrong_element", "array_nonliteral", "array_conditional",
        "array_multidimensional", "array_global_const_write",
        "array_local_const_write", "array_inherited_too_small",
        "array_conflicting_completion", "array_local_incomplete"}) {
    std::string invalidPath = std::string(CC1_STRING_ARRAY_TEST_SOURCE_DIR) +
                              "/invalid/" + name + ".c";
    std::string invalidSource = read(invalidPath);
    std::ostringstream errors;
    DiagnosticEngine invalidDiag(invalidPath, invalidSource, errors,
                                 DiagnosticColor::Never);
    ASTContext invalidAst;
    Lexer invalidLexer(invalidSource, invalidPath.c_str(), invalidDiag,
                       options);
    Parser invalidParser(invalidLexer, invalidAst, invalidDiag, target,
                         options);
    auto *invalidUnit = invalidParser.parse();
    expect(invalidUnit && !invalidDiag.hasErrors(),
           "negative fixture failed before semantic analysis");
    Sema invalidSema(invalidAst, invalidDiag, target);
    expect(!invalidSema.analyze(*invalidUnit) && invalidDiag.hasErrors(),
           "invalid array initializer accepted");
  }
}
} // namespace
int main() {
  try {
    check(TargetInfo::i386());
    check(TargetInfo::x86_64());
    check(TargetInfo::aarch64());
    std::cout
        << "[PASSED] string array initialization, completion and diagnostics\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
