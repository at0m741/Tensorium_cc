int classify(double value) {
    if (value)
        return 1;
    return 0;
}

int main(void) {
    if (classify(0.0) || classify(-0.0) || !classify(-0.125))
        return 1;

    float step = -0.75f;
    int count = 0;
    while (step) {
        step += 0.25f;
        if (++count > 3)
            return 2;
    }
    if (count != 3)
        return 3;

    for (double remaining = 1.5; remaining; remaining -= 0.5) {
        if (--count < 0)
            return 4;
    }
    if (count != 0)
        return 5;

    // Test the old value once, even when the branch is skipped.
    float x = -0.0f;
    if (x++)
        return 6;
    if (x != 1.0f)
        return 7;

    int calls = 0;
    if (0.0f && ++calls)
        return 8;
    int truth = -0.5 || ++calls;
    if (truth != 1 || calls != 0)
        return 9;
    if (!x || !(-0.0) != 1)
        return 10;

    double chosen = x ? 2.5f : ++calls;
    if (chosen != 2.5 || calls != 0)
        return 11;
    return 0;
}
