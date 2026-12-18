enum State;
typedef enum State State;
enum State { FAILED = -2, RETRY, READY, DONE };
enum { SIZE = DONE + 2 };
typedef int Row[SIZE];
struct Request {
  State state;
  int slots[SIZE];
};

int main(void) {
  struct Request request;
  request.state = RETRY;
  long result = request.state;
  if (result != -1 || sizeof(State) != sizeof(int))
    return 1;
  {
    enum State { READY = 7, SIZE } state = READY;
    Row row;
    State original = FAILED;
    if (original >= 0 || state != 7 || SIZE != 8 || sizeof(row) != 3 * sizeof(int))
      return 2;
  }
  int *ptr = READY;
  return ptr != 0 || SIZE != 3 || READY != 0;
}
