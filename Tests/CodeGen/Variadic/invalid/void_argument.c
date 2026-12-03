int function(int tag, ...);
void produce(void);
int main(void) { return function(0, produce()); }
