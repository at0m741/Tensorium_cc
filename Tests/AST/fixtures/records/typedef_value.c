typedef struct lol { char name[100]; } lol;
int print(const char *text);
int main(void) { return print(lol.name); }
