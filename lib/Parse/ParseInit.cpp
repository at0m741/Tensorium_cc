#include "cc1/Parse/Parser.hpp"

Expr *Parser::parseInitializer() {
  if (!check(TokenKind::L_BRACE))
    return parseExpr(infixPrec(TokenKind::ASSIGN));
  auto *list = ast.create<InitListExpr>();
  list->loc = advance().loc;
  if (check(TokenKind::R_BRACE)) {
    error(_cur.loc, "empty initializer lists are not allowed in C99");
    advance();
    return nullptr;
  }
  while (!_cur.isEof()) {
    if (check(TokenKind::L_BRACKET) || check(TokenKind::DOT)) {
      error(_cur.loc, "designated initializers are not implemented yet");
      return nullptr;
    }
    auto *element = parseInitializer();
    if (!element)
      return nullptr;
    list->elements.push_back(element);
    if (!match(TokenKind::COMMA) || check(TokenKind::R_BRACE))
      break;
  }
  expect(TokenKind::R_BRACE, "expected '}' after initializer list");
  return _diag.hasErrors() ? nullptr : list;
}
