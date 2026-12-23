#include "cc1/AST/ASTDump.hpp"
#include "cc1/AST/AST.hpp"
#include "cc1/AST/Type.hpp"
#include "cc1/AST/TypeLayout.hpp"
#include <ostream>
#include <string>

namespace {
const char *binaryName(BinaryOp op) {
  static constexpr const char *names[] = {
      "+",  "-",  "*",  "/",  "%",  "&&", "||", "&",   "|",   "^",
      "<<", ">>", "==", "!=", "<",  ">",  "<=", ">=",  "=",   "+=",
      "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", ",",
  };

  constexpr unsigned count = sizeof(names) / sizeof(names[0]);
  static_assert(count == static_cast<unsigned>(BinaryOp::COMMA) + 1);
  const unsigned index = static_cast<unsigned>(op);

  return index < count ? names[index] : "?";
}

const char *unaryName(UnaryOp op) {
  static constexpr const char *names[] = {
      "-", "!", "~", "*", "&", "pre++", "pre--", "post++", "post--", "+",
  };
  constexpr unsigned count = sizeof(names) / sizeof(names[0]);
  static_assert(count == static_cast<unsigned>(UnaryOp::POS) + 1);
  const unsigned index = static_cast<unsigned>(op);
  return index < count ? names[index] : "?";
}

std::string escapedLiteral(const std::string &value, char quote) {
  std::string result(1, quote);
  for (unsigned char ch : value) {
    switch (ch) {
    case '\0':
      result += "\\0";
      break;
    case '\n':
      result += "\\n";
      break;
    case '\r':
      result += "\\r";
      break;
    case '\t':
      result += "\\t";
      break;
    case '\\':
      result += "\\\\";
      break;
    default:
      if (ch == static_cast<unsigned char>(quote)) {
        result += '\\';
        result += static_cast<char>(ch);
      } else if (ch < 32 || ch >= 127) {
        static constexpr char hex[] = "0123456789abcdef";
        result += "\\x";
        result += hex[ch >> 4];
        result += hex[ch & 15];
      } else {
        result += static_cast<char>(ch);
      }
    }
  }
  result += quote;
  return result;
}

void dumpNode(const Node *node, std::ostream &out, unsigned depth, bool typed,
              const TargetInfo *target, const TypeLayout *parent = nullptr) {
  if (!node)
    return;

  out << std::string(depth * 2, ' ');

  if (typed) {
    if (auto *expr = dynamic_cast<const Expr *>(node))
      out << "[" << (expr->type ? expr->type->str() : "<untyped>")
          << (expr->isLval ? ", lvalue] " : ", rvalue] ");
    else if (auto *decl = dynamic_cast<const Decl *>(node))
      out << "[" << (decl->type ? decl->type->str() : "<untyped>") << "] ";
  }

  auto child = [&](const Node *n) {
    dumpNode(n, out, depth + 1, typed, target);
  };

  if (auto *tu = dynamic_cast<const TranslationUnit *>(node)) {
    out << "TranslationUnit\n";
    for (auto *decl : tu->decls)
      child(decl);

  } else if (auto *fn = dynamic_cast<const FuncDecl *>(node)) {
    out << "FuncDecl " << fn->name << '\n';
    child(fn->inlineTag);
    for (auto *param : fn->params)
      child(param);
    child(fn->body);

  } else if (auto *block = dynamic_cast<const CompoundStmt *>(node)) {
    out << "CompoundStmt\n";
    for (auto *item : block->items)
      child(item);

  } else if (auto *ret = dynamic_cast<const ReturnStmt *>(node)) {
    out << "ReturnStmt\n";
    child(ret->value);

  } else if (auto *stmt = dynamic_cast<const SwitchStmt *>(node)) {
    out << "SwitchStmt\n";
    child(stmt->cond);
    child(stmt->body);
  } else if (auto *label = dynamic_cast<const CaseStmt *>(node)) {
    out << "CaseStmt\n";
    child(label->value);
    child(label->stmt);
  } else if (auto *label = dynamic_cast<const DefaultStmt *>(node)) {
    out << "DefaultStmt\n";
    child(label->stmt);
  } else if (auto *stmt = dynamic_cast<const IfStmt *>(node)) {
    out << "IfStmt\n";
    child(stmt->cond);
    child(stmt->then);
    child(stmt->els);
  } else if (auto *stmt = dynamic_cast<const WhileStmt *>(node)) {
    out << "WhileStmt\n";
    child(stmt->cond);
    child(stmt->body);

  } else if (auto *stmt = dynamic_cast<const ForStmt *>(node)) {
    out << "ForStmt\n";
    for (const auto &pragma : stmt->pragmas) {
      out << std::string((depth + 1) * 2, ' ') << "LoopPragma "
          << loopPragmaName(pragma.kind);

      if (typed && pragma.resolvedWidth)
        out << " width=" << *pragma.resolvedWidth;

      out << '\n';

      if (pragma.width) {
        out << std::string((depth + 2) * 2, ' ') << "Width\n";

        dumpNode(pragma.width, out, depth + 3, typed, target);
      }
    }
    auto clause = [&](const char *name, const Node *value) {
      out << std::string((depth + 1) * 2, ' ') << name
          << (value ? "\n" : " <empty>\n");
      if (value)
        dumpNode(value, out, depth + 2, typed, target);
    };
    out << std::string((depth + 1) * 2, ' ') << "Init"
        << (stmt->init.empty() ? " <empty>\n" : "\n");
    for (auto *init : stmt->init)
      dumpNode(init, out, depth + 2, typed, target);
    clause("Condition", stmt->cond);
    clause("Increment", stmt->incr);
    clause("Body", stmt->body);

  } else if (dynamic_cast<const BreakStmt *>(node)) {
    out << "BreakStmt\n";

  } else if (dynamic_cast<const ContinueStmt *>(node)) {
    out << "ContinueStmt\n";

  } else if (auto *stmt = dynamic_cast<const ExprStmt *>(node)) {
    out << "ExprStmt\n";
    child(stmt->expr);

  } else if (auto *bin = dynamic_cast<const BinaryExpr *>(node)) {
    out << "BinaryExpr " << binaryName(bin->op);
    if (typed && bin->computationType)
      out << " compute=" << bin->computationType->str();
    out << '\n';
    child(bin->lhs);
    child(bin->rhs);

  } else if (auto *unary = dynamic_cast<const UnaryExpr *>(node)) {
    out << "UnaryExpr " << unaryName(unary->op) << '\n';
    child(unary->operand);

  } else if (auto *ternary = dynamic_cast<const TernaryExpr *>(node)) {
    out << "TernaryExpr\n";
    child(ternary->cond);
    child(ternary->then);
    child(ternary->els);

  } else if (auto *list = dynamic_cast<const InitListExpr *>(node)) {
    out << "InitListExpr\n";
    for (auto *element : list->elements)
      child(element);
  } else if (auto *call = dynamic_cast<const CallExpr *>(node)) {
    out << "CallExpr\n";
    child(call->callee);
    for (auto *arg : call->args)
      child(arg);

  } else if (auto *index = dynamic_cast<const IndexExpr *>(node)) {
    out << "IndexExpr\n";
    child(index->base);
    child(index->index);

  } else if (auto *member = dynamic_cast<const MemberExpr *>(node)) {
    out << "MemberExpr " << (member->arrow ? "->" : ".") << member->member
        << '\n';
    child(member->base);

  } else if (auto *size = dynamic_cast<const SizeofExpr *>(node)) {
    if (size->ofType)
      out << "SizeofExpr type " << size->operandType->str() << '\n';
    else {
      out << "SizeofExpr expr\n";
      child(size->expr);
    }

  } else if (auto *cast = dynamic_cast<const ImplicitCastExpr *>(node)) {
    static constexpr const char *names[] = {"lvalue-to-rvalue",
                                            "array-to-pointer",
                                            "function-to-pointer",
                                            "arithmetic",
                                            "pointer",
                                            "null-to-pointer",
                                            "default-argument-promotion"};
    out << "ImplicitCastExpr " << names[static_cast<unsigned>(cast->kind)]
        << '\n';
    child(cast->operand);

  } else if (auto *cast = dynamic_cast<const CastExpr *>(node)) {
    out << "CastExpr " << cast->toType->str() << '\n';
    child(cast->operand);

  } else if (auto *lit = dynamic_cast<const IntLitExpr *>(node)) {
    out << "IntLitExpr " << lit->val << '\n';

  } else if (auto *lit = dynamic_cast<const FloatLitExpr *>(node)) {
    out << "FloatLitExpr " << lit->val << '\n';

  } else if (auto *lit = dynamic_cast<const CharLitExpr *>(node)) {
    out << "CharLitExpr " << escapedLiteral(std::string(1, lit->val), '\'')
        << '\n';

  } else if (auto *lit = dynamic_cast<const StringLitExpr *>(node)) {
    out << "StringLitExpr " << escapedLiteral(lit->val, '"') << '\n';

  } else if (auto *ident = dynamic_cast<const IdentExpr *>(node)) {
    out << "IdentExpr " << ident->name << '\n';

  } else if (auto *var = dynamic_cast<const VarDecl *>(node)) {
    out << "VarDecl " << var->name << '\n';
    child(var->inlineTag);
    child(var->init);

  } else if (auto *td = dynamic_cast<const TypedefDecl *>(node)) {
    out << "TypedefDecl " << td->name << '\n';
    child(td->inlineTag);

  } else if (auto *param = dynamic_cast<const ParamDecl *>(node)) {
    out << "ParamDecl " << (param->name.empty() ? "<unnamed>" : param->name)
        << '\n';
    child(param->inlineTag);

  } else if (auto *field = dynamic_cast<const FieldDecl *>(node)) {
    out << "FieldDecl " << field->name << " index=" << field->getIndex();
    if (parent)
      out << " offset=" << parent->fieldOffsets[field->getIndex()];
    out << '\n';
    child(field->inlineTag);

  } else if (auto *tag = dynamic_cast<const RecordDecl *>(node)) {
    out << (dynamic_cast<const StructDecl *>(tag) ? "StructDecl "
                                                  : "UnionDecl ")
        << (tag->name.empty() ? "<anonymous>" : tag->name);
    std::optional<TypeLayout> layout;
    if (typed && target && tag->hasBody() && tag->type)
      layout = getTypeLayout(*tag->type, *target);
    if (layout)
      out << " size=" << layout->size << " align=" << layout->alignment;
    out << '\n';
    for (auto *field : tag->declaredFields())
      dumpNode(field, out, depth + 1, typed, target,
               layout ? &*layout : nullptr);

  } else if (auto *tag = dynamic_cast<const EnumDecl *>(node)) {
    out << "EnumDecl " << (tag->name.empty() ? "<anonymous>" : tag->name)
        << '\n';
    for (auto *item : tag->enumerators)
      child(item);
  } else if (auto *item = dynamic_cast<const EnumConstantDecl *>(node)) {
    out << "EnumConstantDecl " << item->name;
    if (typed && item->type)
      out << " = " << item->value;
    out << '\n';
    child(item->init);

  } else {
    out << "UnsupportedNode\n";
  }
}
} // namespace

void dumpAST(const Node *node, std::ostream &out, unsigned depth, bool typed,
             const TargetInfo *target) {
  dumpNode(node, out, depth, typed, target);
}
