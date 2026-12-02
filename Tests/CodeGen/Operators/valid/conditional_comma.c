int state;
int calls;
int first = 3;
int second = 7;
void mark_first(void) { state = 1; }
void mark_second(void) { state = 2; }
int *pick(void) {
  calls++;
  return &first;
}
int choose(int flag, int *pointer, int denominator) {
  return flag ? *pointer : 12 / denominator;
}
int sum(int a, int b) { return a + b; }
int main(void) {
  if (choose(0, 0, 3) != 4 || choose(1, &first, 0) != 3)
    return 1;
  if ((1 ? (0 ? 2 : 3) : 4) != 3 || (1 ? -1 : 2U) != 4294967295U)
    return 2;
  long wide = 4294967296L;
  if ((0 ? 1 : wide) != wide)
    return 3;
  int *pointer = 0;
  pointer = pick();
  if (calls != 1 || pointer != &first)
    return 4;
  pointer = 0 ? &second : &first;
  void *opaque = 1 ? pointer : 0;
  if (opaque != &first)
    return 5;
  1 ? mark_first() : mark_second();
  if (state != 1)
    return 6;
  0 ? (mark_first(), mark_first()) : (mark_first(), mark_second());
  if (state != 2)
    return 7;
  int result = (mark_first(), mark_second(), state + 3);
  pointer = (mark_first(), &second);
  if (result != 5 || state != 1 || *pointer != 7)
    return 8;
  if (sum(1 ? 4 : 8, 0 || 3) != 5)
    return 9;
  int iterations = 0;
  for (mark_first(); iterations < 2;
       iterations++, (iterations == 1 ? mark_first() : mark_second())) {
  }
  if (state != 2 || iterations != 2)
    return 10;
  return 0;
}
