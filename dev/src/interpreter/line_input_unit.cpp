#include "line_input.hpp"
#include <gtest/gtest.h>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace cxc { namespace interpret {
namespace {

class ByteInput {
    std::vector<int> bytes_;
    std::size_t position_ = 0;
public:
    std::size_t calls = 0;
    ByteInput(std::initializer_list<int> bytes) : bytes_(bytes) {}
    Result<int> read() {
        ++calls;
        if (position_ == bytes_.size()) return Result<int>::success(-1);
        return Result<int>::success(bytes_[position_++]);
    }
};

void expect_bytes(Memory& memory, Address base,
                  std::initializer_list<std::uint8_t> expected) {
    std::int64_t offset = 0;
    for (auto byte : expected) {
        auto address = memory.advance(base, offset++);
        ASSERT_TRUE(address) << address.error.message;
        auto value = memory.load(*address, lowir::TypeKind::I8);
        ASSERT_TRUE(value) << value.error.message;
        EXPECT_EQ(value->bits & 255u, byte);
    }
}

TEST(LineInput, StopsAfterNewlineAndTerminates) {
    Memory memory;
    auto buffer = memory.allocate(8);
    ASSERT_TRUE(buffer);
    ByteInput input{'a', '\n', 'b'};
    auto result = read_line(memory, *buffer, 8, [&] { return input.read(); });
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(input.calls, 2u);
    expect_bytes(memory, *buffer, {'a', '\n', 0});
    auto second = read_line(memory, *buffer, 8, [&] { return input.read(); });
    ASSERT_TRUE(second);
    expect_bytes(memory, *buffer, {'b', 0});
    EXPECT_EQ(input.calls, 4u);
}

TEST(LineInput, RespectsCapacityWithoutReadingAhead) {
    Memory memory;
    auto buffer = memory.allocate(4);
    ASSERT_TRUE(buffer);
    ByteInput input{'a', 'b', 'c', 'd', '\n'};
    auto result = read_line(memory, *buffer, 4, [&] { return input.read(); });
    ASSERT_TRUE(result);
    EXPECT_EQ(input.calls, 3u);
    expect_bytes(memory, *buffer, {'a', 'b', 'c', 0});
    ASSERT_TRUE(read_line(memory, *buffer, 4, [&] { return input.read(); }));
    expect_bytes(memory, *buffer, {'d', '\n', 0});
}

TEST(LineInput, EofBeforeByteLeavesBufferUntouched) {
    Memory memory;
    auto buffer = memory.allocate(2);
    ASSERT_TRUE(buffer);
    const std::uint8_t original[] = {42, 43};
    ASSERT_TRUE(memory.write_bytes(*buffer, original));
    ByteInput input{};
    auto result = read_line(memory, *buffer, 2, [&] { return input.read(); });
    ASSERT_TRUE(result);
    EXPECT_EQ(input.calls, 1u);
    expect_bytes(memory, *buffer, {42, 43});
}

TEST(LineInput, SmallSizesDoNotRead) {
    Memory memory;
    auto buffer = memory.allocate(1);
    ASSERT_TRUE(buffer);
    const std::uint8_t original = 42;
    ASSERT_TRUE(memory.write_bytes(*buffer, std::span<const std::uint8_t>(&original, 1)));
    ByteInput input{'x'};
    auto read = [&] { return input.read(); };
    ASSERT_TRUE(read_line(memory, *buffer, 0, read));
    expect_bytes(memory, *buffer, {42});
    ASSERT_TRUE(read_line(memory, *buffer, 1, read));
    expect_bytes(memory, *buffer, {0});
    EXPECT_EQ(input.calls, 0u);
}

TEST(LineInput, PreservesBinaryBytesIncludingNul) {
    Memory memory;
    auto buffer = memory.allocate(4);
    ASSERT_TRUE(buffer);
    ByteInput input{0, 255, '\n'};
    ASSERT_TRUE(read_line(memory, *buffer, 4, [&] { return input.read(); }));
    expect_bytes(memory, *buffer, {0, 255, '\n', 0});
}

TEST(LineInput, PropagatesCallbackFailure) {
    Memory memory;
    auto buffer = memory.allocate(4);
    ASSERT_TRUE(buffer);
    auto result = read_line(memory, *buffer, 4, [] {
        return Result<int>::failure(ErrorCode::trap, "input failed");
    });
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::trap);
    EXPECT_EQ(result.error.message, "input failed");
}

TEST(LineInput, RejectsInvalidCallbackBytes) {
    for (int byte : {-2, 256}) {
        Memory memory;
        auto buffer = memory.allocate(2);
        ASSERT_TRUE(buffer);
        auto result = read_line(memory, *buffer, 2, [byte] {
            return Result<int>::success(byte);
        });
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error.code, ErrorCode::external_call);
    }
}

TEST(LineInput, PropagatesMemoryFailureIncludingTerminator) {
    Memory memory;
    auto buffer = memory.allocate(1);
    ASSERT_TRUE(buffer);
    ByteInput input{'x'};
    auto result = read_line(memory, *buffer, 2, [&] { return input.read(); });
    ASSERT_FALSE(result);
    auto end = memory.advance(*buffer, 1);
    if (!end) EXPECT_EQ(result.error.code, end.error.code);
    expect_bytes(memory, *buffer, {'x'});
}

TEST(LineInput, RejectsMissingCallbackWhenReadingIsNeeded) {
    Memory memory;
    auto buffer = memory.allocate(2);
    ASSERT_TRUE(buffer);
    auto result = read_line(memory, *buffer, 2, HostIO::ReadByte{});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::external_call);
}

} // namespace
} } // namespace cxc::interpret
