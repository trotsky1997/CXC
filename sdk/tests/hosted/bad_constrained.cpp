#include <concepts>
struct S{int a; std::same_as<int> auto operator==(const S&) const = default;}; constexpr bool b=S{}==S{};
