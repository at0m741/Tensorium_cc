int truncate_value(double x) { return x; }

double widen(float x) { return x; }

int main(void) {
    float fraction = 42.875;
    if (truncate_value(fraction) != 42)
        return 1;

    double negative = -17;
    if ((int)(float)negative != -17)
        return 2;

    unsigned int high = 4000000001U;
    double exact = high;
    if ((unsigned int)exact != high)
        return 3;

    // Rounding to binary32 before widening loses the low bit.
    if ((int)widen(16777217) != 16777216)
        return 4;

    _Bool truth = .25f;
    if (!truth || (_Bool)0.0 || (int)(double)truth != 1)
        return 5;

    int evaluations = 0;
    double stored;
    stored = (float)++evaluations;
    if (evaluations != 1 || (int)stored != 1)
        return 6;

    return 0;
}
