#include "cc1/Parse/Parser.hpp"
#include <limits>

// Only discard SDK annotations that leave the calling convention, object
// layout and symbol name unchanged.
bool Parser::parseSystemAttributes(const std::string &name) {
  while (_cur.loc.systemHeader && check(TokenKind::IDENT)) {
    if (_cur.text == "__asm" && !name.empty()) {
      advance();
      expect(TokenKind::L_PAREN, "expected '(' after __asm");
      auto symbol = expect(TokenKind::STRING_LIT, "expected symbol name");
      const bool darwin = target.triple.find("-apple-") != std::string::npos;
      if (symbol.str_val != (darwin ? "_" + name : name)) {
        error(symbol.loc,
              "unsupported alternate symbol name for '" + name + "'");
        return false;
      }
      expect(TokenKind::R_PAREN, "expected ')' after symbol name");
      continue;
    }
    if (_cur.text != "__attribute__")
      break;
    advance();
    expect(TokenKind::L_PAREN, "expected '(' after __attribute__");
    expect(TokenKind::L_PAREN, "expected '(' before attributes");
    do {
      auto attr = expect(TokenKind::IDENT, "expected attribute name");
      if (attr.text != "__noreturn__" && attr.text != "__deprecated__" &&
          attr.text != "__const__" && attr.text != "__format__") {
        error(attr.loc, "unsupported system attribute '" + attr.text + "'");
        return false;
      }
      if (match(TokenKind::L_PAREN)) {
        unsigned depth = 1;
        while (depth) {
          if (_cur.isEof()) {
            error(attr.loc, "unterminated attribute");
            return false;
          }
          auto token = advance();
          if (token.is(TokenKind::L_PAREN))
            ++depth;
          else if (token.is(TokenKind::R_PAREN))
            --depth;
        }
      }
    } while (match(TokenKind::COMMA));
    expect(TokenKind::R_PAREN, "expected ')' after attributes");
    expect(TokenKind::R_PAREN, "expected ')' after __attribute__");
  }
  return !_diag.hasErrors();
}

Decl *Parser::parseSingleDeclarator(Type *base, StorageClass sc,
                                    RecordDecl *body, bool global, bool first) {
  std::string name;
  SourceLoc loc = _cur.loc;

  Type *full = parseDeclarator(base, name, &loc);

  if (!full || _diag.hasErrors())
    return nullptr;

  if (name.empty()) {
    error(_cur.loc, sc == StorageClass::TYPEDEF ? "typedef requires a name"
                                                : "expected a declarator");
    return nullptr;
  }

  if (sc == StorageClass::TYPEDEF) {
    auto *td = ast.create<TypedefDecl>();

    td->loc = loc;
    td->name = name;
    td->type = full;
    td->underlying = full;
    td->inlineRecord = body;

    _typedefs[name] = full;

    return td;
  }

  if (!global)
    _typedefs.erase(name);

  if (full->isFunction()) {
    if (!parseSystemAttributes(name))
      return nullptr;

    if (check(TokenKind::L_BRACE)) {
      if (!global) {
        error(loc, "nested function definitions are not supported");
        return nullptr;
      }

      if (!first) {
        error(loc, "function definition cannot appear in a "
                   "declarator list");
        return nullptr;
      }
    }

    auto *fn = parseFuncDecl(full, name, loc);

    if (!fn || _diag.hasErrors())
      return nullptr;

    fn->sc = sc;
    fn->inlineRecord = body;

    return fn;
  }

  auto *var = parseVarDecl(full, name, loc, global);

  if (!var)
    return nullptr;

  var->sc = sc;
  var->inlineRecord = body;

  return var;
}

