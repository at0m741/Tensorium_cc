struct Outer { struct { const int value; } inner; };
void copy(struct Outer *a, struct Outer *b) { *a = *b; }
