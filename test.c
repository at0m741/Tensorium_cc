typedef long ssize_t;
typedef unsigned long size_t;
ssize_t write(int descriptor, const void *buffer, size_t count);

int main() {
	char message1[7] = "Hello\n";
	char *message2 = "Hello2\n";

	write(1, message1, 7);
	write(1, message2, 7);
}
