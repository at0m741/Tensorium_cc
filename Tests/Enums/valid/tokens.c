typedef enum {
  TOKEN_INT,
  TOKEN_FLOAT,
  TOKEN_IDENT = 10,
  TOKEN_EOF,
} TokenKind;

TokenKind current = TOKEN_IDENT;

TokenKind advance(TokenKind token) {
  return token + 1;
}

int main(void) {
  TokenKind token = TOKEN_IDENT;
  int buffer[TOKEN_EOF];
  buffer[token] = TOKEN_FLOAT;
  if (TOKEN_INT != 0 || TOKEN_FLOAT != 1 || TOKEN_EOF != 11)
    return 1;
  if (sizeof(buffer) != 11 * sizeof(int) || buffer[current] != 1)
    return 2;
  return advance(current) != TOKEN_EOF;
}
