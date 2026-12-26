#include <stdint.h>
#include <string.h>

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
    return 0;
}
