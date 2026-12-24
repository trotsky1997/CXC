#include "string_case_calls.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

namespace cxc { namespace interpret {
namespace {

Address make_string(Memory& memory, const std::vector<std::uint8_t>& bytes) {
    auto address = memory.allocate(bytes.size());
    assert(address);
    auto written = memory.write_bytes(address.value(), bytes);
    assert(written);
    return address.value();
}

void test_ascii_case_policy_and_unsigned_bytes() {
    Memory memory;
    const Address upper = make_string(memory, {'H', 'e', 'L', 'L', 'o', 0});
    const Address lower = make_string(memory, {'h', 'E', 'l', 'l', 'O', 0});
    auto equal = string_strcasecmp(memory, upper, lower);
    assert(equal && equal.value() == 0);

    const Address high = make_string(memory, {0x80, 0});
    const Address low = make_string(memory, {0x7f, 0});
    auto ordered = string_strcasecmp(memory, high, low);
    assert(ordered && ordered.value() > 0);
}

void test_n_limit_and_early_terminator() {
    Memory memory;
    const Address left = make_string(memory, {'A', 'b', 'x', 0});
    const Address right = make_string(memory, {'a', 'B', 'y', 0});

    auto limited = string_strncasecmp(memory, left, right, 2);
    assert(limited && limited.value() == 0);
    auto differing = string_strncasecmp(memory, left, right, 3);
    assert(differing && differing.value() < 0);

    const Address short_string = make_string(memory, {'A', 0, 'x'});
    const Address other = make_string(memory, {'a', 0, 'y'});
    auto terminated = string_strcasecmp(memory, short_string, other);
    assert(terminated && terminated.value() == 0);
}

void test_zero_count_does_not_access_pointers() {
    Memory memory;
    const Address invalid{};
    auto result = string_strncasecmp(memory, invalid, invalid, 0);
    assert(result && result.value() == 0);
}

void test_invalid_and_unterminated_addresses_return_memory_errors() {
    Memory memory;
    const Address invalid{};
    const Address valid = make_string(memory, {'a', 0});
    auto invalid_left = string_strcasecmp(memory, invalid, valid);
    assert(!invalid_left);

    Memory bounded(MemoryLimits{2, 16});
    const Address no_terminator = make_string(bounded, {'a', 'b'});
    const Address same_bytes = make_string(bounded, {'A', 'B'});
    auto bounded_result = string_strcasecmp(bounded, no_terminator, same_bytes);
    assert(bounded_result && bounded_result.value() == 0);
}

} // namespace

int main() {
    test_ascii_case_policy_and_unsigned_bytes();
    test_n_limit_and_early_terminator();
    test_zero_count_does_not_access_pointers();
    test_invalid_and_unterminated_addresses_return_memory_errors();
}

} } // namespace cxc::interpret
