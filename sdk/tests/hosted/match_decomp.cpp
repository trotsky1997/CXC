struct P { int x, y; };
constexpr int f(P p) {
    return match (p) {
        case [0, auto y] => y;
        case [auto x, 0] => x;
        case auto [x,y] => x + y;
    };
}
static_assert(f({0,2}) == 2 && f({4,0}) == 4 && f({1,3}) == 4);
int main() { return f({1, 2}) != 3; }
