void *malloc(unsigned long bytes);
void free(void *p);
char *strcpy(char *dest, const char *src);

typedef struct Node Node;
struct Node {
  char name[100];
  struct { int x, y; } point;
  Node *next;
};

int main(void) {
  Node *nodes = malloc(2 * sizeof(Node));
  if (!nodes)
    return 1;
  nodes->next = nodes + 1;
  nodes->next->next = 0;
  nodes->next->point.x = 40;
  nodes[1].point.y = 2;
  strcpy(nodes->next->name, "hello");
  int ok = nodes[1].name[4] == 'o' && nodes[1].name[5] == 0 &&
           nodes->next->point.x + nodes[1].point.y == 42 &&
           nodes->next - nodes == 1 && nodes[1].next == 0;
  free(nodes);
  return !ok;
}
