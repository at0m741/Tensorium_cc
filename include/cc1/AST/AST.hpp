#pragma once
#include "cc1/AST/Pragma.hpp"
#include "cc1/Basic/SourceLocation.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct Type;
struct Decl;
struct Expr;
struct stmt;
struct RecordDecl;
struct FieldDecl;

struct Node {
  SourceLoc loc;
  virtual ~Node() = default;
};

struct Expr : Node {
  Type *type = nullptr;
  bool isLval = false;
};

// Type copies made while parsing a typedef share its original bound.
struct ArrayBound : Node {
  Expr *expr = nullptr;
  int size = -1;
};

struct IntLitExpr : Expr {
  unsigned long long val;
  std::string spelling;
};
struct FloatLitExpr : Expr {
  double val;
  std::string spelling;
};
struct CharLitExpr : Expr {
  char val;
  // Match the compiler's signed 8-bit plain-char convention on every host.
  int value() const {
    auto byte = static_cast<unsigned char>(val);
    return byte < 128 ? byte : static_cast<int>(byte) - 256;
  }
};
struct StringLitExpr : Expr {
  std::string val;
};

// Used only in declaration initializers, not as a C expression.
struct InitListExpr : Expr {
  std::vector<Expr *> elements;
};

struct IdentExpr : Expr {
  std::string name;
  Decl *decl = nullptr;
};

enum class UnaryOp {
  NEG,
  NOT,
  BITNOT,
  DEREF,
  ADDR,
  PRE_INC,
  PRE_DEC,
  POST_INC,
  POST_DEC,
  POS,
};

enum class BinaryOp {
  ADD,
  SUB,
  MUL,
  DIV,
  MOD,

  AND,
  OR,
  BITAND,
  BITOR,
  BITXOR,
  LSHIFT,
  RSHIFT,

  EQ,
  NEQ,
  LT,
  GT,
  LEQ,
  GEQ,

  ASSIGN,
  ADD_ASSIGN,
  SUB_ASSIGN,
  MUL_ASSIGN,
  DIV_ASSIGN,
  MOD_ASSIGN,

  AND_ASSIGN,
  OR_ASSIGN,
  XOR_ASSIGN,
  LSHIFT_ASSIGN,
  RSHIFT_ASSIGN,
  COMMA,
};

struct BinaryExpr : Expr {
  BinaryOp op;
  Expr *lhs = nullptr;
  Expr *rhs = nullptr;
  // Compound assignments calculate in this type, then store in lhs->type.
  Type *computationType = nullptr;

  bool isComparison() const { return op >= BinaryOp::EQ && op <= BinaryOp::GEQ; }
};

struct UnaryExpr : Expr {
  UnaryOp op;
  Expr *operand = nullptr;
};

struct TernaryExpr : Expr {
  Expr *cond = nullptr;
  Expr *then = nullptr;
  Expr *els = nullptr;
};

struct CallExpr : Expr {
  Expr *callee = nullptr;
  std::vector<Expr *> args;
};

struct CastExpr : Expr {
  Type *toType = nullptr;
  Expr *operand = nullptr;
};

enum class ImplicitCastKind {
  LValueToRValue,
  ArrayToPointer,
  FunctionToPointer,
  Arithmetic,
  Pointer,
  NullToPointer,
  DefaultArgumentPromotion,
};

struct ImplicitCastExpr : Expr {
  ImplicitCastKind kind;
  Expr *operand = nullptr;
};

struct SizeofExpr : Expr {
  bool ofType = false;
  Type *operandType = nullptr;
  Expr *expr = nullptr;
};

struct MemberExpr : Expr {
  Expr *base = nullptr;
  std::string member;
  bool arrow = false;
  FieldDecl *field = nullptr;
};

struct IndexExpr : Expr {
  Expr *base = nullptr;
  Expr *index = nullptr;
};

struct Stmt : Node {};

struct ExprStmt : Stmt {
  Expr *expr = nullptr;
};
struct BreakStmt : Stmt {};
struct ContinueStmt : Stmt {};

