struct Large {
    long long elements[2147483647][2147483647];
};

unsigned long bytes(void) { return sizeof(struct Large); }
