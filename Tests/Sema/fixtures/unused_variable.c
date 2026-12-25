int main(void) {
    int unused = 42;
    int used = 10;

    {
        int nested_unused = 5;
    }

    for (int i = 0, j = 0; i < 10; ++i) {
        used += i;
    }

    int size_only;
    (void)sizeof(size_only);

    return used;
}
