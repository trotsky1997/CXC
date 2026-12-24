#pragma once

#include "source_line_index.hpp"
#include "utf8_columns.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Coordinates refer to the immutable physical byte image supplied at construction.
// Lines and all columns are one-based. Offsets are zero-based.
struct NativeSourcePosition {
    std::size_t offset = 0;
    std::size_t line = 1;
    std::size_t byte_column = 1;
    std::size_t utf16_column = 1;
};

// Translation can change the relationship between physical and logical text.
// Only physical text with unmodified line endings is supported here.
enum class NativeSourcePhase { physical, translated };

struct NativeSourceOptions {
    // Set to SourceBuffer::begin_offset() when the image includes a UTF-8 BOM.
    // Offsets before this boundary cannot be queried. Only 0 and a leading
    // three-byte UTF-8 BOM are accepted.
    std::size_t begin_offset = 0;
    NativeSourcePhase phase = NativeSourcePhase::physical;
};

class NativeSourcePositions {
public:
    // An empty default instance represents the empty physical source.
    NativeSourcePositions() = default;

    // Owns the byte image and copies the line records. Stage results must be
    // from the same byte image. Invalid or failed results produce an error.
    static Outcome<NativeSourcePositions> from_stages(
        std::string source, const Outcome<SourceLineIndex>& lines,
        const Outcome<Utf8Columns>& columns, NativeSourceOptions options = {});

    static Outcome<NativeSourcePositions> build_cpu(
        std::string source, NativeSourceOptions options = {});

    // The end offset is queryable. Bytes of a UTF-8 scalar share a UTF-16
    // column. Each invalid byte occupies one UTF-16 code unit. CRLF bytes
    // share the logical column at the end of the preceding line. Byte columns
    // retain the distinct physical positions of CR and LF.
    Outcome<NativeSourcePosition> position_at(std::size_t offset) const;

    const std::string& physical_bytes() const noexcept { return source_; }
    const SourceLineIndex& lines() const noexcept { return lines_; }
    std::size_t begin_offset() const noexcept { return begin_; }

private:
    std::string source_;
    SourceLineIndex lines_{{0, 0, 0}};
    std::vector<std::size_t> utf16_columns_;
    std::size_t begin_ = 0;
    std::size_t eof_column_ = 1;
    Device used_ = Device::cpu;
};

// Caller integration:
// 1. Pass an owned copy of SourceBuffer::physical_bytes() and set begin_offset
//    to SourceBuffer::begin_offset(). This image may include a synthetic final
//    newline supplied by SourceBuffer. Query only offsets in that same image.
// 2. Run source_line_index_cpu(image) and utf8_columns_cpu(image), or their
//    *_gpu(image) counterparts. Pass both Outcomes to from_stages along with
//    the unchanged image. For automatic selection, retry the CPU pair if the
//    GPU pair fails. Explicit GPU requests should propagate stage errors.
// 3. Check the returned Outcome before calling position_at(offset). Its
//    byte_column is suitable for physical diagnostics and utf16_column for
//    UTF-16 consumers. Both are one-based; subtract one only at an API boundary
//    that requires zero-based coordinates.
// 4. Use phase=translated to reject requests involving splice removal,
//    trigraph replacement or other transformed text. Such requests require a
//    separate physical-to-translated offset map.

} } // namespace cxc::gpu_compile
