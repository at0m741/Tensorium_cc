int printf(const char *format, ...);

double values[] = {1, 2};
extern float samples[6];
float samples[] = {{-1.25}, 2, 0.1f, 3.0f / 2};
static const double precise = {1.0000000000000002};
static float scale = (1 + 2.0) * 0.5;
double widened = 0.1f;
double rounded = (float)16777217.0;
double difference = 16777217.0 - 16777216.0f;
double unsigned_value = 4000000001U;
float signed_value = -7;
double zeros[4096] = {0};
float signs[2] = {-0.0f};
double negative_zero = -0.0;
double selected = 0.0 ? 1.0 / 0.0 : 2.5;
int calls;

float next(void) {
  ++calls;
  return scale;
}

int main(void) {
  if (sizeof(values) != 2 * sizeof(double) || values[1] != 2.0)
    return 1;
  if (sizeof(samples) != 6 * sizeof(float) || samples[0] != -1.25f ||
      samples[1] != 2 || samples[2] != 0.1f || samples[3] != 1.5f ||
      samples[4] || samples[5] || zeros[4095])
    return 2;
  if (precise <= 1.0 || widened != (double)0.1f || widened == 0.1 ||
      rounded != 16777216.0 || difference != 1 ||
      unsigned_value != 4000000001.0 || signed_value != -7.0f)
    return 3;
  double local[] = {next(), -2, values[0] + scale};
  if (calls != 1 || sizeof(local) != 3 * sizeof(double) ||
      local[0] != 1.5 || local[1] != -2 || local[2] != 2.5)
    return 4;
  for (int i = 0; i < 3; ++i) {
    float buffer[10] = {next(), i};
    if (buffer[0] != 1.5f || buffer[1] != i || buffer[2] || buffer[9])
      return 5;
    buffer[9] = 4;
  }
  scale += 1;
  samples[4] = scale;
  if (calls != 4 || samples[4] != selected)
    return 6;
  double padded[2] = {negative_zero};
  printf("%.1f %.1f %.1f %.1f\n", signs[0], signs[1], padded[0], padded[1]);
  return 0;
}
