#include <stddef.h>

struct Item {
  char tag;
  int value;
};

int *global = NULL;
size_t value_offset = offsetof(struct Item, value);

int main(void) {
  char data[8];
  size_t size = sizeof data;
  ptrdiff_t distance = &data[7] - data;
  void *p = NULL;
  return size != 8 || distance != 7 || p != NULL || global != NULL ||
         value_offset != 4;
}
