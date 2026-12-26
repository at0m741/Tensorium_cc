#include "cc1/Lex/Lexer.hpp"
#include "cc1/Lex/Token.hpp"
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>

Lexer::Lexer(const std::string &source, const char *filename,
             DiagnosticEngine &diagnostics, const LangOptions &options,
             SourceLoc start, std::vector<SourceLoc> sourceLocations)
    : _src(source), _filename(filename), _diagnostics(diagnostics),
      _allowLineComments(options.allowLineComments),
      _sourceLocations(std::move(sourceLocations)),
      _col(start.col ? start.col : 1), _line(start.line ? start.line : 1) {}

const std::unordered_map<std::string, TokenKind> Lexer::_keywords = {
    {"auto", TokenKind::KW_AUTO},         {"break", TokenKind::KW_BREAK},
    {"case", TokenKind::KW_CASE},         {"char", TokenKind::KW_CHAR},
    {"const", TokenKind::KW_CONST},       {"continue", TokenKind::KW_CONTINUE},
    {"default", TokenKind::KW_DEFAULT},   {"do", TokenKind::KW_DO},
    {"double", TokenKind::KW_DOUBLE},     {"else", TokenKind::KW_ELSE},
    {"enum", TokenKind::KW_ENUM},         {"extern", TokenKind::KW_EXTERN},
    {"float", TokenKind::KW_FLOAT},       {"for", TokenKind::KW_FOR},
    {"goto", TokenKind::KW_GOTO},         {"if", TokenKind::KW_IF},
    {"int", TokenKind::KW_INT},           {"long", TokenKind::KW_LONG},
    {"register", TokenKind::KW_REGISTER}, {"return", TokenKind::KW_RETURN},
    {"short", TokenKind::KW_SHORT},       {"signed", TokenKind::KW_SIGNED},
    {"sizeof", TokenKind::KW_SIZEOF},     {"static", TokenKind::KW_STATIC},
    {"struct", TokenKind::KW_STRUCT},     {"switch", TokenKind::KW_SWITCH},
    {"typedef", TokenKind::KW_TYPEDEF},   {"union", TokenKind::KW_UNION},
    {"unsigned", TokenKind::KW_UNSIGNED}, {"void", TokenKind::KW_VOID},
    {"volatile", TokenKind::KW_VOLATILE}, {"while", TokenKind::KW_WHILE},
};

char Lexer::cur() const { return _pos < _src.size() ? _src[_pos] : '\0'; }

char Lexer::look(int offset) const {
  size_t p = _pos + offset;
  return p < _src.size() ? _src[p] : '\0';
}

char Lexer::advance() {
  char c = cur();
  ++_pos;

  if (c == '\n') {
    ++_line;
    _col = 1;
  } else {
    ++_col;
  }

  return c;
}

SourceLoc Lexer::loc() const {
  if (_pos < _sourceLocations.size())
    return _sourceLocations[_pos];
  return {_filename, _line, _col};
}

Token Lexer::make(TokenKind k, std::string text) {
  return Token(k, std::move(text), loc());
}

Token Lexer::Error(const std::string &msg, SourceLoc location, size_t length) {
  _diagnostics.error(location, msg, length);
  return Token(TokenKind::ERROR, "", location);
}

std::optional<Token> Lexer::skipWhiteSpaceAndComments() {
  while (_pos < _src.size()) {
    if (std::isspace(cur())) {
      advance();
    } else if (_allowLineComments && cur() == '/' && look() == '/') {
      while (_pos < _src.size() && cur() != '\n' && cur() != '\r')
        advance();
    } else if (cur() == '/' && look() == '*') {
      SourceLoc start = loc();
      advance();
      advance();

      bool closed = false;
      while (_pos < _src.size()) {
        if (cur() == '*' && look() == '/') {
          advance();
          advance();
          closed = true;
          break;
        }
        advance();
      }
      if (!closed)
        return Error("unterminated block comment", start, 2);
    } else
      break;
  }
  return std::nullopt;
}

Token Lexer::lexIdent() {
  SourceLoc tmp = loc();
  std::string s;

  while (std::isalnum(cur()) || cur() == '_') {
    s += advance();
  }
  auto it = _keywords.find(s);
  TokenKind k = (it != _keywords.end()) ? it->second : TokenKind::IDENT;
  return Token(k, s, tmp);
}

