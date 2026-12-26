#include <cstdint>
#include <cstddef>
#include <climits>
std::int32_t choose(std::uint32_t value) noexcept {
    if (value == 42U) return INT32_C(42);
    return 1;
}
int main() {
    std::int32_t answer = INT32_C(42);
    std::uint32_t value = 42U;
    if (answer == INT32_C(42)) return choose(value);
    return 1;
}
