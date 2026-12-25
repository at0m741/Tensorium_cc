#ifndef DEBUG
#error DEBUG is missing
#endif

#ifndef SIZE
#error SIZE is missing
#endif

#ifdef LEGACY
#error LEGACY should be undefined
#endif

#if __STDC_VERSION__ != 199901L
#error Expected C99
#endif

int main(void) { return SIZE - 64; }
