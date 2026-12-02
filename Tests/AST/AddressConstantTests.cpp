#include "cc1/AST/AddressConstant.hpp"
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
void expect(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}
std::string read(const std::string &path) {
  std::ifstream input(path);
  expect(static_cast<bool>(input), "cannot open fixture: " + path);
  return {std::istreambuf_iterator<char>(input),
          std::istreambuf_iterator<char>()};
}
struct Fixture {
  std::string path;
  std::string source;
  std::ostringstream output;
  DiagnosticEngine diag;
  LangOptions options = LangOptions::forc99();
  TargetInfo target;
  ASTContext ast;
  Lexer lexer;
  Parser parser;
  TranslationUnit *unit;
  Sema sema;
  Fixture(const char *file, TargetInfo selected)
      : path(std::string(CC1_ADDRESS_TEST_SOURCE_DIR) + "/" + file),
        source(read(path)), diag(path, source, output, DiagnosticColor::Never),
        target(selected), lexer(source, path.c_str(), diag, options),
        parser(lexer, ast, diag, target, options), unit(parser.parse()),
        sema(ast, diag, target) {
    if (!unit || diag.hasErrors() || !sema.analyze(*unit))
      throw std::runtime_error(output.str());
  }
  const VarDecl &variable(const char *name) const {
    for (auto *decl : unit->decls)
      if (auto *var = dynamic_cast<VarDecl *>(decl))
        if (var->name == name)
          return *var;
    throw std::runtime_error(std::string("missing variable: ") + name);
  }
  AddressConstant evaluate(const char *name) const {
    const auto &var = variable(name);
    expect(var.init != nullptr, "missing initializer");
    auto result = evaluateAddressConstant(*var.init, target);
    expect(result.value.has_value(),
           std::string(name) + ": address evaluation failed");
    expect(result.error == AddressConstantError::None && !result.errorExpr,
           std::string(name) + ": successful result retained an error");
    return *result.value;
  }
};
void check(TargetInfo target) {
  Fixture valid("valid.c", target);
  auto scalar = valid.evaluate("object_address");
  expect(scalar.getObject() == &valid.variable("object") &&
             !scalar.getStringLiteral() && scalar.indices.empty(),
         "global object root changed");
  auto array = valid.evaluate("array_address");
  expect(array.getObject() == &valid.variable("array") &&
             array.indices == std::vector<std::int64_t>({0, 2}),
         "global array path changed");
  struct Case {
    const char *name;
    std::int64_t index;
  };
  const Case elements[] = {{"literal", 0},
                           {"offset", 2},
                           {"terminator", 5},
                           {"one_past", 6},
                           {"empty", 0},
                           {"empty_past", 1},
                           {"embedded", 2},
                           {"erased", 1},
                           {"rewind", 0},
                           {"swapped", 2},
                           {"cancel_dereference", 6}};
  for (auto test : elements) {
    auto result = valid.evaluate(test.name);
    auto *literal = result.getStringLiteral();
    expect(literal && !result.getObject(),
           std::string(test.name) + ": missing literal root");
    expect(result.indices == std::vector<std::int64_t>({0, test.index}),
           std::string(test.name) + ": incorrect element path");
    expect(result.pointeeType == literal->type->elemType &&
               result.pointeeType->kind == Type::CHAR,
           std::string(test.name) + ": lost original element type");
    expect(valid.evaluate(test.name).getStringLiteral() == literal,
           "literal identity was not preserved");
  }
  // The returned root is the original AST node, including embedded zero bytes.
  const auto *embedded = valid.evaluate("embedded").getStringLiteral();
  expect(embedded->val == std::string("A\0B", 3) &&
             embedded->type->arraySize == 4,
         "embedded zero changed the literal extent");
  auto whole = valid.evaluate("whole");
  expect(whole.getStringLiteral() && whole.indices.empty() &&
             whole.pointeeType == whole.getStringLiteral()->type,
         "address of the complete literal lost its array type");
  auto wholePast = valid.evaluate("whole_past");
  expect(wholePast.indices == std::vector<std::int64_t>({1}) &&
             wholePast.pointeeType->isArray(),
         "incorrect whole-array one-past path");
  expect(valid.evaluate("literal").getStringLiteral() !=
             valid.evaluate("same_contents").getStringLiteral(),
         "distinct occurrences were conflated");

  Fixture invalid("invalid.c", target);
  for (const char *name :
       {"before_start", "after_end", "empty_after_end", "embedded_after_end",
        "intermediate_escape", "whole_before", "whole_after", "whole_one_past",
        "huge_count", "invalid_count", "overflow_count", "pointer_read",
        "function_call"}) {
    const auto &var = invalid.variable(name);
    auto result = evaluateAddressConstant(*var.init, target);
    auto expected = std::string(name) == "invalid_count" ||
                            std::string(name) == "overflow_count"
                        ? AddressConstantError::InvalidOffset
                    : std::string(name) == "pointer_read" ||
                            std::string(name) == "function_call"
                        ? AddressConstantError::NotConstant
                        : AddressConstantError::OutOfBounds;
    expect(!result.value && result.error == expected && result.errorExpr,
           std::string(name) +
               ": incorrect rejection or missing error expression");
  }
}
} // namespace
int main() {
  try {
    check(TargetInfo::i386());
    check(TargetInfo::x86_64());
    check(TargetInfo::aarch64());
    std::cout << "[PASSED] static object and string address evaluation\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
}
