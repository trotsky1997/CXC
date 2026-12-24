#include "string_calls.hpp"

#include <cstdint>
#include <type_traits>

namespace cxc { namespace interpret {
namespace {
// Compile-time API checks keep the interpreter-local interface reusable without
// imposing a test framework or host C string dependency on this translation unit.
static_assert(std::is_same_v<decltype(string_strcmp(std::declval<Memory&>(),
                                                    std::declval<Address>(),
                                                    std::declval<Address>())),
                             Result<int>>);
static_assert(std::is_same_v<decltype(string_strncmp(std::declval<Memory&>(),
                                                     std::declval<Address>(),
                                                     std::declval<Address>(),
                                                     std::size_t{})),
                             Result<int>>);
static_assert(std::is_same_v<decltype(string_strchr(std::declval<Memory&>(),
                                                   std::declval<Address>(),
                                                   std::uint8_t{})),
                             Result<Address>>);
static_assert(std::is_same_v<decltype(string_strrchr(std::declval<Memory&>(),
                                                    std::declval<Address>(),
                                                    std::uint8_t{})),
                             Result<Address>>);
static_assert(std::is_same_v<decltype(string_strcpy(std::declval<Memory&>(),
                                                   std::declval<Address>(),
                                                   std::declval<Address>())),
                             Result<Address>>);
static_assert(std::is_same_v<decltype(string_strncpy(std::declval<Memory&>(),
                                                    std::declval<Address>(),
                                                    std::declval<Address>(),
                                                    std::size_t{})),
                             Result<Address>>);
} // namespace
} } // namespace cxc::interpret
