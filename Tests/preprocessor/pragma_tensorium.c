int main(void) {
    int a[64];

    #pragma tensorium loop analyze
    #pragma tensorium loop vectorize(width=4)
    for (int i = 0; i < 64; ++i)
        a[i] = i;

    return 0;
}