std::vector<Decl *> Parser::parseDecl(bool global) {
  std::vector<Decl *> decls;

  if (!parseSystemAttributes())
    return {};

  SourceLoc loc = _cur.loc;

  if (check(TokenKind::IDENT) && _typedefs.count(_cur.text) &&
      (_peek.is(TokenKind::DOT) || _peek.is(TokenKind::ARROW))) {
    _diag.error(loc,
                "cannot access a member of typedef name '" + _cur.text + "'",
                _cur.text.size());

    _diag.note(_peek.loc,
               _peek.is(TokenKind::DOT)
                   ? "use '.' on a struct or union object"
                   : "use '->' on a pointer to a struct or union",
               _peek.text.size());

    return {};
  }

  StorageClass sc = parseStorageClass();
  Qualifiers quals = parseQualifiers();

  const bool tagSpecifier = check(TokenKind::KW_STRUCT) ||
                            check(TokenKind::KW_UNION) ||
                            check(TokenKind::KW_ENUM);

  Type *base = parseTypeSpec();

  if (!base) {
    error(loc, "expected type specifier");
    return {};
  }

  Qualifiers trailing = parseQualifiers();

  quals.isConst = quals.isConst || trailing.isConst || base->quals.isConst;

  quals.isVolatile =
      quals.isVolatile || trailing.isVolatile || base->quals.isVolatile;

  base = types.qualified(base, quals);

  RecordDecl *body =
      tagSpecifier && base->recordDecl && base->recordDecl->hasBody()
          ? base->recordDecl
          : nullptr;

  if (check(TokenKind::SEMICOLON)) {
    if (sc == StorageClass::TYPEDEF) {
      error(_cur.loc, "typedef requires a name");
      return {};
    }

    if (!tagSpecifier || base->tagName().empty()) {
      error(loc, "expected a declarator or named tag");
      return {};
    }

    Decl *decl = nullptr;

    if (base->isStruct() || base->isUnion())
      decl = base->recordDecl;
    else if (base->kind == Type::ENUM)
      decl = ast.create<EnumDecl>();

    if (!decl) {
      error(loc, "invalid tag declaration");
      return {};
    }

    decl->loc = loc;
    decl->name = base->tagName();
    decl->type = base;

    advance();

    return {decl};
  }

  do {
    Decl *decl = parseSingleDeclarator(base, sc, body, global, decls.empty());

    if (!decl || _diag.hasErrors())
      return {};

    decls.push_back(decl);
    body = nullptr;

    if (auto *fn = dynamic_cast<FuncDecl *>(decl)) {
      if (fn->body)
        return decls;
    }

  } while (match(TokenKind::COMMA));

  expect(TokenKind::SEMICOLON, "expected ';' after declaration");

  if (_diag.hasErrors())
    return {};

  return decls;
}

StorageClass Parser::parseStorageClass() {
  switch (_cur.kind) {
  case TokenKind::KW_AUTO:
    advance();
    return StorageClass::AUTO;
  case TokenKind::KW_REGISTER:
    advance();
    return StorageClass::REGISTER;
  case TokenKind::KW_STATIC:
    advance();
    return StorageClass::STATIC;
  case TokenKind::KW_EXTERN:
    advance();
    return StorageClass::EXTERN;
  case TokenKind::KW_TYPEDEF:
    advance();
    return StorageClass::TYPEDEF;
  default:
    return StorageClass::NONE;
  }
}

Qualifiers Parser::parseQualifiers(bool pointer) {
  Qualifiers q;
  while (true) {
    if (pointer && opts.allowRestrict && check(TokenKind::IDENT) &&
        _cur.text == "restrict") {
      advance();
      continue;
    }
    if (match(TokenKind::KW_CONST)) {
      q.isConst = true;
      continue;
    }
    if (match(TokenKind::KW_VOLATILE)) {
      q.isVolatile = true;
      continue;
    }
    break;
  }
  return q;
}

