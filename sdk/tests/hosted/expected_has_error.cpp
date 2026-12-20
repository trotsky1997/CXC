#include <expected>
static_assert(__cpp_lib_expected == 202606L);
constexpr std::expected<int,long> ok{4};
constexpr std::expected<void,long> err{std::unexpect,3};
static_assert(!ok.has_error() && err.has_error() && err.error()==3);
int main() { return ok.has_error() || !err.has_error(); }
