#include <optional>
int main() {
    int sum = 0, i = 0;
    auto next = [&]() -> std::optional<int> { return i < 5 ? std::optional(++i) : std::nullopt; };
    while (case { int n } = next() && n < 5) {
        if (n == 2) continue;
        sum += n;
    }
    return i != 5 || sum != 8;
}
