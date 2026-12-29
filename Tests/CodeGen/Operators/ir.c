int signed_div(int a, int b) { return a / b; }
unsigned unsigned_div(unsigned a, unsigned b) { return a / b; }
int signed_rem(int a, int b) { return a % b; }
unsigned unsigned_rem(unsigned a, unsigned b) { return a % b; }
int signed_shift(int a, long b) { return a >> b; }
unsigned unsigned_shift(unsigned a, int b) { return a >> b; }
long wide_shift(long a, int b) { return a << b; }
int lazy_and(int condition, int *pointer) { return condition && *pointer; }
int lazy_or(int condition, int *pointer) { return condition || *pointer; }
int choose(int condition, int *a, int *b) { return condition ? *a : *b; }
int compound(int *pointer, int value) { return *pointer /= value; }
int lazy_condition(int condition, int *pointer) {
  if (condition && *pointer)
    return 1;
  return 0;
}
int compare_signed(int a, int b) { return a < b ? 1 : 0; }
int compare_unsigned(unsigned a, unsigned b) { return a < b ? 1 : 0; }
int compare_pointer(int *a, int *b) { return a < b ? 1 : 0; }
int compare_mixed(float a, double b) { return a < b ? 1 : 0; }
