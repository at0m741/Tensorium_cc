#include <assert.h>

int main(void) {
  int count = 0;
  assert(++count == 1);
#define NDEBUG
#include <assert.h>
  assert(++count == 2);
  return count != 1;
}
