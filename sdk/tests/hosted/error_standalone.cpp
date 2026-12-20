#include <system_error>
static_assert(__cpp_lib_format_error_code==202606L);
constexpr bool f(){std::formatter<std::error_code> f;f.set_debug_format();return true;}
static_assert(f());
