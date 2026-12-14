#include <limits.h>

int main(void) {
  return CHAR_BIT != 8 || INT_MAX != 2147483647 || UINT_MAX + 1U != 0 ||
         ULONG_MAX + 1UL != 0;
}
