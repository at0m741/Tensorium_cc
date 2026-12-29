#include <stdint.h>
#include <string.h>
#include <math.h>

float identity_f32(float);
double identity_f64(double);
float half(void);
double exponent(void);
double fraction(void);
float smallest_f32(void);
double smallest_f64(void);
float tie(void);
float above_tie(void);
float call_f32(void);
double call_f64(void);
double from_float(float);
float from_double(double);
float from_signed(int);
double from_unsigned(unsigned int);
int to_signed(double);
unsigned int to_unsigned(double);
int to_bool(double);
long to_long(float);
double from_ull(unsigned long long);
unsigned long long to_ull(double);
float add_f32(float, float);
double sub_f64(double, float);
float mul_f32(int, float);
double div_f64(unsigned int, double);
float negate_f32(float);
double negate_f64(double);
float positive_f32(float);
int eq_f32(float, float);
int ne_f64(double, double);
int lt_f32(float, float);
int gt_f64(double, double);
int le_f32(float, float);
int ge_f64(double, double);
int condition_f32(float);
int condition_f64(double);

float external_f32(float value) { return value + 1.0f; }
double external_f64(double value) { return value + 0.5; }

static uint32_t bits32(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static uint64_t bits64(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

int main(void) {
    if (bits32(identity_f32(-0.0f)) != bits32(-0.0f) ||
        bits64(identity_f64(-0.0)) != bits64(-0.0))
        return 1;
    if (half() != .5f || exponent() != 125.0 || fraction() != 0.1)
        return 2;
    if (bits32(tie()) != 0x3f800000 || bits32(above_tie()) != 0x3f800001)
        return 3;
    if (bits32(smallest_f32()) != 1 || bits64(smallest_f64()) != 1)
        return 4;
    if (call_f32() != 1.25f || call_f64() != 1.5)
        return 5;
    if (bits64(from_float(-0.0f)) != bits64(-0.0) ||
        bits32(from_double(1.000000059604644775390625)) != 0x3f800000)
        return 6;
    if (from_signed(-1234) != -1234.0f || from_unsigned(4000000001U) != 4000000001.0)
        return 7;
    if (to_signed(-42.875) != -42 || to_unsigned(4000000001.5) != 4000000001U ||
        to_long(-42.75f) != -42L)
        return 8;
    if (to_bool(0.0) || to_bool(-0.0) || !to_bool(NAN) ||
        !to_bool(-INFINITY) || !to_bool(0.125))
        return 9;
    if (from_ull(1ULL << 63) != 0x1p63 || to_ull(0x1p63) != (1ULL << 63))
        return 10;
    if (add_f32(16777216.0f, 1.0f) != 16777216.0f ||
        sub_f64(16777217.0, 16777216.0f) != 1.0)
        return 11;
    if (mul_f32(-3, .5f) != -1.5f || div_f64(4000000001U, 2.) != 2000000000.5)
        return 12;
    if (bits32(negate_f32(0.f)) != bits32(-0.f) ||
        bits64(negate_f64(-0.)) != bits64(0.) ||
        bits32(positive_f32(-0.f)) != bits32(-0.f))
        return 13;
    const float values[] = {-INFINITY, -1.5f, -0.0f, 0.0f, 2.5f, INFINITY, NAN};
    const size_t count = sizeof values / sizeof values[0];
    for (size_t i = 0; i < count; ++i) {
        if (condition_f32(values[i]) != (_Bool)values[i] ||
            condition_f64(values[i]) != (_Bool)values[i])
            return 15;
        for (size_t j = 0; j < count; ++j) {
            float x = values[i], y = values[j];
            if (eq_f32(x, y) != (x == y) || ne_f64(x, y) != (x != y) ||
                lt_f32(x, y) != (x < y) || gt_f64(x, y) != (x > y) ||
                le_f32(x, y) != (x <= y) || ge_f64(x, y) != (x >= y))
                return 14;
        }
    }
    if (!condition_f32(0x1p-149f) || !condition_f64(0x1p-1074))
        return 16;
    return 0;
}
