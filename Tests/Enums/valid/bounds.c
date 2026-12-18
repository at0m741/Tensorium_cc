enum { SHIFT = 2, COUNT = 1 << SHIFT, LAST = COUNT - 1, ALIAS = LAST };
int table[COUNT + 1] = {LAST, SHIFT, COUNT, ALIAS};
enum { LENGTH = sizeof(table) / sizeof(table[0]), SAFE = 1 ? LENGTH : 1 / 0 };

int read_last(int values[SAFE]) {
  return values[LAST];
}

int main(void) {
  int matrix[2 + 1][(int)sizeof(int) + 1];
  matrix[SHIFT][COUNT] = read_last(table);
  if (matrix[2][4] != 3 || table[COUNT] != 0)
    return 1;
  return sizeof(matrix) != 3 * 5 * sizeof(int) || SAFE != 5;
}
