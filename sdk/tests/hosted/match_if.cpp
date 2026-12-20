#include <utility>
#include <optional>
constexpr int f(std::optional<int> n) {
    if (case { int x } = n && x > 0) return x;
    else return -1;
}
static_assert(f(4) == 4 && f({}) == -1 && f(-3) == -1);
int main() {
    int seen = 0;
    if (int t = 1; t > 0 && case [int x, int y] = (std::pair{3,4}) && x < y)
        seen += x + y;
    else
        seen += t;
    return seen != 7;
}
