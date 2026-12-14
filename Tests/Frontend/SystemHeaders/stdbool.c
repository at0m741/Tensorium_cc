#include <stdbool.h>

int main(void) {
  bool enabled = true;
  bool disabled = false;
  bool converted = 42;
  return !enabled || disabled || converted != 1 || sizeof(bool) != 1;
}
