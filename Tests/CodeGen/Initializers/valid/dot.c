int printf(const char *format, ...);

double coefficients[] = {1.5, 2.0, 3.5};

double dot(double *a, double *b, int n) {
  double sum = 0.0;
  for (int i = 0; i < n; ++i)
    sum += a[i] * b[i];
  return sum;
}

int main(void) {
  double values[] = {2.0, 4.0, 6.0};
  double result = dot(coefficients, values, 3);
  printf("Result = %f\n", result);
  return result != 32.0;
}
