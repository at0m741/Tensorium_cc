int main(void) {
  char first[] = "Hello";
  char second[] = "Hello";
  char padded[4096] = "Hi";
  char exact[5] = "Hello";
  const char readonly[] = "fixed";
  unsigned char bytes[] = "\377\0A";
  char empty[] = "";
  first[0] = 'h';
  if (second[0] != 'H' || first[0] != 'h' || first == second)
    return 1;
  if (sizeof(first) != 6 || sizeof(padded) != 4096 || padded[4095] != 0)
    return 2;
  if (sizeof(exact) != 5 || exact[4] != 'o' || readonly[5] != 0)
    return 3;
  if (sizeof(bytes) != 4 || bytes[0] != 255 || bytes[1] != 0 ||
      bytes[2] != 'A' || bytes[3] != 0)
    return 4;
  if (sizeof(empty) != 1 || empty[0] != 0)
    return 5;
  padded[4095] = 'x';
  exact[0] = '!';
  if (padded[4095] != 'x' || exact[0] != '!')
    return 6;
  return 0;
}
