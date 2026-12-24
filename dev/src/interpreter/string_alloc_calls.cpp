#include "string_alloc_calls.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>

namespace cxc { namespace interpret {
namespace {

Result<Address> duplicate(Memory& memory, HeapAllocations& heap, Address source,
                          std::size_t count, bool require_nul) {
    const std::size_t scan_limit = std::min(count, memory.byte_limit());
    Address cursor = source;
    std::size_t length = 0;
    bool terminated = false;
    while (length < scan_limit) {
        auto loaded = memory.load(cursor, lowir::TypeKind::U8);
        if (!loaded) return Result<Address>::failure(loaded.error);
        if (static_cast<std::uint8_t>((*loaded).bits) == 0) {
            terminated = true;
            break;
        }
        ++length;
        if (length < scan_limit) {
            auto next = memory.advance(cursor, 1);
            if (!next) return Result<Address>::failure(next.error);
            cursor = *next;
        }
    }
    if (!terminated && (require_nul || count > scan_limit))
        return Result<Address>::failure(ErrorCode::limit, "string scan exceeded the interpreter byte limit");
    if (length == std::numeric_limits<std::size_t>::max() || length >= memory.byte_limit())
        return Result<Address>::failure(ErrorCode::limit, "string allocation exceeds the interpreter byte limit");

    auto allocation = heap.allocate(static_cast<std::uint64_t>(length + 1));
    if (!allocation) return Result<Address>::failure(allocation.error);
    const Address destination = *allocation;
    if (destination.allocation == lowir::kNoId)
        return Result<Address>::success(destination);

    auto fail = [&](const Error& error) -> Result<Address> {
        heap.release(destination);
        return Result<Address>::failure(error);
    };
    cursor = source;
    Address output = destination;
    for (std::size_t i = 0; i < length; ++i) {
        auto loaded = memory.load(cursor, lowir::TypeKind::U8);
        if (!loaded) return fail(loaded.error);
        const std::array<std::uint8_t, 1> byte{static_cast<std::uint8_t>((*loaded).bits)};
        auto written = memory.write_bytes(output, byte);
        if (!written) return fail(written.error);
        auto next_source = memory.advance(cursor, 1);
        if (!next_source) return fail(next_source.error);
        cursor = *next_source;
        auto next_output = memory.advance(output, 1);
        if (!next_output) return fail(next_output.error);
        output = *next_output;
    }
    const std::array<std::uint8_t, 1> nul{0};
    auto written = memory.write_bytes(output, nul);
    if (!written) return fail(written.error);
    return Result<Address>::success(destination);
}

} // namespace

Result<Address> string_strdup(Memory& memory, HeapAllocations& heap, Address source) {
    return duplicate(memory, heap, source, memory.byte_limit(), true);
}

Result<Address> string_strndup(Memory& memory, HeapAllocations& heap,
                              Address source, std::size_t count) {
    return duplicate(memory, heap, source, count, false);
}

} } // namespace cxc::interpret
