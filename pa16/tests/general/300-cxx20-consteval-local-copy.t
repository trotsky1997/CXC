struct Item {
  int value;
  consteval Item(int n) : value(n) {}
};

int main() {
  Item local(42);
  return local.value - 42;
}
