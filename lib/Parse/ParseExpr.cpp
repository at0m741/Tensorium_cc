#include "cc1/AST/AST.hpp"
#include "cc1/Parse/Parser.hpp"

namespace {
int ternaryPrec() { return 3; }
} // namespace

Expr *Parser::parseExpr(int minPrec) {
  Expr *lhs = parseUnary();
  if (!lhs)
    return nullptr;

  while (true) {
    if (check(TokenKind::QUESTION)) {
      if (ternaryPrec() < minPrec)
        break;
      auto *tern = ast.create<TernaryExpr>();
      tern->loc = lhs->loc;
      tern->cond = lhs;
      advance();
      tern->then = parseExpr();
      if (!tern->then)
        return nullptr;
      expect(TokenKind::COLON, "expected ':' in conditional expression");
      if (_diag.hasErrors())
        return nullptr;
      tern->els = parseExpr(ternaryPrec());
      if (!tern->els)
        return nullptr;
      lhs = tern;
      continue;
    }

    int prec = infixPrec(_cur.kind);
    if (prec < minPrec)
      break;

    TokenKind opTok = _cur.kind;
    advance();

    int nextMinPrec = isRightAssoc(opTok) ? prec : prec + 1;
    Expr *rhs = parseExpr(nextMinPrec);
    if (!rhs)
      return nullptr;

    auto *bin = ast.create<BinaryExpr>();
    bin->loc = lhs->loc;
    bin->op = tokenToBinaryOp(opTok);
    bin->lhs = lhs;
    bin->rhs = rhs;
    lhs = bin;
  }

  return lhs;
}

Type *Parser::parseTypeName() {
  Qualifiers q = parseQualifiers();
  Type *ty = parseTypeSpec();
  if (!ty) {
    error(_cur.loc, "expected type name");
    return nullptr;
  }
  Qualifiers trailing = parseQualifiers();
  q.isConst = q.isConst || trailing.isConst || ty->quals.isConst;
  q.isVolatile = q.isVolatile || trailing.isVolatile || ty->quals.isVolatile;
  std::string name;
  SourceLoc loc;
  ty = parseDeclarator(types.qualified(ty, q), name, &loc);
  if (!name.empty()) {
    error(loc, "unexpected identifier in type name");
    return nullptr;
  }
  return ty;
}

Expr *Parser::parseUnary() {
  Token tok = _cur;
  if (check(TokenKind::L_PAREN) && isTypeName(_peek)) {
    advance();
    auto *cast = ast.create<CastExpr>();
    cast->loc = tok.loc;
    cast->toType = parseTypeName();
    if (!cast->toType)
      return nullptr;
    expect(TokenKind::R_PAREN, "expected ')' after cast type");
    cast->operand = parseUnary();
    return cast->operand ? cast : nullptr;
  }
  switch (tok.kind) {
  case TokenKind::PLUSPLUS: {
    advance();
    Expr *operand = parseUnary();
    if (!operand)
      return nullptr;
    auto *node = ast.create<UnaryExpr>();
    node->loc = tok.loc;
    node->op = UnaryOp::PRE_INC;
    node->operand = operand;
    return node;
  }
  case TokenKind::MINUSMINUS: {
    advance();
    Expr *operand = parseUnary();
    if (!operand)
      return nullptr;
    auto *node = ast.create<UnaryExpr>();
    node->loc = tok.loc;
    node->op = UnaryOp::PRE_DEC;
    node->operand = operand;
    return node;
  }
  case TokenKind::PLUS: {
    advance();
    Expr *operand = parseUnary();
    if (!operand)
      return nullptr;
    auto *node = ast.create<UnaryExpr>();
    node->loc = tok.loc;
    node->op = UnaryOp::POS;
    node->operand = operand;
    return node;
  }
  case TokenKind::MINUS: {
    advance();
    Expr *operand = parseUnary();
    if (!operand)
      return nullptr;
    auto *node = ast.create<UnaryExpr>();
    node->loc = tok.loc;
    node->op = UnaryOp::NEG;
    node->operand = operand;
    return node;
  }
  case TokenKind::BANG: {
    advance();
    Expr *operand = parseUnary();
    if (!operand)
      return nullptr;
    auto *node = ast.create<UnaryExpr>();
    node->loc = tok.loc;
    node->op = UnaryOp::NOT;
    node->operand = operand;
    return node;
  }
  case TokenKind::TILDE: {
    advance();
    Expr *operand = parseUnary();
    if (!operand)
      return nullptr;
    auto *node = ast.create<UnaryExpr>();
    node->loc = tok.loc;
    node->op = UnaryOp::BITNOT;
    node->operand = operand;
    return node;
  }
  case TokenKind::MUL: {
    advance();
    Expr *operand = parseUnary();
    if (!operand)
      return nullptr;
    auto *node = ast.create<UnaryExpr>();
    node->loc = tok.loc;
    node->op = UnaryOp::DEREF;
    node->operand = operand;
    return node;
  }
  case TokenKind::AMP: {
    advance();
    Expr *operand = parseUnary();
    if (!operand)
      return nullptr;
    auto *node = ast.create<UnaryExpr>();
    node->loc = tok.loc;
    node->op = UnaryOp::ADDR;
    node->operand = operand;
    return node;
  }
  case TokenKind::KW_SIZEOF: {
    advance();
    auto *sz = ast.create<SizeofExpr>();
    sz->loc = tok.loc;
    if (match(TokenKind::L_PAREN)) {
      if (isTypeName()) {
        sz->ofType = true;
        sz->operandType = parseTypeName();
        if (!sz->operandType)
          return nullptr;
      } else {
        sz->expr = parseExpr();
      }
      expect(TokenKind::R_PAREN, "expected ')' after sizeof");
    } else {
      sz->expr = parseUnary();
    }
    return sz;
  }
  default: {
    Expr *primary = parsePrimary();
    if (!primary)
      return nullptr;
    return parsePostfix(primary);
  }
  }
}

