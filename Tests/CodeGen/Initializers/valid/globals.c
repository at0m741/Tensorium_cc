int inferred[] = {1, 2, 3};
int padded[8] = {
    1,
    2,
};
int zeros[4096] = {0};
const int readonly[] = {-3, 5 * 2};
unsigned char bytes[4] = {257, -1};
unsigned long long wide[] = {1ULL << 63, 7};
int scalar = {42};
int *null_pointer = {0};
int *element_pointer = {&inferred[1]};
char text[] = {"Hi"};
int main(void) {
  if (sizeof(inferred) != 3 * sizeof(int) || inferred[2] != 3)
    return 1;
  if (padded[0] != 1 || padded[1] != 2 || padded[2] != 0 || padded[7] != 0)
    return 2;
  if (zeros[0] != 0 || zeros[4095] != 0 || readonly[0] != -3 ||
      readonly[1] != 10)
    return 3;
  if (bytes[0] != 1 || bytes[1] != 255 || bytes[3] != 0 ||
      wide[0] != (1ULL << 63))
    return 4;
  if (scalar != 42 || null_pointer != 0 || element_pointer != &inferred[1])
    return 5;
  if (sizeof(text) != 3 || text[2] != 0)
    return 6;
  inferred[0] = 9;
  if (inferred[0] != 9)
    return 7;
  return 0;
}
