char message[] = "Hello";
char padded[16] = "Hello";
char exact[5] = "Hello";
const char readonly[] = "fixed";
signed char signed_bytes[] = "\377A";
unsigned char unsigned_bytes[4] = "\377A";
char embedded[] = "A\0B";
char empty[] = "";
char adjacent[] = "Hel"
                  "lo";
int main(void) {
  if (sizeof(message) != 6 || sizeof(padded) != 16 || sizeof(exact) != 5)
    return 1;
  if (message[5] != 0 || exact[4] != 'o' || padded[5] != 0 || padded[15] != 0)
    return 2;
  if (readonly[0] != 'f' || readonly[5] != 0)
    return 3;
  if (signed_bytes[0] != -1 || unsigned_bytes[0] != 255 ||
      unsigned_bytes[3] != 0)
    return 4;
  if (sizeof(embedded) != 4 || embedded[1] != 0 || embedded[2] != 'B' ||
      embedded[3] != 0)
    return 5;
  if (sizeof(empty) != 1 || empty[0] != 0 || adjacent[4] != 'o')
    return 6;
  message[0] = 'h';
  padded[15] = 'x';
  exact[4] = '!';
  if (message[0] != 'h' || padded[15] != 'x' || exact[4] != '!')
    return 7;
  return 0;
}
