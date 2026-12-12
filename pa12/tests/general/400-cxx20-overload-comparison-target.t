int overloaded(int) { return 1; }
int overloaded(long) { return 2; }
enum Value { item };
bool operator==(int (*fn)(int), Value) { return fn(0) == 1; }
int main() { return !(overloaded == item) || !(item == overloaded) || (overloaded != item) || (item != overloaded); }
