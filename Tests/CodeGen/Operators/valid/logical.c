int calls;
int tick(int value) {
  calls++;
  return value;
}
int guarded(int enabled, int *pointer, int denominator) {
  return (enabled && *pointer) || (enabled && (7 / denominator));
}
int main(void) {
  if ((2 && 3) != 1 || (0 || 5) != 1 || (0 && 3) != 0 || (0 || 0) != 0)
    return 1;
  if (tick(0) && tick(1))
    return 2;
  if (calls != 1)
    return 3;
  if (!(tick(7) || tick(1)))
    return 4;
  if (calls != 2)
    return 5;
  if (!(tick(2) && tick(3)))
    return 6;
  if (calls != 4)
    return 7;
  int present = 4;
  if (guarded(0, 0, 0) != 0 || guarded(1, &present, 0) != 1)
    return 8;
  void *pointer = &present;
  if (!(pointer && &present) || (0 && (1 / 0)) || !(1 || (1 / 0)))
    return 9;
  if (!((tick(0) || tick(4)) && (tick(2) || tick(0))))
    return 10;
  if (calls != 7)
    return 11;
  return 0;
}
