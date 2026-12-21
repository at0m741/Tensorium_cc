typedef enum { TOKEN_INT, TOKEN_FLOAT, TOKEN_STRING = 10 } TokenKind;

int get_size(TokenKind token) {
  switch (token) {
  case TOKEN_INT:
  case TOKEN_FLOAT:
    return 4;
  case TOKEN_STRING:
    return 8;
  default:
    return -1;
  }
}

int main(void) {
  if (get_size(TOKEN_INT) != 4 || get_size(TOKEN_FLOAT) != 4)
    return 1;
  if (get_size(TOKEN_STRING) != 8 || get_size(7) != -1)
    return 2;
  return 0;
}
