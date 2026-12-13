struct Item { int value; };
struct Constants { static constexpr Item item = {42}; };

int main() {
  constexpr Item local = Constants::item;
  return local.value - 42;
}
