constexpr bool even(int v) { return v % 2 == 0; }
constexpr int f(int k) {
    return match (k) {
        case even => 2;
        case [](int n){return n > 5;} => 3;
        case _ => 1;
    };
}
static_assert(f(5) == 1 && f(4) == 2 && f(7) == 3);
int main() { return f(8) != 2; }
