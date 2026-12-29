#include "cc1/AST/ASTDump.hpp"
#include "cc1/AST/ConstantExpr.hpp"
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
  expect(static_cast<bool>(input), "cannot open initializer fixture");
  return {std::istreambuf_iterator<char>(input),
          std::istreambuf_iterator<char>()};
}
void check(TargetInfo target) {
  std::string path = std::string(CC1_INIT_LIST_SOURCE_DIR) + "/ir.c";
  std::string source = read(path);
  std::ostringstream errors;
  DiagnosticEngine diag(path, source, errors, DiagnosticColor::Never);
  auto options = LangOptions::forc99();
  ASTContext ast;
  Lexer lexer(source, path.c_str(), diag, options);
  Parser parser(lexer, ast, diag, target, options);
  auto *unit = parser.parse();
  Sema sema(ast, diag, target);
  if (!unit || diag.hasErrors() || !sema.analyze(*unit))
    throw std::runtime_error(errors.str());
  unsigned inherited = 0;
  unsigned inferred = 0;
  unsigned lists = 0;
  for (auto *decl : unit->decls) {
    auto *var = dynamic_cast<VarDecl *>(decl);
    if (!var)
      continue;
    if (var->name == "inherited") {
      ++inherited;
      expect(var->type->arraySize == 8, "lost inherited bound");
    }
    if (var->name == "inferred") {
      ++inferred;
      expect(var->type->arraySize == 3,
             "inferred bound did not complete prior declarations");
    }
    if (!var->init)
      continue;
    auto *list = dynamic_cast<InitListExpr *>(var->init);
    expect(list && list->type == var->type && !list->isLval,
           "typed initializer list was not retained");
    ++lists;
    if (var->type->isArray()) {
      for (auto *element : list->elements)
        expect(element->type->kind == var->type->elemType->kind,
               "element was not converted to destination type");
      if (var->name == "bytes") {
        auto first = evaluateIntegerConstant(*list->elements[0], target);
        auto second = evaluateIntegerConstant(*list->elements[1], target);
        expect(first.value && second.value && first.value->bits == 1 &&
                   second.value->bits == 255,
               "narrow unsigned conversions were lost");
      }
    } else if (var->name == "scalar") {
      auto constant = evaluateIntegerConstant(*var->init, target);
      expect(constant.value && constant.value->bits == 42,
             "scalar brace constant failed");
    }
  }
  expect(inherited == 2 && inferred == 2 && lists == 13,
         "fixture declarations changed");
  std::ostringstream dump;
  dumpAST(unit, dump, 0, true);
  expect(dump.str().find("InitListExpr") != std::string::npos &&
             dump.str().find("<untyped>") == std::string::npos,
         "typed AST dump lost initializer lists or contains untyped nodes");
  const char *invalid[] = {
      "excess_global",   "excess_local",     "empty",
      "designated",      "multidimensional", "pointer_array",
      "floating_excess", "wrong_element",    "scalar_excess",
      "nested_scalar",   "missing_brace",    "missing_element",
      "conflicting",     "inherited_excess", "const_write",
      "self_sizeof",     "local_self_sizeof"};
  for (const char *name : invalid) {
    std::string invalidPath =
        std::string(CC1_INIT_LIST_SOURCE_DIR) + "/invalid/" + name + ".c";
    std::string invalidSource = read(invalidPath);
    std::ostringstream output;
    DiagnosticEngine invalidDiag(invalidPath, invalidSource, output,
                                 DiagnosticColor::Never);
    ASTContext invalidAst;
    Lexer invalidLexer(invalidSource, invalidPath.c_str(), invalidDiag,
                       options);
    Parser invalidParser(invalidLexer, invalidAst, invalidDiag, target,
                         options);
    auto *invalidUnit = invalidParser.parse();
    bool accepted = false;
    if (invalidUnit && !invalidDiag.hasErrors()) {
      Sema invalidSema(invalidAst, invalidDiag, target);
      accepted = invalidSema.analyze(*invalidUnit);
    }
    expect(!accepted && invalidDiag.hasErrors(),
           "invalid initializer was accepted");
    expect(output.str().find(invalidPath + ":") != std::string::npos,
           "initializer diagnostic lost its file location");
  }
}
} // namespace
int main() {
  try {
    check(TargetInfo::i386());
    check(TargetInfo::x86_64());
    check(TargetInfo::aarch64());
    std::cout
        << "[PASSED] initializer parsing, types, inference and diagnostics\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