Expr *Parser::parsePrimary() {
  Token tok = _cur;
  switch (tok.kind) {
  case TokenKind::INT_LIT: {
    auto *lit = ast.create<IntLitExpr>();
    lit->loc = tok.loc;
    lit->val = tok.int_val;
    lit->spelling = tok.text;
    advance();
    return lit;
  }
  case TokenKind::FLOAT_LIT: {
    auto *lit = ast.create<FloatLitExpr>();
    lit->loc = tok.loc;
    lit->val = tok.float_val;
    lit->spelling = tok.text;
    advance();
    return lit;
  }
  case TokenKind::CHAR_LIT: {
    auto *lit = ast.create<CharLitExpr>();
    lit->loc = tok.loc;
    lit->val = tok.char_val;
    advance();
    return lit;
  }
  case TokenKind::STRING_LIT: {
    auto *lit = ast.create<StringLitExpr>();
    lit->loc = tok.loc;
    lit->val = tok.str_val;
    advance();
    return lit;
  }
  case TokenKind::IDENT: {
    auto *id = ast.create<IdentExpr>();
    id->loc = tok.loc;
    id->name = tok.text;
    advance();
    return id;
  }
  case TokenKind::L_PAREN: {
    advance();
    Expr *expr = parseExpr();
    if (!expr)
      return nullptr;
    expect(TokenKind::R_PAREN, "expected ')' after expression");
    if (_diag.hasErrors())
      return nullptr;
    return expr;
  }
  default:
    error(tok.loc, "expected expression");
    return nullptr;
  }
}

Expr *Parser::parsePostfix(Expr *base) {
  if (!base)
    return nullptr;

  while (true) {
    if (match(TokenKind::L_PAREN)) {
      auto *call = ast.create<CallExpr>();
      call->loc = base->loc;
      call->callee = base;
      if (!check(TokenKind::R_PAREN)) {
        do {
          // Separating commas have lower precedence than assignments.
          // Grouping and conditional middle operands still admit comma
          // operators.
          Expr *arg = parseExpr(infixPrec(TokenKind::ASSIGN));
          if (!arg)
            return nullptr;
          call->args.push_back(arg);
        } while (match(TokenKind::COMMA));
      }
      expect(TokenKind::R_PAREN, "expected ')' in call expression");
      if (_diag.hasErrors())
        return nullptr;
      base = call;
      continue;
    }
    if (match(TokenKind::L_BRACKET)) {
      auto *idx = ast.create<IndexExpr>();
      idx->loc = base->loc;
      idx->base = base;
      idx->index = parseExpr();
      expect(TokenKind::R_BRACKET, "expected ']' in index expression");
      base = idx;
      continue;
    }
    if (check(TokenKind::DOT) || check(TokenKind::ARROW)) {
      bool arrow = check(TokenKind::ARROW);
      advance();
      if (!check(TokenKind::IDENT)) {
        error(_cur.loc, "expected identifier after member access");
        return base;
      }
      auto *mem = ast.create<MemberExpr>();
      mem->loc = _cur.loc;
      mem->base = base;
      mem->arrow = arrow;
      mem->member = _cur.text;
      advance();
      base = mem;
      continue;
    }
    if (check(TokenKind::PLUSPLUS) || check(TokenKind::MINUSMINUS)) {
      TokenKind opTok = _cur.kind;
      advance();
      auto *node = ast.create<UnaryExpr>();
      node->loc = base->loc;
      node->operand = base;
      node->op = (opTok == TokenKind::PLUSPLUS) ? UnaryOp::POST_INC
                                                : UnaryOp::POST_DEC;
      base = node;
      continue;
    }
    break;
  }

  return base;
}



