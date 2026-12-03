int take_int(int value);

int pointer_length(const char *end, const char *begin) {
    return end - begin; /* warn64 */
}

int narrow_return(long long value) {
    return value; /* warn */
}

int conversion_contexts(long long value) {
    int local = value; /* warn */
    local = value; /* warn */
    take_int(value); /* warn */
    short items[] = {value}; /* warn */
    return local + items[0];
}

int global = 4294967296LL; /* warn */
unsigned char byte = 256; /* warn */
signed char signed_byte = 128; /* warn */
unsigned short negative_value = -1; /* warn */
int high_bit = 1ULL << 63; /* warn */

int target_long(long value) {
    return value; /* warn64 */
}
