int length(const char *text) {
    const char *end = text;
    while (*end)
        ++end;
    return end - text;
}

int narrowed(long long value) { return value; }

int main(void) {
    return length("Bonjour") != narrowed(7LL);
}
