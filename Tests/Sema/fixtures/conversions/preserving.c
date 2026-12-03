int take_int(int value);

long long widening(int value) {
    return value;
}

int fitting_constants(void) {
    signed char low = -128;
    signed char high = 127;
    unsigned char byte = 255;
    unsigned short large = 65535;
    int negative = -2147483648LL;
    int positive = 2147483647LL;
    int computed = 2LL * 3LL;
    char items[] = {1, 2, 3};
    take_int(7LL);
    return computed;
}

int object_size(void) {
    return sizeof(int);
}

int unevaluated(long long value) {
    return sizeof(take_int(value));
}

char logical_not(int value) { return !value; }
char comparison(int value) { return value > 0; }
char logical_and(int value) { return value && 1; }
char logical_or(int value) { return value || 0; }

long pointer_difference(const char *end, const char *begin) {
    return end - begin;
}