Type *Parser::parseTypeSpec() {
  if (opts.allowBool && check(TokenKind::IDENT) && _cur.text == "_Bool") {
    advance();
    return types.make(Type::BOOL);
  }
  if (check(TokenKind::KW_STRUCT) || check(TokenKind::KW_UNION))
    return parseStructOrUnion();
  if (check(TokenKind::KW_ENUM))
    return parseEnum();
  if (check(TokenKind::IDENT) && _typedefs.count(_cur.text)) {
    Type *t = _typedefs[_cur.text];
    advance();
    return t;
  }

  bool isSigned = false;
  bool isUnsigned = false;
  bool isShort = false;
  bool isLong = false;
  bool isLongLong = false;
  bool hasChar = false;
  bool hasInt = false;
  bool hasFloat = false;
  bool hasDouble = false;
  bool hasVoid = false;

  bool any = false;

  while (true) {
    switch (_cur.kind) {
    case TokenKind::KW_VOID:
      hasVoid = true;
      any = true;
      advance();
      break;
    case TokenKind::KW_CHAR:
      hasChar = true;
      any = true;
      advance();
      break;
    case TokenKind::KW_INT:
      hasInt = true;
      any = true;
      advance();
      break;
    case TokenKind::KW_FLOAT:
      hasFloat = true;
      any = true;
      advance();
      break;
    case TokenKind::KW_DOUBLE:
      hasDouble = true;
      any = true;
      advance();
      break;
    case TokenKind::KW_SIGNED:
      isSigned = true;
      any = true;
      advance();
      break;
    case TokenKind::KW_UNSIGNED:
      isUnsigned = true;
      any = true;
      advance();
      break;
    case TokenKind::KW_SHORT:
      isShort = true;
      any = true;
      advance();
      break;
    case TokenKind::KW_LONG:
      any = true;
      advance();
      if (check(TokenKind::KW_LONG)) {
        isLongLong = true;
        advance();
      } else {
        isLong = true;
      }
      break;
    default:
      goto done;
    }
  }
done:
  if (!any)
    return nullptr;
  if (hasVoid)
    return types.voidTy();
  if (hasFloat)
    return types.floatTy();
  if (hasDouble && isLong)
    return types.make(Type::LONGDOUBLE);
  if (hasDouble)
    return types.doubleTy();
  if (hasChar)
    return types.make(isUnsigned ? Type::UCHAR
                                 : (isSigned ? Type::SCHAR : Type::CHAR));
  if (isShort)
    return types.make(isUnsigned ? Type::USHORT : Type::SHORT);
  if (isLongLong)
    return types.make(isUnsigned ? Type::ULONGLONG : Type::LONGLONG);
  if (isLong)
    return types.make(isUnsigned ? Type::ULONG : Type::LONG);
  if (isUnsigned)
    return types.uintTy();
  if (hasInt || isSigned)
    return types.intTy();
  return types.intTy();
}

Type *Parser::parsePointer(Type *base) {
  while (match(TokenKind::MUL)) {
    Qualifiers q = parseQualifiers(true);
    base = types.ptrTo(base);
    base->quals = q;
  }
  return base;
}

void Parser::replacePlaceholder(Type *node, Type *placeholder,
                                Type *replacement) {
  if (!node)
    return;
  if (node->pointee == placeholder) {
    node->pointee = replacement;
    return;
  }
  if (node->elemType == placeholder) {
    node->elemType = replacement;
    return;
  }
  if (node->retType == placeholder) {
    node->retType = replacement;
    return;
  }
  replacePlaceholder(node->pointee, placeholder, replacement);
  replacePlaceholder(node->elemType, placeholder, replacement);
  replacePlaceholder(node->retType, placeholder, replacement);
}

Type *Parser::parseDeclarator(Type *base, std::string &nameOut,
                              SourceLoc *nameLoc) {
  base = parsePointer(base);

  if (check(TokenKind::L_PAREN) && !isTypeName(_peek) &&
      _peek.kind != TokenKind::R_PAREN) {

    advance();

    Type *inner = nullptr;
    std::string innerName;

    Type *placeholder = types.make(Type::INT);
    inner = parseDeclarator(placeholder, innerName, nameLoc);
    if (!inner)
      return nullptr;
    nameOut = innerName;

    expect(TokenKind::R_PAREN, "expected ')' in declarator");

    base = parseSuffix(base);
    if (!base)
      return nullptr;

    replacePlaceholder(inner, placeholder, base);
    return inner == placeholder ? base : inner;
  }

  if (check(TokenKind::IDENT)) {
    nameOut = _cur.text;
    if (nameLoc)
      *nameLoc = _cur.loc;
    advance();
  }

  return parseSuffix(base);
}

Type *Parser::parseSuffix(Type *base) {
  if (check(TokenKind::L_BRACKET))
    return parseArrayType(base);
  if (check(TokenKind::L_PAREN)) {
    Type *fn = parseFuncType(base);
    if (fn)
      fn->retType = parseSuffix(fn->retType);
    return fn;
  }
  return base;
}

