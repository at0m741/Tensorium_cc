int main(void) {
  int count = 0;
  for (int i = 0; i < 10; i++) {
    char scratch[8] = "Ab";
    if (scratch[0] != 'A' || scratch[7] != 0)
      return 1;
    scratch[0] = 'x';
    scratch[7] = 'y';
    if (i % 2)
      continue;
    count++;
  }
  if (count != 5)
    return 2;
  int i = 0;
  while (i < 4) {
    if (i < 3) {
      char nested[] = "Hi";
      if (nested[0] != 'H' || nested[2] != 0)
        return 3;
      nested[0] = 'x';
      nested[2] = 'y';
    }
    i++;
  }
  return 0;
}