Token Lexer::lexNumber() {
  SourceLoc tmp = loc();
  std::string s;
  bool isFloat = false;

  if (cur() == '0' && (look() == 'x' || look() == 'X')) {
    s += advance();
    s += advance();
    while (std::isxdigit(cur()))
      s += advance();
  } else {
    while (std::isdigit(cur()))
      s += advance();
    if (cur() == '.') {
      isFloat = true;
      s += advance();
      while (std::isdigit(cur()))
        s += advance();
    }
    if (cur() == 'e' || cur() == 'E') {
      isFloat = true;
      s += advance();
      if (cur() == '+' || cur() == '-')
        s += advance();
      while (std::isdigit(cur()))
        s += advance();
    }
  }

  const size_t numericLength = s.size();
  while (cur() == 'u' || cur() == 'U' || cur() == 'l' || cur() == 'L' ||
         cur() == 'f' || cur() == 'F')
    s += advance();

  Token tok(isFloat ? TokenKind::FLOAT_LIT : TokenKind::INT_LIT, s, tmp);
  try {
    size_t consumed = 0;
    const std::string numericPart = s.substr(0, numericLength);
    if (isFloat) {
      // std::stod throws on ERANGE even for nonzero subnormal doubles.
      char *end = nullptr;
      errno = 0;
      tok.float_val = std::strtod(numericPart.c_str(), &end);
      consumed = end - numericPart.c_str();
      if (!std::isfinite(tok.float_val) ||
          (errno == ERANGE && tok.float_val == 0.0))
        return Error("numeric literal is out of range", tmp, s.size());
    } else
      tok.int_val = std::stoull(numericPart, &consumed, 0);
    if (consumed != numericLength)
      return Error("invalid numeric literal", tmp, s.size());
  } catch (const std::invalid_argument &) {
    return Error("invalid numeric literal", tmp, s.size());
  } catch (const std::out_of_range &) {
    return Error("numeric literal is out of range", tmp, s.size());
  }
  return tok;
}

std::optional<Token> Lexer::lexLiteralByte(char &value) {
  if (cur() != '\\') {
    value = advance();
    return std::nullopt;
  }
  SourceLoc escape = loc();
  const size_t start = _pos;
  advance();
  switch (cur()) {
  case 'a':
    value = '\a';
    break;
  case 'b':
    value = '\b';
    break;
  case 'f':
    value = '\f';
    break;
  case 'n':
    value = '\n';
    break;
  case 'r':
    value = '\r';
    break;
  case 't':
    value = '\t';
    break;
  case 'v':
    value = '\v';
    break;
  case '\\':
    value = '\\';
    break;
  case '\'':
    value = '\'';
    break;
  case '"':
    value = '"';
    break;
  case '?':
    value = '?';
    break;
  default: {
    unsigned base = 8;
    unsigned maxDigits = 3;
    if (cur() == 'x') {
      base = 16;
      maxDigits = std::numeric_limits<unsigned>::max();
      advance();
    } else if (cur() < '0' || cur() > '7') {
      return Error("invalid escape sequence", escape, 2);
    }
    unsigned number = 0;
    unsigned digits = 0;
    bool overflow = false;
    while (digits < maxDigits) {
      char c = cur();
      unsigned digit =
          c >= '0' && c <= '9'   ? static_cast<unsigned>(c - '0')
          : c >= 'a' && c <= 'f' ? static_cast<unsigned>(c - 'a' + 10)
          : c >= 'A' && c <= 'F' ? static_cast<unsigned>(c - 'A' + 10)
                                 : 16;
      if (digit >= base)
        break;
      // Saturate on overflow so arbitrarily long hex escapes cannot wrap.
      overflow |= number > (255U - digit) / base;
      if (!overflow)
        number = number * base + digit;
      ++digits;
      advance();
    }
    if (!digits)
      return Error("hex escape requires at least one hexadecimal digit", escape,
                   _pos - start);
    if (overflow)
      return Error("escape sequence is out of range for an 8-bit character",
                   escape, _pos - start);
    value = static_cast<char>(number);
    return std::nullopt;
  }
  }
  advance();
  return std::nullopt;
}

Token Lexer::lexChar() {
  SourceLoc tmp = loc();
  advance();
  const size_t contentStart = _pos;
  if (cur() == '\0' || cur() == '\n')
    return Error("unterminated character literal", tmp);
  if (cur() == '\'')
    return Error("empty character literal", tmp, 2);
  char value;
  if (auto error = lexLiteralByte(value))
    return *error;
  if (cur() != '\'')
    return Error("unterminated character literal", tmp);
  const std::string text = _src.substr(contentStart, _pos - contentStart);
  advance();
  Token tok(TokenKind::CHAR_LIT, text, tmp);
  tok.char_val = value;
  return tok;
}

Token Lexer::lexString() {
  SourceLoc tmp = loc();
  std::string bytes;
  advance();
  const size_t contentStart = _pos;
  while (_pos < _src.size() && cur() != '"') {
    if (cur() == '\0' || cur() == '\n')
      return Error("unterminated string literal", tmp);
    char value;
    if (auto error = lexLiteralByte(value))
      return *error;
    bytes.push_back(value);
  }
  if (cur() != '"')
    return Error("unterminated string literal", tmp);
  const std::string text = _src.substr(contentStart, _pos - contentStart);
  advance();
  Token tok(TokenKind::STRING_LIT, text, tmp);
  tok.str_val = std::move(bytes);
  return tok;
}

