#include "cc1/Parse/Parser.hpp"

Type *Parser::parseStructOrUnion() {
  const Token keyword = advance();
  RecordDecl *record;
  if (keyword.kind == TokenKind::KW_STRUCT)
    record = ast.create<StructDecl>();
  else
    record = ast.create<UnionDecl>();
  record->loc = keyword.loc;
  if (check(TokenKind::IDENT))
    record->name = advance().text;
  Type *type = types.recordType(record);
  if (!match(TokenKind::L_BRACE)) {
    if (record->name.empty())
      error(_cur.loc, "expected a tag name or '{' after struct or union");
    return type;
  }

  std::vector<FieldDecl *> fields;
  while (!check(TokenKind::R_BRACE) && !_cur.isEof() && !_diag.hasErrors()) {
    Qualifiers quals = parseQualifiers();
    const bool recordSpecifier =
        check(TokenKind::KW_STRUCT) || check(TokenKind::KW_UNION);
    Type *base = parseTypeSpec();
    if (!base) {
      error(_cur.loc, "expected a field type");
      return type;
    }
    Qualifiers trailing = parseQualifiers();
    quals.isConst |= trailing.isConst || base->quals.isConst;
    quals.isVolatile |= trailing.isVolatile || base->quals.isVolatile;
    base = types.qualified(base, quals);
    auto *body = recordSpecifier && base->recordDecl->hasBody()
                     ? base->recordDecl
                     : nullptr;
    do {
      auto *field = ast.create<FieldDecl>();
      field->inlineRecord = body;
      body = nullptr;
      field->type = parseDeclarator(base, field->name, &field->loc);
      if (!field->type || _diag.hasErrors())
        return type;
      if (check(TokenKind::COLON)) {
        error(_cur.loc, "bit-fields are not supported yet");
        return type;
      }
      if (field->name.empty()) {
        error(_cur.loc, "expected a field name");
        return type;
      }
      fields.push_back(field);
    } while (match(TokenKind::COMMA));
    expect(TokenKind::SEMICOLON, "expected ';' after field declaration");
  }
  if (_diag.hasErrors())
    return type;
  if (!match(TokenKind::R_BRACE))
    error(_cur.loc, "expected '}' after record fields");
  else if (fields.empty())
    error(record->loc, "empty record definitions are not supported");
  else if (!record->setParsedFields(std::move(fields)))
    error(record->loc, "invalid field list");
  return type;
}
