struct Device { volatile int status; };
int read(struct Device *p) { return p->status; }
