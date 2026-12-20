#include <optional>
int main() {
    int sum = 0, next = 0, calls = 0;
    auto take = [&]() -> std::optional<int> { ++calls; return next; };
    for (next = 1; case { int n } = take() && n < 8; next = n + 1) {
        if (n == 2) continue;
        if (n == 5) break;
        sum += n;
    }
    return next != 5 || sum != 8 || calls != 5;
}
