extern int inherited[8];
int inherited[] = {1, 2};
extern int inferred[];
int inferred[] = {3, 4, 5};
int zeros[4096] = {0};
const int readonly[] = {-3, 10};
unsigned char bytes[4] = {257, -1};
unsigned long wide[] = {1, 2};
int scalar = {42};
int *pointer = {0};
static const float near_tie = {1.0000000596046447753906250001f};
double negative_zero = {-0.0};
double widened[] = {0.1f, 1, -2.0};
float signs[3] = {-0.0f};
float float_zeros[4096] = {0.0f};
double local_double(double x) {
  double data[8] = {x, -2};
  return data[7];
}
int external_value(void);
int local_copy(int value) {
  int data[4096] = {value, external_value()};
  return data[4095];
}
int loop_copy(int count) {
  for (int i = 0; i < count; i++) {
    int data[4096] = {external_value()};
    data[4095] = 1;
  }
  return 0;
}
int update(int value) {
  int data[] = {(value = 7), 2};
  return value + data[0];
}
int scalar_ssa(int value) {
  int copy = {value};
  return copy + copy;
}
