#pragma once
#include "cc1/AST/ASTContext.hpp"
#include "cc1/AST/ConstantExpr.hpp"
#include "cc1/Basic/Diagnostic.hpp"
#include "cc1/Basic/TargetInfo.hpp"
#include "cc1/Sema/SymbolTable.hpp"
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <unordered_set>

// A successful run annotates every expression and resolves every identifier.
// Inserted conversions belong to ASTContext and outlive this analyzer.
class Sema {
public:
  Sema(ASTContext &ast, DiagnosticEngine &diagnostics, const TargetInfo &target)
      : ast(ast), types(ast.getTypes()), diag(diagnostics), target(target) {}
  bool analyze(TranslationUnit &unit);

private:
  ASTContext &ast;
  TypePool &types;
  DiagnosticEngine &diag;
  const TargetInfo &target;
  SymbolTable symbols;
  std::unordered_set<Decl *> resolvedTags;
  std::unordered_set<RecordDecl *> definingRecords;
  std::unordered_map<Decl *, FuncDecl *> definitions;
  std::unordered_map<const Decl *, const VarDecl *> globalObjectDefinitions;
  std::unordered_map<const Decl *, std::vector<VarDecl *>> arrayDeclarations;
  FuncDecl *currentFunction = nullptr;
  unsigned loopDepth = 0;
  struct SwitchContext {
    SwitchStmt *stmt;
    std::unordered_map<std::uint64_t, CaseStmt *> values;
    DefaultStmt *defaultLabel = nullptr;
  };
  SwitchContext *currentSwitch = nullptr;
  unsigned unevaluatedDepth = 0;

  bool declare(Decl *decl, bool global, Scope *parameters = nullptr);
  bool initialize(VarDecl *var);
  bool initializeScalar(Expr *&initializer, Type *type);
  void completeArray(VarDecl *var, int size);
  void analyzeFunction(FuncDecl *fn, Scope parameters);
  void analyzeBlock(CompoundStmt *block, bool nested = true);
  void analyzeNode(Node *node);
  void analyzeLoopPragmas(ForStmt &stmt);
  void analyzeVectorizePragma(LoopPragma &pragma);
  void analyzeSwitch(SwitchStmt *stmt);
  void analyzeCase(CaseStmt *label);
  void analyzeDefault(DefaultStmt *label);
  Type *analyzeExpr(Expr *&expr);
  Type *analyzeUnary(UnaryExpr *expr);
  Type *analyzeBinary(BinaryExpr *expr);
  Type *binaryType(BinaryOp op, Expr *&lhs, Expr *&rhs, SourceLoc loc);
  Type *analyzeConditional(TernaryExpr *expr);
  Type *normalizeType(Type *type, SourceLoc loc, Scope *parameters = nullptr,
                      FuncDecl *function = nullptr);
  Type *resolveTag(Type *type, SourceLoc loc, bool standalone);
  bool checkRecordBody(RecordDecl &record);
  bool checkEnumBody(EnumDecl &decl);
  bool checkArrayBound(Type &array);
  std::optional<IntegerConstant>
  checkIntegerConstant(Expr *&expr, const char *context,
                       Type *destination = nullptr);
  std::optional<std::int64_t> requireIntegerConstant(Expr *&expr,
                                                     const char *context);
  bool validateType(Type *type, SourceLoc loc);
  bool compatible(Type *a, Type *b, bool ignoreQuals = false) const;
  bool pointerConvertible(Type *to, Type *from) const;
  Type *commonPointer(Type *a, Type *b, bool allowVoid);
  bool nullConstant(const Expr *expr) const;
  bool modifiable(const Expr *expr) const;
  bool objectPointer(Type *type) const;
  Type *unqualified(Type *type);
  Type *promoted(Type *type);
  Type *usualArithmetic(Type *a, Type *b);
  Type *sizeType(bool isSigned = false);
  Type *integerLiteralType(const IntLitExpr *expr);
  void cast(Expr *&expr, Type *to, ImplicitCastKind kind);
  Type *value(Expr *&expr);
  bool convert(Expr *&expr, Type *to, const std::string &context);
  void diagnoseIntegerConversion(const Expr &expr, Type *from, Type *to,
                                 const std::string &context);
  void defaultPromote(Expr *&expr);
  Type *fail(SourceLoc loc, const std::string &message);
};
