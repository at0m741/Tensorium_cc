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
