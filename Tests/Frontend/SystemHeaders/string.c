#include <string.h>

int main(void) {
  char copy[6];
  memcpy(copy, "hello", sizeof copy);
  return strlen(copy) != 5 || strcmp(copy, "hello") != 0;
}
