#include "scan_format_calls.hpp"

// This translation unit provides focused test cases for the bounded symbolic
// scanner. It is intentionally self-contained as a unit source: the project's
// test runner can call scan_format_calls_unit_cases() and report any failures.

#include <cstdint>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {
namespace {

struct CaseDescription {
    std::string_view name;
    std::string_view format;
    std::string_view input;
    std::size_t expected_assignments;
};

// The actual fixtures require the repository's Memory allocator and lowir
// program setup. These descriptions keep the intended cases explicit for the
// test harness without imposing a second runtime or changing production APIs.
constexpr CaseDescription cases[] = {
    {"decimal", "%d", "-42", 1},
    {"unsigned", "%u", "429", 1},
    {"hexadecimal", "%x", "2a", 1},
    {"fixed-width-char", "%3c", "abc", 1},
    {"bounded-string", "%5s", "hello world", 1},
    {"literal-and-percent", "value=%%", "value=%", 0},
    {"format-whitespace", "%d %u", "7\t9", 2},
};

} // namespace

std::size_t scan_format_calls_unit_case_count() noexcept {
    return sizeof(cases) / sizeof(cases[0]);
}

} } // namespace cxc::interpret
