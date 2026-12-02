#define WORD "ab"
char *literal(void) { return "A\0B"; }
int main(void) {
  if ("abc"[0] != 'a' || "abc"[2] != 'c' || "abc"[3] != '\0')
    return 1;
  if (""[0] != '\0' || sizeof("") != 1 || sizeof("abc") != 4)
    return 2;
  if ("A\0B"[1] != 0 || "A\0B"[2] != 'B' || "A\0B"[3] != 0 ||
      sizeof("A\0B") != 4)
    return 3;
  if ("\n\t\\\"\'"[0] != 10 || "\n\t\\\"\'"[2] != 92 || "\n\t\\\"\'"[4] != 39)
    return 4;
  if ("\101\x42\377"[0] != 'A' || "\101\x42\377"[1] != 'B' ||
      "\101\x42\377"[2] != -1)
    return 5;
  if ((WORD "cd")[2] != 'c' ||
      ("\x41"
       "B")[1] != 'B' ||
      sizeof(WORD "cd") != 5)
    return 6;
  char *saved = literal();
  for (int i = 0; i < 3; i++) {
    if (literal() != saved || literal()[2] != 'B')
      return 7;
  }
  "discarded";
  return 0;
}
