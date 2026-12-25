constexpr int identity(int value) { return value; }
constexpr int relay(int value) { return identity(value); }
consteval int immediate(int value) { return identity(value); }
int main() {
    constexpr int first = relay(4);
    constexpr int second = relay(9);
    constexpr int folded = immediate(11);
    constexpr int skipped = true ? 42 : identity(99);
    return identity(17);
}
