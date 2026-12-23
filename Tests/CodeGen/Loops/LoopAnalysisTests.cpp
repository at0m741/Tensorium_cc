#include "cc1/AST/AST.hpp"
#include "cc1/CodeGen/LocalStorageAnalysis.hpp"
#include "cc1/CodeGen/LoopAnalysis.hpp"
#include "cc1/Frontend/CompilerInstance.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
void expect(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

template <typename Check>
void checkFixture(const std::string &file, const TargetInfo &target,
                  Check check) {
  CompilerInvocation invocation;
  invocation.inputFile = std::string(CC1_TEST_SOURCE_DIR) + "/" + file;
  invocation.action = FrontendAction::CheckSyntax;
  invocation.target = target;
  std::ostringstream output, diagnostics;
  CompilerInstance compiler(invocation, output, diagnostics);
  if (!compiler.execute())
    throw std::runtime_error(file + ": " + diagnostics.str());
  const auto *unit = compiler.getTranslationUnit();
  expect(unit != nullptr, file + ": missing typed AST");

  LocalStorageAnalysis storage;
  unsigned count = 0;
  for (auto *decl : unit->decls) {
    auto *fn = dynamic_cast<const FuncDecl *>(decl);
    if (!fn || !fn->body)
      continue;
    storage.analyze(*fn);
    check(*fn, storage);
    ++count;
  }
  expect(count > 0, file + ": no functions checked");
}

const ForStmt &loopAt(const CompoundStmt &block, size_t index) {
  auto *loop = dynamic_cast<const ForStmt *>(block.items.at(index));
  expect(loop != nullptr, "expected a for statement");
  return *loop;
}

void checkCanonical(const TargetInfo &target) {
  checkFixture("CodeGen/Loops/canonical/bounds.c", target,
               [&](const FuncDecl &fn, const LocalStorageAnalysis &storage) {
                 const auto &stmt = loopAt(*fn.body, fn.body->items.size() - 1);
                 auto loop = analyzeForLoop(stmt, target, storage);
                 expect(loop.has_value(), fn.name + ": missed canonical loop");
                 const auto &cmp = dynamic_cast<const BinaryExpr &>(*stmt.cond);
                 expect(&loop->stmt == &stmt &&
                            &loop->induction == stmt.init.front() &&
                            &loop->lowerBound == loop->induction.init &&
                            &loop->upperBound ==
                                (fn.name == "parameters" ? cmp.lhs : cmp.rhs),
                        fn.name + ": wrong induction variable or bounds");
                 int step = 1;
                 if (fn.name == "stride" || fn.name == "negative_bound" ||
                     fn.name == "last_safe_update")
                   step = 2;
                 if (fn.name == "long_stride")
                   step = 3;
                 if (fn.name == "target_stride")
                   step = target.sizeofLong;
                 expect(loop->step == step, fn.name + ": wrong step");
                 if (fn.name == "kernel") {
                   const auto &pragmas = loop->stmt.pragmas;
                   expect(pragmas.size() == 2 &&
                              pragmas[0].kind == LoopPragmaKind::Analyze &&
                              pragmas[1].kind == LoopPragmaKind::Vectorize &&
                              pragmas[1].resolvedWidth == 8,
                          "lost the folded vector width");
                 }
               });
}

void checkNoncanonical(const TargetInfo &target) {
  for (auto *file : {"noncanonical/headers.c", "noncanonical/body.c"})
    checkFixture(
        std::string("CodeGen/Loops/") + file, target,
        [&](const FuncDecl &fn, const LocalStorageAnalysis &storage) {
          const auto &stmt = loopAt(*fn.body, fn.body->items.size() - 1);
          expect(!analyzeForLoop(stmt, target, storage),
                 fn.name + ": expected fallback to general control flow");
        });
}

void checkPragmas(const TargetInfo &target) {
  checkFixture(
      "Pragmas/valid/scopes.c", target,
      [&](const FuncDecl &fn, const LocalStorageAnalysis &storage) {
        const auto &outer = loopAt(*fn.body, 1);
        const auto &body = dynamic_cast<const CompoundStmt &>(*outer.body);
        auto first = analyzeForLoop(outer, target, storage);
        auto inner = analyzeForLoop(loopAt(body, 0), target, storage);
        auto next = analyzeForLoop(loopAt(*fn.body, 2), target, storage);
        expect(first && inner && next, "missed a nested or adjacent loop");
        expect(first->stmt.pragmas.at(0).kind == LoopPragmaKind::Preserve &&
                   first->stmt.pragmas.at(1).resolvedWidth == 4,
               "wrong outer loop directives");
        expect(inner->stmt.pragmas.at(1).kind == LoopPragmaKind::Vectorize &&
                   !inner->stmt.pragmas.at(1).resolvedWidth,
               "automatic width changed");
        expect(next->stmt.pragmas.empty(),
               "directives leaked into the next loop");
      });
}
} // namespace

int main(int argc, char **argv) {
  try {
    expect(argc == 2, "expected one test group");
    const std::string group = argv[1];
    for (const auto &target : {TargetInfo::i386(), TargetInfo::aarch64()}) {
      if (group == "canonical")
        checkCanonical(target);
      else if (group == "noncanonical")
        checkNoncanonical(target);
      else if (group == "pragmas")
        checkPragmas(target);
      else
        throw std::runtime_error("unknown test group: " + group);
    }
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
