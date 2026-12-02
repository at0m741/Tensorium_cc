char *loop_literal(int count) {
  char *pointer = 0;
  for (int i = 0; i < count; i++)
    pointer = "loop";
  return pointer;
}
int main(void) {
  char *first = loop_literal(1);
  char *second = loop_literal(10000);
  if (first != second || first[0] != 'l' || second[4] != 0)
    return 1;
  return 0;
}
