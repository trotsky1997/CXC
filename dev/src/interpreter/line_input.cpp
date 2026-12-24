#include "line_input.hpp"
#include <cstdint>
#include <limits>
#include <span>

namespace cxc { namespace interpret {

Result<Address> read_line(Memory& memory, Address destination,
                          std::size_t size, const HostIO::ReadByte& read) {
    if (size == 0) return Result<Address>::success(Address{});
    if (size > 1 && !read)
        return Result<Address>::failure(ErrorCode::external_call, "Missing input callback");

    Address cursor = destination;
    std::size_t count = 0;
    while (count < size - 1) {
        auto next = read();
        if (!next) return Result<Address>::failure(next.error);
        if (*next == -1) {
            if (count == 0) return Result<Address>::success(Address{});
            break;
        }
        if (*next < 0 || *next > 255)
            return Result<Address>::failure(ErrorCode::external_call, "Input callback returned an invalid byte");

        const auto byte = static_cast<std::uint8_t>(*next);
        auto written = memory.write_bytes(cursor, std::span<const std::uint8_t>(&byte, 1));
        if (!written) return Result<Address>::failure(written.error);
        ++count;

        auto advanced = memory.advance(cursor, 1);
        if (!advanced) return Result<Address>::failure(advanced.error);
        cursor = *advanced;
        if (byte == static_cast<std::uint8_t>('\n')) break;
    }

    const std::uint8_t terminator = 0;
    auto written = memory.write_bytes(cursor, std::span<const std::uint8_t>(&terminator, 1));
    if (!written) return Result<Address>::failure(written.error);
    return Result<Address>::success(destination);
}

} } // namespace cxc::interpret