struct CompoundStmt : Stmt {
  std::vector<Node *> items;
};

struct IfStmt : Stmt {
  Expr *cond = nullptr;
  Stmt *then = nullptr;
  Stmt *els = nullptr;
};

struct WhileStmt : Stmt {
  Expr *cond = nullptr;
  Stmt *body = nullptr;
};

struct DoWhileStmt : Stmt {
  Stmt *body = nullptr;
  Expr *cond = nullptr;
};

struct ForStmt : Stmt {
  std::vector<LoopPragma> pragmas;
  std::vector<Node *> init;
  Expr *cond = nullptr;
  Expr *incr = nullptr;
  Stmt *body = nullptr;
};

struct ReturnStmt : Stmt {
  Expr *value = nullptr;
};

struct GotoStmt : Stmt {
  std::string label;
};

struct LabelStmt : Stmt {
  std::string label;
  Stmt *stmt = nullptr;
};

struct SwitchLabel : Stmt {
  Stmt *stmt = nullptr;
};

struct CaseStmt : SwitchLabel {
  Expr *value = nullptr;
  std::uint64_t convertedValue = 0;
};

struct DefaultStmt : SwitchLabel {};

struct SwitchStmt : Stmt {
  Expr *cond = nullptr;
  Stmt *body = nullptr;
  // Sema indexes labels belonging to this switch, including nested blocks.
  std::vector<SwitchLabel *> labels;
};

enum class StorageClass { NONE, AUTO, REGISTER, STATIC, EXTERN, TYPEDEF };

struct Decl : Node {
  std::string name;
  Type *type = nullptr;
  Decl *canonicalDecl = nullptr;
  bool referenced = false;
  bool usedInSource = false;
  Decl *inlineTag = nullptr;
};

struct VarDecl : Decl {
  Expr *init = nullptr;
  StorageClass sc = StorageClass::NONE;
  bool isGlobal = false;
};

struct ParamDecl : Decl {};

struct FuncDecl : Decl {
  std::vector<ParamDecl *> params;
  CompoundStmt *body = nullptr;
  StorageClass sc = StorageClass::NONE;
};

struct FieldDecl : Decl {
  RecordDecl *getParent() const { return parent; }
  size_t getIndex() const { return index; }

private:
  friend struct RecordDecl;
  RecordDecl *parent = nullptr;
  size_t index = 0;
};

// Types and redeclarations reach one definition through the canonical record.
// Fields are ASTContext-owned nodes; this declaration only stores references.
struct RecordDecl : Decl {
  RecordDecl() { canonicalDecl = this; }
  RecordDecl *getCanonicalRecord() const;
  RecordDecl *getDefinition() const;
  bool isComplete() const { return getDefinition() != nullptr; }
  bool hasBody() const { return !fields.empty(); }
  const std::vector<FieldDecl *> &declaredFields() const { return fields; }
  bool setParsedFields(std::vector<FieldDecl *> members);
  const std::vector<FieldDecl *> &getFields() const;
  FieldDecl *findField(const std::string &name) const;

  // Link an incomplete redeclaration without copying a definition or its
  // fields.
  bool redeclare(RecordDecl &previous);
  // Complete once, after semantic validation. No target layout is stored here.
  bool completeDefinition();
  bool completeDefinition(std::vector<FieldDecl *> members) {
    return setParsedFields(std::move(members)) && completeDefinition();
  }

private:
  RecordDecl *definition = nullptr;
  std::vector<FieldDecl *> fields;
};

struct StructDecl : RecordDecl {};
struct UnionDecl : RecordDecl {};

struct EnumConstantDecl : Decl {
  Expr *init = nullptr;
  long long value = 0;
};

struct EnumDecl : Decl {
  EnumDecl() { canonicalDecl = this; }
  std::vector<EnumConstantDecl *> enumerators;
  // Set on the canonical tag only after the closing brace.
  Type *integerType = nullptr;
  EnumDecl *definition = nullptr;
};

struct TypedefDecl : Decl {
  Type *underlying = nullptr;
};

struct TranslationUnit : Node {
  std::vector<Decl *> decls;
};
