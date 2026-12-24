// SPDX-License-Identifier: Apache-2.0
#include "program_arguments.hpp"
#include <limits>
#include <new>
#include <utility>

namespace cxc { namespace interpret {

ProgramArguments::ProgramArguments(ProgramArguments&& other) noexcept
    : memory_(other.memory_), allocations_(std::move(other.allocations_)),
      count_(other.count_), table_(other.table_) { other.memory_ = nullptr; }

ProgramArguments::~ProgramArguments() {
    if (memory_)
        for (auto allocation = allocations_.rbegin(); allocation != allocations_.rend(); ++allocation)
            (void)memory_->release(*allocation);
}

Result<ProgramArguments> ProgramArguments::create(Memory& memory, std::string_view name,
                                                 const std::vector<std::string>& arguments) {
    using R = Result<ProgramArguments>;
    if (arguments.size() > max_arguments)
        return R::failure(ErrorCode::limit, "program argument count exceeds 256");
    const auto width = memory.pointer_width();
    if (width != 4 && width != 8)
        return R::failure(ErrorCode::unsupported, "program argv requires a 4-byte or 8-byte target pointer layout");
    const std::size_t count = arguments.size() + 1;
    const std::size_t table_bytes = (count + 1) * width;
    const auto remaining = memory.byte_limit() - memory.live_bytes();
    if (table_bytes > remaining)
        return R::failure(ErrorCode::limit, "program argv table exceeds memory budget");
    std::size_t total = table_bytes;
    auto account = [&](std::string_view text) -> Result<bool> {
        if (text.find('\0') != std::string_view::npos)
            return Result<bool>::failure(ErrorCode::malformed, "program argument contains an embedded NUL");
        if (text.size() >= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
            text.size() >= remaining - total)
            return Result<bool>::failure(ErrorCode::limit, "program argument strings exceed memory budget");
        total += text.size() + 1;
        return Result<bool>::success(true);
    };
    auto named = account(name);
    if (!named) return R::failure(named.error);
    for (const auto& argument : arguments) {
        auto accounted = account(argument);
        if (!accounted) return R::failure(accounted.error);
    }

    ProgramArguments result(memory);
    try {
        // Reserve ownership entries before allocating, including the table, so
        // recording an owned allocation cannot fail after that allocation.
        result.allocations_.reserve(count + 1);
        auto table = memory.allocate(table_bytes);
        if (!table) return R::failure(table.error);
        result.allocations_.push_back(*table);
        result.table_ = *table;
        result.count_ = Scalar{lowir::TypeKind::I32, static_cast<std::uint64_t>(count)};
        auto store_string = [&](std::size_t index, std::string_view text) -> Result<bool> {
            auto allocation = memory.allocate(text.size() + 1);
            if (!allocation) return Result<bool>::failure(allocation.error);
            result.allocations_.push_back(*allocation);
            const auto* bytes = reinterpret_cast<const std::uint8_t*>(text.data());
            auto written = memory.write_bytes(*allocation, std::span<const std::uint8_t>(bytes, text.size()));
            if (!written) return written;
            auto end = memory.advance(*allocation, static_cast<std::int64_t>(text.size()));
            if (!end) return Result<bool>::failure(end.error);
            auto terminated = memory.zero(*end, 1);
            if (!terminated) return terminated;
            auto cell = memory.advance(*table, static_cast<std::int64_t>(index * width));
            if (!cell) return Result<bool>::failure(cell.error);
            return memory.store_pointer(*cell, *allocation);
        };
        auto stored = store_string(0, name);
        if (!stored) return R::failure(stored.error);
        for (std::size_t index = 0; index < arguments.size(); ++index) {
            stored = store_string(index + 1, arguments[index]);
            if (!stored) return R::failure(stored.error);
        }
        auto end = memory.advance(*table, static_cast<std::int64_t>(count * width));
        if (!end) return R::failure(end.error);
        auto terminated = memory.store_pointer(*end, Address{});
        if (!terminated) return R::failure(terminated.error);
        return R::success(std::move(result));
    } catch (const std::bad_alloc&) {
        return R::failure(ErrorCode::limit, "program argument allocation failed");
    }
}
} } // namespace cxc::interpret