Token Lexer::lexPunct() {
  SourceLoc tmp = loc();
  char c = cur();
  char n = look();
  auto makePunct = [&](TokenKind kind, const char *text) {
    return Token(kind, text, tmp);
  };

  switch (c) {
  case '(':
    advance();
    return makePunct(TokenKind::L_PAREN, "(");
  case ')':
    advance();
    return makePunct(TokenKind::R_PAREN, ")");
  case '{':
    advance();
    return makePunct(TokenKind::L_BRACE, "{");
  case '}':
    advance();
    return makePunct(TokenKind::R_BRACE, "}");
  case '[':
    advance();
    return makePunct(TokenKind::L_BRACKET, "[");
  case ']':
    advance();
    return makePunct(TokenKind::R_BRACKET, "]");
  case ';':
    advance();
    return makePunct(TokenKind::SEMICOLON, ";");
  case ':':
    advance();
    return makePunct(TokenKind::COLON, ":");
  case ',':
    advance();
    return makePunct(TokenKind::COMMA, ",");
  case '?':
    advance();
    return makePunct(TokenKind::QUESTION, "?");
  case '~':
    advance();
    return makePunct(TokenKind::TILDE, "~");

  case '.':
    if (n == '.' && look(2) == '.') {
      advance();
      advance();
      advance();
      return makePunct(TokenKind::ELLIPSIS, "...");
    }
    advance();
    return makePunct(TokenKind::DOT, ".");

  case '#':
    if (n == '#') {
      advance();
      advance();
      return makePunct(TokenKind::HASHHASH, "##");
    }
    advance();
    return makePunct(TokenKind::HASH, "#");

  case '+':
    if (n == '+') {
      advance();
      advance();
      return makePunct(TokenKind::PLUSPLUS, "++");
    }
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::PLUS_ASSIGN, "+=");
    }
    advance();
    return makePunct(TokenKind::PLUS, "+");

  case '-':
    if (n == '-') {
      advance();
      advance();
      return makePunct(TokenKind::MINUSMINUS, "--");
    }
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::MINUS_ASSIGN, "-=");
    }
    if (n == '>') {
      advance();
      advance();
      return makePunct(TokenKind::ARROW, "->");
    }
    advance();
    return makePunct(TokenKind::MINUS, "-");

  case '*':
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::MUL_ASSIGN, "*=");
    }
    advance();
    return makePunct(TokenKind::MUL, "*");

  case '/':
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::DIV_ASSIGN, "/=");
    }
    advance();
    return makePunct(TokenKind::DIV, "/");

  case '%':
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::MOD_ASSIGN, "%=");
    }
    advance();
    return makePunct(TokenKind::MOD, "%");

  case '&':
    if (n == '&') {
      advance();
      advance();
      return makePunct(TokenKind::AMPAMP, "&&");
    }
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::AMP_ASSIGN, "&=");
    }
    advance();
    return makePunct(TokenKind::AMP, "&");

  case '|':
    if (n == '|') {
      advance();
      advance();
      return makePunct(TokenKind::PIPEPIPE, "||");
    }
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::PIPE_ASSIGN, "|=");
    }
    advance();
    return makePunct(TokenKind::PIPE, "|");

  case '^':
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::CARET_ASSIGN, "^=");
    }
    advance();
    return makePunct(TokenKind::CARET, "^");

  case '!':
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::NEQ, "!=");
    }
    advance();
    return makePunct(TokenKind::BANG, "!");

  case '=':
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::EQ, "==");
    }
    advance();
    return makePunct(TokenKind::ASSIGN, "=");

  case '<':
    if (n == '<') {
      if (look(2) == '=') {
        advance();
        advance();
        advance();
        return makePunct(TokenKind::LSHIFT_ASSIGN, "<<=");
      }
      advance();
      advance();
      return makePunct(TokenKind::LSHIFT, "<<");
    }
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::LEQ, "<=");
    }
    advance();
    return makePunct(TokenKind::LT, "<");

  case '>':
    if (n == '>') {
      if (look(2) == '=') {
        advance();
        advance();
        advance();
        return makePunct(TokenKind::RSHIFT_ASSIGN, ">>=");
      }
      advance();
      advance();
      return makePunct(TokenKind::RSHIFT, ">>");
    }
    if (n == '=') {
      advance();
      advance();
      return makePunct(TokenKind::GEQ, ">=");
    }
    advance();
    return makePunct(TokenKind::GT, ">");

  default:
    advance();
    return Error("unknown character", tmp);
  }
}

Token Lexer::next() {
  if (_hasPeek) {
    _hasPeek = false;
    return _peekTok;
  }

  if (auto error = skipWhiteSpaceAndComments())
    return *error;

  if (_pos >= _src.size())
    return make(TokenKind::END_OF_FILE, "");

  char c = cur();

  if (std::isalpha(c) || c == '_')
    return lexIdent();
  if (std::isdigit(c) || (c == '.' && std::isdigit(look())))
    return lexNumber();
  if (c == '\'')
    return lexChar();
  if (c == '"')
    return lexString();
  return lexPunct();
}

Token Lexer::peek() {
  if (!_hasPeek) {
    _peekTok = next();
    _hasPeek = true;
  }
  return _peekTok;
}

std::vector<Token> Lexer::tokenizeAll() {
  std::vector<Token> tokens;
  while (true) {
    Token t = next();
    tokens.push_back(t);
    if (t.isEof() || t.isError())
      break;
  }
  return tokens;
}
