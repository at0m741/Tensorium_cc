double weighted_sum(float *values, int size, double scale) {
    double sum = 0.0;
    for (int i = 0; i < size; ++i)
        sum += values[i] * scale;
    return sum;
}

int main(void) {
    float values[2];
    values[0] = -3.5f;
    values[1] = +1.25f;
    if ((_Bool)(weighted_sum(values, 2, 2.0) + 4.5))
        return 1;

    int i = 0;
    float result = (values[i++] /= 2);
    if (i != 1 || (_Bool)(result + 1.75f) || (_Bool)(values[0] - result))
        return 2;

    double x = 1.5;
    x *= 4U;
    x -= .5f;
    if ((_Bool)(x++ - 5.5) || (_Bool)(--x - 5.5))
        return 3;
    if ((_Bool)(++values[1] - 2.25f) || (_Bool)(values[1]-- - 2.25f) ||
        (_Bool)(values[1] - 1.25f))
        return 4;

    // Compute in double before narrowing the result back to float.
    float large = 16777216.0f;
    if ((_Bool)((large -= 16777217.0) + 1.0f))
        return 5;

    int n = 7;
    if ((n *= 1.5) != 10 || n != 10)
        return 6;
    if ((int)(-3.5 / 2 + 3 * 1.25f) != 2)
        return 7;
    return 0;
}
