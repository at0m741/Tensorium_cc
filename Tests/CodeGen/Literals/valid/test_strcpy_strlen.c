int printf(const char *format, ...);

char *str_cpy(char *src, char *dst) {
	int i = 0;

	while(src[i]) {
		dst[i] = src[i];
		i++;
	}

	dst[i] = '\0';

	return dst;
}

int str_len(char *str) {
	int i = 0;
	while (str[i])
		i++;

	return i;
}

int main(void) {
    printf("%s %d\n", "Hello", 42);

	char str[] = "Hello World\n";
	int size = str_len(str);
	printf("size = %d\n", size);


	char source[] = "Nais";
	char dest[20];
	str_cpy(source, dest);


	printf("new str = %s", dest);

    return 0;
}