Type *Parser::parseArrayType(Type *elemType) {
  expect(TokenKind::L_BRACKET, "expected '['");
  int size = -1;
  if (!check(TokenKind::R_BRACKET)) {
    Expr *e = parseExpr();
    if (auto *lit = dynamic_cast<IntLitExpr *>(e)) {
      if (lit->val > std::numeric_limits<int>::max())
        error(lit->loc, "array bound is too large");
      else
        size = static_cast<int>(lit->val);
    } else if (!_diag.hasErrors())
      error(e ? e->loc : _cur.loc,
            "only integer literal array bounds are supported");
  }
  expect(TokenKind::R_BRACKET, "expected ']'");
  return types.arrayOf(parseSuffix(elemType), size);
}

Type *Parser::parseFuncType(Type *retType) {
  expect(TokenKind::L_PAREN, "expected '('");
  std::vector<Type *> params;
  std::vector<ParamDecl *> paramDecls;
  bool variadic = false;
  const bool hasPrototype = !check(TokenKind::R_PAREN);

  if (!check(TokenKind::R_PAREN)) {
    if (check(TokenKind::KW_VOID) && _peek.kind == TokenKind::R_PAREN) {
      advance();
    } else {
      do {
        if (check(TokenKind::ELLIPSIS)) {
          advance();
          variadic = true;
          break;
        }
        SourceLoc paramLoc = _cur.loc;
        Qualifiers pq = parseQualifiers();
        const bool recordSpecifier =
            check(TokenKind::KW_STRUCT) || check(TokenKind::KW_UNION);
        Type *ptype = parseTypeSpec();
        if (!ptype) {
          error(_cur.loc, "expected parameter type");
          return nullptr;
        }
        Qualifiers trailing = parseQualifiers();
        pq.isConst = pq.isConst || trailing.isConst || ptype->quals.isConst;
        pq.isVolatile =
            pq.isVolatile || trailing.isVolatile || ptype->quals.isVolatile;
        ptype = types.qualified(ptype, pq);
        auto *body = recordSpecifier && ptype->recordDecl->hasBody()
                         ? ptype->recordDecl
                         : nullptr;
        std::string pname;
        ptype = parseDeclarator(ptype, pname);
        if (!ptype)
          return nullptr;
        params.push_back(ptype);
        auto *param = ast.create<ParamDecl>();
        param->loc = paramLoc;
        param->name = pname;
        param->type = ptype;
        param->inlineRecord = body;
        paramDecls.push_back(param);
      } while (match(TokenKind::COMMA));
    }
  }

  expect(TokenKind::R_PAREN, "expected ')'");
  if (_diag.hasErrors())
    return nullptr;
  Type *function = types.function(retType, std::move(params), variadic);
  function->hasPrototype = hasPrototype;
  _functionParams.emplace(function, std::move(paramDecls));
  return function;
}

FuncDecl *Parser::parseFuncDecl(Type *retType, const std::string &name,
                                SourceLoc &loc) {
  FuncDecl *fn = ast.create<FuncDecl>();
  fn->loc = loc;
  fn->name = name;
  fn->type = retType;
  const auto params = _functionParams.find(retType);
  if (params != _functionParams.end())
    fn->params = params->second;

  if (check(TokenKind::L_BRACE)) {
    auto savedTypedefs = _typedefs;

    for (auto *param : fn->params)
      _typedefs.erase(param->name);

    fn->body = parseCompoundStmt();
    _typedefs = std::move(savedTypedefs);
  }

  return fn;
}

VarDecl *Parser::parseVarDecl(Type *baseType, const std::string &name,
                              SourceLoc &loc, bool global) {
  auto *var = ast.create<VarDecl>();

  var->loc = loc;
  var->name = name;
  var->type = baseType;
  var->isGlobal = global;

  if (match(TokenKind::ASSIGN)) {
    var->init = parseInitializer();

    if (!var->init)
      return nullptr;
  }

  return var;
}

Type *Parser::parseEnum() {
  expect(TokenKind::KW_ENUM, "expected 'enum'");
  Type *t = types.make(Type::ENUM);

  if (check(TokenKind::IDENT)) {
    t->tag = _cur.text;
    advance();
  }

  if (match(TokenKind::L_BRACE)) {
    error(_cur.loc, "enum definitions are not implemented yet");
    int depth = 1;
    while (depth > 0 && !_cur.isEof()) {
      if (match(TokenKind::L_BRACE)) {
        ++depth;
      } else if (match(TokenKind::R_BRACE)) {
        --depth;
      } else {
        advance();
      }
    }
  }

  return t;
}
