// SPDX-License-Identifier: Apache-2.0
#include "number_parse.hpp"

#include <gtest/gtest.h>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

namespace cxc::interpret {
namespace {

Result<Address> put_number_text(Memory& memory, std::string_view text, bool terminate = true) {
    std::vector<std::uint8_t> bytes;
    for (char c : text) bytes.push_back(static_cast<std::uint8_t>(c));
    if (terminate) bytes.push_back(0);
    auto address = memory.allocate(bytes.size());
    if (!address) return Result<Address>::failure(address.error);
    auto written = memory.write_bytes(*address, bytes);
    if (!written) return Result<Address>::failure(written.error);
    return address;
}

void expect_end(Address actual, Address source, std::size_t offset) {
    EXPECT_EQ(actual.allocation, source.allocation);
    EXPECT_EQ(actual.generation, source.generation);
    EXPECT_EQ(actual.offset, source.offset + offset);
}

void expect_signed(std::string_view text, int base, unsigned width,
                   NumberParseStatus status, std::uint64_t bits, std::size_t end) {
    Memory memory;
    auto source = put_number_text(memory, text);
    ASSERT_TRUE(source) << source.error.message;
    auto parsed = parse_signed_integer(memory, *source, base, width);
    ASSERT_TRUE(parsed) << parsed.error.message;
    EXPECT_EQ(parsed->status, status);
    EXPECT_EQ(parsed->bits, bits);
    expect_end(parsed->end, *source, end);
}

void expect_unsigned(std::string_view text, int base, unsigned width,
                     NumberParseStatus status, std::uint64_t bits, std::size_t end) {
    Memory memory;
    auto source = put_number_text(memory, text);
    ASSERT_TRUE(source) << source.error.message;
    auto parsed = parse_unsigned_integer(memory, *source, base, width);
    ASSERT_TRUE(parsed) << parsed.error.message;
    EXPECT_EQ(parsed->status, status);
    EXPECT_EQ(parsed->bits, bits);
    expect_end(parsed->end, *source, end);
}

TEST(NumberParse, SignedLimitsAndSaturation) {
    using S = NumberParseStatus;
    expect_signed("9223372036854775807!", 10, 64, S::ok, UINT64_C(0x7fffffffffffffff), 19);
    expect_signed("-9223372036854775808!", 10, 64, S::ok, UINT64_C(0x8000000000000000), 20);
    expect_signed("9223372036854775808!", 10, 64, S::out_of_range, UINT64_C(0x7fffffffffffffff), 19);
    expect_signed("-92233720368547758099999!", 10, 64, S::out_of_range, UINT64_C(0x8000000000000000), 24);
    expect_signed("127", 10, 8, S::ok, 127, 3);
    expect_signed("-128", 10, 8, S::ok, 128, 4);
    expect_signed("128", 10, 8, S::out_of_range, 127, 3);
    expect_signed("-129", 10, 8, S::out_of_range, 128, 4);
    expect_signed("1", 10, 1, S::out_of_range, 0, 1);
    expect_signed("-1", 10, 1, S::ok, 1, 2);
}

TEST(NumberParse, UnsignedLimitsAndNegation) {
    using S = NumberParseStatus;
    expect_unsigned("18446744073709551615", 10, 64, S::ok, UINT64_MAX, 20);
    expect_unsigned("18446744073709551616x", 10, 64, S::out_of_range, UINT64_MAX, 20);
    expect_unsigned("-18446744073709551615", 10, 64, S::ok, 1, 21);
    expect_unsigned("-18446744073709551616", 10, 64, S::out_of_range, UINT64_MAX, 21);
    expect_unsigned("-1", 10, 8, S::ok, 255, 2);
    expect_unsigned("-256", 10, 8, S::out_of_range, 255, 4);
    expect_unsigned("-0", 10, 8, S::ok, 0, 2);
}

TEST(NumberParse, BasesWhitespaceAndPrefixes) {
    using S = NumberParseStatus;
    expect_signed(" \t\n\r\v\f-0X2a!", 0, 32, S::ok, UINT64_C(0xffffffd6), 11);
    expect_signed("0779", 0, 32, S::ok, 63, 3);
    expect_signed("19", 0, 32, S::ok, 19, 2);
    expect_signed("0x2fZ", 16, 32, S::ok, 47, 4);
    expect_signed("0x", 0, 32, S::ok, 0, 1);
    expect_signed("0xg", 16, 32, S::ok, 0, 1);
    expect_signed("0x1", 8, 32, S::ok, 0, 1);
    expect_signed("10102", 2, 32, S::ok, 10, 4);
    expect_signed("zZ!", 36, 32, S::ok, 1295, 2);
    expect_signed("0x", 36, 32, S::ok, 33, 2);
    expect_signed("  +!", 10, 32, S::no_conversion, 0, 0);
    expect_signed("  -", 0, 32, S::no_conversion, 0, 0);
    expect_signed("", 10, 32, S::no_conversion, 0, 0);
}

TEST(NumberParse, EmbeddedNulAndSymbolicOffset) {
    Memory memory;
    auto allocation = put_number_text(memory, std::string_view("xx12\0 34", 8));
    ASSERT_TRUE(allocation);
    auto source = memory.advance(*allocation, 2);
    ASSERT_TRUE(source);
    auto parsed = number_atoi(memory, *source);
    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed->status, NumberParseStatus::ok);
    EXPECT_EQ(parsed->bits, 12u);
    expect_end(parsed->end, *allocation, 4);
    auto empty = parse_signed_integer(memory, parsed->end, 10, 32);
    ASSERT_TRUE(empty);
    EXPECT_EQ(empty->status, NumberParseStatus::no_conversion);
    expect_end(empty->end, *allocation, 4);
}

TEST(NumberParse, InvalidConfigurationAndMemory) {
    Memory memory;
    Address invalid{};
    for (int base : {-1, 1, 37}) {
        auto parsed = parse_signed_integer(memory, invalid, base, 32);
        ASSERT_TRUE(parsed);
        EXPECT_EQ(parsed->status, NumberParseStatus::invalid_base);
        expect_end(parsed->end, invalid, 0);
    }
    for (unsigned width : {0u, 65u}) {
        auto parsed = parse_unsigned_integer(memory, invalid, 10, width);
        ASSERT_TRUE(parsed);
        EXPECT_EQ(parsed->status, NumberParseStatus::invalid_width);
    }
    auto bad = parse_signed_integer(memory, invalid, 10, 32);
    EXPECT_FALSE(bad);
    auto source = put_number_text(memory, "123", false);
    ASSERT_TRUE(source);
    auto unterminated = parse_signed_integer(memory, *source, 10, 32);
    EXPECT_FALSE(unterminated);
    auto uninitialized = memory.allocate(1);
    ASSERT_TRUE(uninitialized);
    auto unreadable = parse_unsigned_integer(memory, *uninitialized, 10, 32);
    EXPECT_FALSE(unreadable);
}

TEST(NumberParse, LibraryEntryPointsUseDeclaredWidths) {
    Memory memory;
    auto source = put_number_text(memory, "-256");
    ASSERT_TRUE(source);
    auto a = number_atoi(memory, *source, 8);
    auto b = number_strtol(memory, *source, 10, 32);
    auto c = number_strtoll(memory, *source, 10, 64);
    auto d = number_strtoul(memory, *source, 10, 8);
    auto e = number_strtoull(memory, *source, 10, 64);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    ASSERT_TRUE(c);
    ASSERT_TRUE(d);
    ASSERT_TRUE(e);
    EXPECT_EQ(a->status, NumberParseStatus::out_of_range);
    EXPECT_EQ(a->bits, 128u);
    EXPECT_EQ(b->bits, UINT64_C(0xffffff00));
    EXPECT_EQ(c->bits, UINT64_C(0xffffffffffffff00));
    EXPECT_EQ(d->status, NumberParseStatus::out_of_range);
    EXPECT_EQ(d->bits, 255u);
    EXPECT_EQ(e->status, NumberParseStatus::ok);
    EXPECT_EQ(e->bits, UINT64_C(0xffffffffffffff00));
    expect_end(e->end, *source, 4);
}

} // namespace
} // namespace cxc::interpret
