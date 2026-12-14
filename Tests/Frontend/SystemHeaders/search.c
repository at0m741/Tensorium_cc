#define ORDERED <ordered.h>
#if !__has_include(ORDERED) || __has_include(<tensorium_missing.h>)
#error invalid header probe
#endif
#include ORDERED
#warning user warning
int main(void) { return USER_VALUE + SYSTEM_VALUE - 42; }
