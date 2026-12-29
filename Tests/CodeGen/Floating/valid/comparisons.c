int smaller(float x, double y) {
    if (x < y)
        return 1;
    return 0;
}

int main(void) {
    // Narrowing the double operand would lose the low bit.
    if (!smaller(16777216.0f, 16777217.0))
        return 1;
    if (4000000001U <= 1.0 || -1 >= 0.25f)
        return 2;
    if (-0.0f != 0.0 || 0.0 > -0.0f)
        return 3;

    float x = 1.0f;
    double y = 2.0;
    int result = (x++ < y++) + 4;
    if (result != 5 || x != 2.0f || y != 3.0)
        return 4;
    if (x++ == y++)
        return 5;
    if (x != 3.0f || y != 4.0)
        return 6;
    return 0;
}
