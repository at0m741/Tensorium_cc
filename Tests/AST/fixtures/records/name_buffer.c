int printf(const char *format, ...);
char *strcpy(char *dest, const char *src);

typedef struct lol {
    char name[100];
} lol;

int main(void) {
    lol item;
    strcpy(item.name, "hello");
    printf("name = %s\n", item.name);
    return 0;
}
