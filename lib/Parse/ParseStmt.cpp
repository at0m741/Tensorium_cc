#include "cc1/Parse/Parser.hpp"

ReturnStmt *Parser::parseReturnStmt() {
  auto *stmt = ast.create<ReturnStmt>();
  stmt->loc = expect(TokenKind::KW_RETURN, "expected 'return'").loc;

  if (!check(TokenKind::SEMICOLON))
    stmt->value = parseExpr();

  if (!_diag.hasErrors())
    expect(TokenKind::SEMICOLON, "expected ';' after return");

  return stmt;
}

Stmt *Parser::parseStmt() {
  if (check(TokenKind::PRAGMA_TENSORIUM_BEGIN))
    return parsePragmaStmt();
  if (check(TokenKind::KW_SWITCH))
    return parseSwitchStmt();
  if (check(TokenKind::KW_CASE) || check(TokenKind::KW_DEFAULT))
    return parseSwitchLabel();
  if (check(TokenKind::KW_IF))
    return parseIfStmt();
  if (check(TokenKind::KW_WHILE))
    return parseWhileStmt();
  if (check(TokenKind::KW_FOR))
    return parseForStmt();
  if (check(TokenKind::L_BRACE))
    return parseCompoundStmt();

  if (check(TokenKind::KW_RETURN))
    return parseReturnStmt();
  if (check(TokenKind::KW_BREAK)) {
    auto *stmt = ast.create<BreakStmt>();
    stmt->loc = advance().loc;
    expect(TokenKind::SEMICOLON, "expected ';' after break");
    if (_diag.hasErrors())
      return nullptr;
    return stmt;
  }
  if (check(TokenKind::KW_CONTINUE)) {
    auto *stmt = ast.create<ContinueStmt>();
    stmt->loc = advance().loc;
    expect(TokenKind::SEMICOLON, "expected ';' after continue");
    if (_diag.hasErrors())
      return nullptr;
    return stmt;
  }
  auto *stmt = ast.create<ExprStmt>();
  stmt->loc = _cur.loc;

  if (match(TokenKind::SEMICOLON))
    return stmt;

  stmt->expr = parseExpr();
  if (!_diag.hasErrors())
    expect(TokenKind::SEMICOLON, "expected ';' after expression");

  return stmt;
}

CompoundStmt *Parser::parseCompoundStmt() {
  auto *block = ast.create<CompoundStmt>();
  block->loc = expect(TokenKind::L_BRACE, "expected '{'").loc;
  auto savedTypedefs = _typedefs;

  while (!check(TokenKind::R_BRACE) && !_cur.isEof() && !_diag.hasErrors()) {
    if (isTypeName()) {
      auto decls = parseDecl(false);
      if (decls.empty())
        break;
      block->items.insert(block->items.end(), decls.begin(), decls.end());
      continue;
    }
    auto *item = parseStmt();
    if (!item)
      break;
    block->items.push_back(item);
  }

  if (!_diag.hasErrors())
    expect(TokenKind::R_BRACE, "expected '}' at end of block");

  _typedefs = std::move(savedTypedefs);

  return block;
}

SwitchStmt *Parser::parseSwitchStmt() {
  auto *stmt = ast.create<SwitchStmt>();
  stmt->loc = advance().loc;
  expect(TokenKind::L_PAREN, "expected '(' after switch");
  if (_diag.hasErrors())
    return nullptr;
  auto savedTypedefs = _typedefs;
  stmt->cond = parseExpr();
  if (!_diag.hasErrors())
    expect(TokenKind::R_PAREN, "expected ')' after switch condition");
  if (!_diag.hasErrors())
    stmt->body = parseStmt();
  _typedefs = std::move(savedTypedefs);
  return _diag.hasErrors() ? nullptr : stmt;
}

