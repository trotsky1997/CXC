#include "string_alloc_calls.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace {
using namespace cxc::interpret;

template<class R>
bool succeeded(const R& result) {
    if constexpr (requires { result.ok(); }) return result.ok();
    else if constexpr (requires { result.has_value(); }) return result.has_value();
    else return static_cast<bool>(result);
}

template<class R>
decltype(auto) value_of(R&& result) {
    if constexpr (requires { std::forward<R>(result).value(); })
        return std::forward<R>(result).value();
    else if constexpr (requires { std::forward<R>(result).value; })
        return (std::forward<R>(result).value);
    else return *std::forward<R>(result);
}

template<class> inline constexpr bool unsupported = false;
template<class K>
constexpr K byte_kind() {
    if constexpr (requires { K::U8; }) return K::U8;
    else if constexpr (requires { K::I8; }) return K::I8;
    else if constexpr (requires { K::UInt8; }) return K::UInt8;
    else if constexpr (requires { K::Int8; }) return K::Int8;
    else if constexpr (requires { K::u8; }) return K::u8;
    else if constexpr (requires { K::i8; }) return K::i8;
    else static_assert(unsupported<K>);
}

template<class S>
std::uint8_t byte_value(const S& scalar) {
    if constexpr (requires { static_cast<std::uint8_t>(scalar.bits); })
        return static_cast<std::uint8_t>(scalar.bits);
    else if constexpr (requires { static_cast<std::uint8_t>(scalar.value); })
        return static_cast<std::uint8_t>(scalar.value);
    else if constexpr (requires { static_cast<std::uint8_t>(scalar.bits()); })
        return static_cast<std::uint8_t>(scalar.bits());
    else if constexpr (requires { static_cast<std::uint8_t>(scalar.value()); })
        return static_cast<std::uint8_t>(scalar.value());
    else return static_cast<std::uint8_t>(scalar);
}

Address add(Memory& memory, Address address, std::int64_t offset) {
    auto result = memory.advance(address, offset);
    assert(succeeded(result));
    return value_of(result);
}

std::uint8_t read_byte(Memory& memory, Address address) {
    auto result = memory.load(address, byte_kind<cxc::lowir::TypeKind>());
    assert(succeeded(result));
    return byte_value(value_of(result));
}

void expect_bytes(Memory& memory, Address address, std::span<const std::uint8_t> bytes) {
    for (std::size_t i = 0; i < bytes.size(); ++i)
        assert(read_byte(memory, add(memory, address, static_cast<std::int64_t>(i))) == bytes[i]);
}

void test_duplicates() {
    Memory memory;
    HeapAllocations heap(memory);
    auto raw = memory.allocate(5);
    assert(succeeded(raw));
    const Address source = value_of(raw);
    const std::array<std::uint8_t, 5> input{'a', 'b', 'c', 0, 'x'};
    auto written = memory.write_bytes(source, input);
    assert(succeeded(written));
    const auto baseline = memory.live_bytes();
    auto full = string_strdup(memory, heap, source);
    assert(succeeded(full));
    const Address copy = value_of(full);
    assert(copy.allocation != source.allocation);
    const std::array<std::uint8_t, 4> expected{'a', 'b', 'c', 0};
    expect_bytes(memory, copy, expected);
    auto short_copy = string_strndup(memory, heap, source, 2);
    assert(succeeded(short_copy));
    const std::array<std::uint8_t, 3> short_expected{'a', 'b', 0};
    expect_bytes(memory, value_of(short_copy), short_expected);
    auto long_copy = string_strndup(memory, heap, source, 100);
    assert(succeeded(long_copy));
    expect_bytes(memory, value_of(long_copy), expected);
    auto empty = string_strndup(memory, heap, Address{}, 0);
    assert(succeeded(empty));
    const std::array<std::uint8_t, 1> nul{0};
    expect_bytes(memory, value_of(empty), nul);
    auto rejected = heap.release(source);
    assert(!succeeded(rejected));
    auto released = heap.release(copy);
    assert(succeeded(released));
    auto released_short = heap.release(value_of(short_copy));
    assert(succeeded(released_short));
    auto released_long = heap.release(value_of(long_copy));
    assert(succeeded(released_long));
    auto released_empty = heap.release(value_of(empty));
    assert(succeeded(released_empty));
    assert(memory.live_bytes() == baseline);
    expect_bytes(memory, source, input);
    auto released_source = memory.release(source);
    assert(succeeded(released_source));
}

void test_bounds_and_failures() {
    Memory memory;
    HeapAllocations heap(memory);
    auto raw = memory.allocate(3);
    assert(succeeded(raw));
    const Address source = value_of(raw);
    const std::array<std::uint8_t, 3> input{'x', 'y', 'z'};
    auto written = memory.write_bytes(source, input);
    assert(succeeded(written));
    const auto baseline = memory.live_bytes();
    auto missing_nul = string_strdup(memory, heap, source);
    assert(!succeeded(missing_nul));
    assert(memory.live_bytes() == baseline);
    auto bounded = string_strndup(memory, heap, source, 3);
    assert(succeeded(bounded));
    const std::array<std::uint8_t, 4> expected{'x', 'y', 'z', 0};
    expect_bytes(memory, value_of(bounded), expected);
    auto released = heap.release(value_of(bounded));
    assert(succeeded(released));
    auto too_long = string_strndup(memory, heap, source, 4);
    assert(!succeeded(too_long));
    assert(memory.live_bytes() == baseline);
    auto invalid = string_strdup(memory, heap, Address{});
    assert(!succeeded(invalid));
    assert(memory.live_bytes() == baseline);
    auto uninitialized = memory.allocate(1);
    assert(succeeded(uninitialized));
    const auto before = memory.live_bytes();
    auto unreadable = string_strdup(memory, heap, value_of(uninitialized));
    assert(!succeeded(unreadable));
    assert(memory.live_bytes() == before);
    auto freed_uninitialized = memory.release(value_of(uninitialized));
    assert(succeeded(freed_uninitialized));
    auto freed = memory.release(source);
    assert(succeeded(freed));
}

void test_exhaustion() {
    cxc::interpret::MemoryLimits limits;
    limits.max_bytes = 4;
    Memory memory(limits);
    HeapAllocations heap(memory);
    auto raw = memory.allocate(4);
    assert(succeeded(raw));
    const std::array<std::uint8_t, 4> input{'a', 'b', 'c', 0};
    auto written = memory.write_bytes(value_of(raw), input);
    assert(succeeded(written));
    auto duplicate = string_strdup(memory, heap, value_of(raw));
    if (succeeded(duplicate)) {
        const Address null = value_of(duplicate);
        assert(null.allocation == cxc::lowir::kNoId);
    }
    assert(memory.live_bytes() == 4);
    expect_bytes(memory, value_of(raw), input);
    auto freed = memory.release(value_of(raw));
    assert(succeeded(freed));
}

} // namespace

int main() {
    test_duplicates();
    test_bounds_and_failures();
    test_exhaustion();
}
