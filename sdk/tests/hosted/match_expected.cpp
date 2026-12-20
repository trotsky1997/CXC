#include <expected>
enum class error { missing };
constexpr long f(const std::expected<int, error>& result) {
    return match (result) {
        case { .value: int n } => n;
        case { .error: const error& e } => e == error::missing ? -1 : -2;
    };
}
static_assert(f(7)==7 && f(std::unexpected(error::missing))==-1);
int main() { return f(0); }
