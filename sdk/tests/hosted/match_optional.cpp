#include <optional>
constexpr int f(std::optional<int> v) {
    return match (v) {
        case { int i } if (i > 0) => i;
        case { auto& n } => -n;
        case {} => 0;
    };
}
static_assert(f(7)==7 && f(-3)==3 && f({})==0);
int main() { std::optional<int> v(10); match (v) { case { int& j } => ++j; case {} => ; } return v != 11; }
