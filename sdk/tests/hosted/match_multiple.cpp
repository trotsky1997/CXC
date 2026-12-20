constexpr int f(int a, int b) {
    return match (a, b) {
        case [0, 0] => 0;
        case [auto x, auto y] if (x == y) => 7;
        case _ => 9;
    };
}
static_assert(f(1, 2) == 9 && f(2, 2) == 7 && f(0, 0) == 0);
int main() { return f(0, 0); }
