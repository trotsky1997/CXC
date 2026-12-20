#define _GLIBCXX_ASSERTIONS 1
#include <memory>
#include <iterator>
#include <ranges>
#include <stacktrace>
#ifdef __cpp_lib_stacktrace
static_assert(__cpp_lib_hardened_basic_stacktrace>=202506L);
#endif
static_assert(__cpp_lib_hardened_common_iterator>=202506L);
static_assert(__cpp_lib_hardened_counted_iterator>=202506L);
static_assert(__cpp_lib_hardened_shared_ptr_array>=202506L);
static_assert(__cpp_lib_hardened_view_interface>=202506L);
constexpr bool safe(){
    int a[]{1,2};
    std::counted_iterator it(a,2);
    std::common_iterator<decltype(it),std::default_sentinel_t> ci(it);
    auto r=std::ranges::subrange(a,a+2);
    auto x=std::make_shared<int[]>(2,9);
    return *ci==r.front() && it[1]==r.back() && x[1]==9;
}
static_assert(safe());
