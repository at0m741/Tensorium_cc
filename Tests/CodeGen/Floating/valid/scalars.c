float identity_f32(float value) { return value; }
double identity_f64(double value) { return value; }

float half(void) { return .5F; }
double exponent(void) { return 1.25e+2; }
double fraction(void) { return 0.1; }
float smallest_f32(void) { return 1e-45f; }
double smallest_f64(void) { return 5e-324; }

// Exactly halfway between two floats, then just above halfway.
float tie(void) { return 1.000000059604644775390625f; }
float above_tie(void) { return 1.0000000596046447753906250001f; }

float external_f32(float value);
double external_f64(double value);

float call_f32(void) {
    float x = .25f;
    return external_f32(identity_f32(x));
}

double call_f64(void) {
    double x = 1.;
    return external_f64(identity_f64(x));
}

double from_float(float x) { return x; }
float from_double(double x) { return (float)x; }
float from_signed(int x) { return (float)x; }
double from_unsigned(unsigned int x) { return x; }
int to_signed(double x) { return (int)x; }
unsigned int to_unsigned(double x) { return x; }
int to_bool(double x) { return (_Bool)x; }
long to_long(float x) { return x; }
double from_ull(unsigned long long x) { return x; }
unsigned long long to_ull(double x) { return (unsigned long long)x; }

float add_f32(float x, float y) { return x + y; }
double sub_f64(double x, float y) { return x - y; }
float mul_f32(int x, float y) { return x * y; }
double div_f64(unsigned int x, double y) { return x / y; }
float negate_f32(float x) { return -x; }
double negate_f64(double x) { return -x; }
float positive_f32(float x) { return +x; }

int eq_f32(float x, float y) { return x == y; }
int ne_f64(double x, double y) { return x != y; }
int lt_f32(float x, float y) { return x < y; }
int gt_f64(double x, double y) { return x > y; }
int le_f32(float x, float y) { return x <= y; }
int ge_f64(double x, double y) { return x >= y; }

int condition_f32(float x) {
    if (x)
        return 1;
    return 0;
}

int condition_f64(double x) {
    if (x)
        return 1;
    return 0;
}
