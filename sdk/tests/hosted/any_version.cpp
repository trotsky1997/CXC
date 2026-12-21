#include <version>

#if __cplusplus > 202611L
static_assert(__cpp_lib_any_view == 202611L);
#elif defined(__cpp_lib_any_view)
# error "any_view must be gated to the C++29 profile"
#endif

#include <ranges>

#if __cplusplus > 202611L
using Options = std::ranges::any_view_options;
using View = std::ranges::any_view<const int, Options::contiguous | Options::sized>;
static_assert(std::ranges::contiguous_range<View> && std::ranges::sized_range<View>);
static_assert(std::same_as<std::ranges::range_reference_t<View>, const int&>);
static_assert(std::same_as<std::ranges::range_rvalue_reference_t<View>, const int&&>);

constexpr bool read() {
    int values[]{2, 5, 7};
    View v(values);
    return v.data() == values && v.size() == 3 && v[1] == 5;
}
static_assert(read());
#elif defined(__cpp_lib_any_view)
# error "ranges exposed any_view before C++29"
#endif
