#include <stdint.h>

int main(void) {
  int8_t a = INT8_MIN;
  uint16_t b = UINT16_MAX;
  uint64_t c = UINT64_MAX;
  return a != -128 || b != 65535 || c + UINT64_C(1) != 0 || SIZE_MAX != c;
}
