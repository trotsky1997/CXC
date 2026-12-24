#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "../lowir/program.h"

namespace cxc::gpu_compile {

// Identifies which LowIR value table supplied a row. The index is local to
// that table; definition is the LowIR instruction id, or lowir::kNoId.
enum class LowIrValueSource : std::uint8_t { temporary, slot, parameter, result };

enum class LowIrIntegerSign : std::uint8_t { signed_integer, unsigned_integer };

struct LowIrIntegerWidth {
    LowIrIntegerSign sign;
    std::uint8_t bits;
};

// This is an explicit query result: non-integers and integer kinds outside
// the supported widths have no value. I64 remains signedness-neutral.
struct LowIrIntegerTypeQuery {
    bool supported = false;
    LowIrIntegerWidth value{};
};

struct LowIrTypeRecord {
    lowir::TypeKind kind;
    std::uint32_t byte_width;
    std::uint32_t byte_alignment;
    std::uint64_t object_span;
    LowIrValueSource source;
    std::uint32_t index;
    lowir::InstId definition;
};

LowIrIntegerTypeQuery query_lowir_integer_type(lowir::TypeKind kind) noexcept;

// Owns parallel, contiguous columns. Every append adds exactly one row.
class LowIrTypeColumns {
public:
    void append(const LowIrTypeRecord& record);
    std::size_t size() const noexcept { return kind_.size(); }

    const std::vector<lowir::TypeKind>& kinds() const noexcept { return kind_; }
    const std::vector<std::uint32_t>& byte_widths() const noexcept { return byte_width_; }
    const std::vector<std::uint32_t>& byte_alignments() const noexcept { return byte_alignment_; }
    const std::vector<std::uint64_t>& object_spans() const noexcept { return object_span_; }
    const std::vector<LowIrValueSource>& sources() const noexcept { return source_; }
    const std::vector<std::uint32_t>& indices() const noexcept { return index_; }
    const std::vector<lowir::InstId>& definitions() const noexcept { return definition_; }

private:
    std::vector<lowir::TypeKind> kind_;
    std::vector<std::uint32_t> byte_width_, byte_alignment_;
    std::vector<std::uint64_t> object_span_;
    std::vector<LowIrValueSource> source_;
    std::vector<std::uint32_t> index_;
    std::vector<lowir::InstId> definition_;
};

} // namespace cxc::gpu_compile
