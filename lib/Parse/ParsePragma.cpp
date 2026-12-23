#include "cc1/AST/Pragma.hpp"
#include "cc1/Parse/Parser.hpp"

#include <optional>
#include <utility>
#include <vector>

// Finaly the fun part of this fucking C compiler
std::optional<LoopPragma> Parser::parseLoopPragma() {
  SourceLoc loc = _cur.loc;

  expect(TokenKind::PRAGMA_TENSORIUM_BEGIN, "expected Tensorium pragma");

  if (_diag.hasErrors())
    return std::nullopt;

  if (!check(TokenKind::IDENT) || _cur.text != "loop") {
    error(_cur.loc, "Expected 'loop' after #pragma tensorium");
    return std::nullopt;
  }

  advance();

  if (!check(TokenKind::IDENT)) {
    error(_cur.loc, "expected a loop directive");
    return std::nullopt;
  }

  auto kind = lookupLoopPragma(_cur.text);

  if (!kind) {
    error(_cur.loc, "unknown Tensorium loop directive '" + _cur.text + "'");
    return std::nullopt;
  }

  advance();

  LoopPragma pragma{*kind, loc};

  switch (*kind) {
  case LoopPragmaKind::Analyze:
  case LoopPragmaKind::Preserve:
    break;

  case LoopPragmaKind::Vectorize: {
    if (!match(TokenKind::L_PAREN))
      break;

    if (!check(TokenKind::IDENT) || _cur.text != "width") {
      error(_cur.loc, "expected 'width' in vectorize pragma");
      return std::nullopt;
    }

    advance();

    expect(TokenKind::ASSIGN, "expected '=' after width");

    if (_diag.hasErrors())
      return std::nullopt;

    pragma.width = parseExpr(infixPrec(TokenKind::ASSIGN) + 1);

    if (!pragma.width || _diag.hasErrors())
      return std::nullopt;

    expect(TokenKind::R_PAREN, "expected ')' after vector width");

    if (_diag.hasErrors())
      return std::nullopt;

    break;
  }
  }

  expect(TokenKind::PRAGMA_END,
         "unexpected tokens after Tensorium loop pragma");

  if (_diag.hasErrors())
    return std::nullopt;

  return pragma;
}

Stmt *Parser::parsePragmaStmt() {
  std::vector<LoopPragma> pragmas;

  while (check(TokenKind::PRAGMA_TENSORIUM_BEGIN)) {
    auto pragma = parseLoopPragma();

    if (!pragma)
      return nullptr;

    pragmas.push_back(*pragma);
  }

  if (!check(TokenKind::KW_FOR)) {
    error(_cur.loc, "expected a for loop after Tensorium loop pragma");

    return nullptr;
  }

  auto *loop = parseForStmt();

  if (!loop || _diag.hasErrors())
    return nullptr;

  loop->pragmas = std::move(pragmas);

  return loop;
}
