#include <custom.h>
#if SDK_VALUE != 42
#error unexpected sysroot
#endif
int main(void) { return SDK_VALUE - 42; }
