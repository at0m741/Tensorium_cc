
int prototype(int a, int b);

int add(int a, int b, int unused) { return a + b; }

int ignore(int value) {
  (void)value;
  return 0;
}

int size(int value) { return (int)sizeof(value); }

int main(int argc, char **argv) { return add(argc, 2, 3); }