Stmt *Parser::parseSwitchLabel() {
  auto token = advance();
  Expr *value = nullptr;
  if (token.is(TokenKind::KW_CASE)) {
    value = parseExpr(infixPrec(TokenKind::ASSIGN) + 1);
    if (!value || _diag.hasErrors())
      return nullptr;
  }
  expect(TokenKind::COLON, value ? "expected ':' after case value"
                                 : "expected ':' after default");
  if (_diag.hasErrors())
    return nullptr;
  if (check(TokenKind::R_BRACE) || isTypeName() || _cur.isEof()) {
    error(_cur.loc, "expected a statement after switch label");
    return nullptr;
  }
  auto *body = parseStmt();
  if (!body || _diag.hasErrors())
    return nullptr;
  if (value) {
    auto *label = ast.create<CaseStmt>();
    label->loc = token.loc;
    label->value = value;
    label->stmt = body;
    return label;
  }
  auto *label = ast.create<DefaultStmt>();
  label->loc = token.loc;
  label->stmt = body;
  return label;
}

IfStmt *Parser::parseIfStmt() {
  auto *stmt = ast.create<IfStmt>();
  stmt->loc = expect(TokenKind::KW_IF, "expected 'if'").loc;

  expect(TokenKind::L_PAREN, "expected '(' after if keyword");
  if (_diag.hasErrors())
    return nullptr;

  stmt->cond = parseExpr();
  if (!stmt->cond || _diag.hasErrors())
    return nullptr;

  expect(TokenKind::R_PAREN, "expected ')' after if condition");
  if (_diag.hasErrors())
    return nullptr;

  stmt->then = parseStmt();
  if (!stmt->then || _diag.hasErrors())
    return nullptr;

  if (match(TokenKind::KW_ELSE)) {
    stmt->els = parseStmt();
    if (!stmt->els || _diag.hasErrors())
      return nullptr;
  }

  return stmt;
}

WhileStmt *Parser::parseWhileStmt() {
  auto *stmt = ast.create<WhileStmt>();
  stmt->loc = expect(TokenKind::KW_WHILE, "expected while").loc;

  expect(TokenKind::L_PAREN, "expected '(' after while loop condition");
  if (_diag.hasErrors())
    return nullptr;

  stmt->cond = parseExpr();
  if (!stmt->cond || _diag.hasErrors())
    return nullptr;

  expect(TokenKind::R_PAREN, "expected ')' after while loop conditions");
  if (_diag.hasErrors())
    return nullptr;

  stmt->body = parseStmt();
  if (!stmt->body || _diag.hasErrors())
    return nullptr;

  return stmt;
}

ForStmt *Parser::parseForStmt() {
  auto *stmt = ast.create<ForStmt>();
  stmt->loc = expect(TokenKind::KW_FOR, "expected 'for'").loc;
  auto savedTypedefs = _typedefs;
  auto fail = [&]() -> ForStmt * {
    _typedefs = std::move(savedTypedefs);
    return nullptr;
  };

  expect(TokenKind::L_PAREN, "expected '(' after for");
  if (_diag.hasErrors())
    return fail();

  if (isTypeName()) {
    // parseDecl consumes the first semicolon itself.
    auto decls = parseDecl(false);
    if (decls.empty())
      return fail();
    stmt->init.assign(decls.begin(), decls.end());
  } else {
    if (!check(TokenKind::SEMICOLON)) {
      auto *init = ast.create<ExprStmt>();
      init->loc = _cur.loc;
      init->expr = parseExpr();
      if (!init->expr || _diag.hasErrors())
        return fail();
      stmt->init.push_back(init);
    }
    expect(TokenKind::SEMICOLON, "expected ';' after for initializer");
    if (_diag.hasErrors())
      return fail();
  }

  if (!check(TokenKind::SEMICOLON)) {
    stmt->cond = parseExpr();
    if (!stmt->cond || _diag.hasErrors())
      return fail();
  }
  expect(TokenKind::SEMICOLON, "expected ';' after for condition");
  if (_diag.hasErrors())
    return fail();

  if (!check(TokenKind::R_PAREN)) {
    stmt->incr = parseExpr();
    if (!stmt->incr || _diag.hasErrors())
      return fail();
  }
  expect(TokenKind::R_PAREN, "expected ')' after for increment");
  if (_diag.hasErrors())
    return fail();

  stmt->body = parseStmt();
  if (!stmt->body || _diag.hasErrors())
    return fail();

  _typedefs = std::move(savedTypedefs);
  return stmt;
}