int Parser::infixPrec(TokenKind k) const {
  switch (k) {
  case TokenKind::COMMA:
    return 1;
  case TokenKind::ASSIGN:
  case TokenKind::PLUS_ASSIGN:
  case TokenKind::MINUS_ASSIGN:
  case TokenKind::MUL_ASSIGN:
  case TokenKind::DIV_ASSIGN:
  case TokenKind::MOD_ASSIGN:
  case TokenKind::AMP_ASSIGN:
  case TokenKind::PIPE_ASSIGN:
  case TokenKind::CARET_ASSIGN:
  case TokenKind::LSHIFT_ASSIGN:
  case TokenKind::RSHIFT_ASSIGN:
    return 2;
  case TokenKind::PIPEPIPE:
    return 4;
  case TokenKind::AMPAMP:
    return 5;
  case TokenKind::PIPE:
    return 6;
  case TokenKind::CARET:
    return 7;
  case TokenKind::AMP:
    return 8;
  case TokenKind::EQ:
  case TokenKind::NEQ:
    return 9;
  case TokenKind::LT:
  case TokenKind::LEQ:
  case TokenKind::GT:
  case TokenKind::GEQ:
    return 10;
  case TokenKind::LSHIFT:
  case TokenKind::RSHIFT:
    return 11;
  case TokenKind::PLUS:
  case TokenKind::MINUS:
    return 12;
  case TokenKind::MUL:
  case TokenKind::DIV:
  case TokenKind::MOD:
    return 13;
  default:
    return -1;
  }
}

bool Parser::isRightAssoc(TokenKind k) const {
  switch (k) {
  case TokenKind::ASSIGN:
  case TokenKind::PLUS_ASSIGN:
  case TokenKind::MINUS_ASSIGN:
  case TokenKind::MUL_ASSIGN:
  case TokenKind::DIV_ASSIGN:
  case TokenKind::MOD_ASSIGN:
  case TokenKind::AMP_ASSIGN:
  case TokenKind::PIPE_ASSIGN:
  case TokenKind::CARET_ASSIGN:
  case TokenKind::LSHIFT_ASSIGN:
  case TokenKind::RSHIFT_ASSIGN:
    return true;
  default:
    return false;
  }
}

BinaryOp Parser::tokenToBinaryOp(TokenKind k) const {
  switch (k) {
  case TokenKind::PLUS:
    return BinaryOp::ADD;
  case TokenKind::MINUS:
    return BinaryOp::SUB;
  case TokenKind::MUL:
    return BinaryOp::MUL;
  case TokenKind::DIV:
    return BinaryOp::DIV;
  case TokenKind::MOD:
    return BinaryOp::MOD;
  case TokenKind::PLUS_ASSIGN:
    return BinaryOp::ADD_ASSIGN;
  case TokenKind::MINUS_ASSIGN:
    return BinaryOp::SUB_ASSIGN;
  case TokenKind::MUL_ASSIGN:
    return BinaryOp::MUL_ASSIGN;
  case TokenKind::DIV_ASSIGN:
    return BinaryOp::DIV_ASSIGN;
  case TokenKind::MOD_ASSIGN:
    return BinaryOp::MOD_ASSIGN;
  case TokenKind::AMP:
    return BinaryOp::BITAND;
  case TokenKind::PIPE:
    return BinaryOp::BITOR;
  case TokenKind::CARET:
    return BinaryOp::BITXOR;
  case TokenKind::AMP_ASSIGN:
    return BinaryOp::AND_ASSIGN;
  case TokenKind::PIPE_ASSIGN:
    return BinaryOp::OR_ASSIGN;
  case TokenKind::CARET_ASSIGN:
    return BinaryOp::XOR_ASSIGN;
  case TokenKind::LSHIFT:
    return BinaryOp::LSHIFT;
  case TokenKind::RSHIFT:
    return BinaryOp::RSHIFT;
  case TokenKind::LSHIFT_ASSIGN:
    return BinaryOp::LSHIFT_ASSIGN;
  case TokenKind::RSHIFT_ASSIGN:
    return BinaryOp::RSHIFT_ASSIGN;
  case TokenKind::AMPAMP:
    return BinaryOp::AND;
  case TokenKind::PIPEPIPE:
    return BinaryOp::OR;
  case TokenKind::EQ:
    return BinaryOp::EQ;
  case TokenKind::NEQ:
    return BinaryOp::NEQ;
  case TokenKind::LT:
    return BinaryOp::LT;
  case TokenKind::GT:
    return BinaryOp::GT;
  case TokenKind::LEQ:
    return BinaryOp::LEQ;
  case TokenKind::GEQ:
    return BinaryOp::GEQ;
  case TokenKind::ASSIGN:
    return BinaryOp::ASSIGN;
  case TokenKind::COMMA:
    return BinaryOp::COMMA;
  default:
    return BinaryOp::ADD;
  }
}
