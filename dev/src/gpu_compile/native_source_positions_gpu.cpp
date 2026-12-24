#include "native_source_positions_gpu.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

bool valid_options(const std::string& source, NativeSourceOptions options,
                   std::string& error) {
    if (options.phase != NativeSourcePhase::physical) {
        error = "Translated source positions require an offset mapping";
        return false;
    }
    if (options.begin_offset != 0 &&
        !(options.begin_offset == 3 && source.size() >= 3 &&
          static_cast<unsigned char>(source[0]) == 0xef &&
          static_cast<unsigned char>(source[1]) == 0xbb &&
          static_cast<unsigned char>(source[2]) == 0xbf)) {
        error = "Source begin offset must be zero or follow a UTF-8 BOM";
        return false;
    }
    // Stage coordinates use uint32_t, including the position after a break.
    if (source.size() >= std::numeric_limits<std::uint32_t>::max()) {
        error = "Source exceeds the supported line and column range";
        return false;
    }
    return true;
}

// Check the scalar boundary described by the stage flags. Reject inconsistent
// results before using them as indices into the owned source.
std::size_t utf8_width(const std::string& source, std::size_t i) {
    const auto byte = [&](std::size_t p) {
        return static_cast<unsigned char>(source[p]);
    };
    const unsigned char c = byte(i);
    if (c <= 0x7f) return 1;
    const std::size_t width = c >= 0xc2 && c <= 0xdf ? 2 :
        c >= 0xe0 && c <= 0xef ? 3 : c >= 0xf0 && c <= 0xf4 ? 4 : 0;
    if (!width || width > source.size() - i) return 0;
    for (std::size_t j = 1; j < width; ++j)
        if (byte(i + j) < 0x80 || byte(i + j) > 0xbf) return 0;
    const unsigned char second = byte(i + 1);
    if ((c == 0xe0 && second < 0xa0) || (c == 0xed && second > 0x9f) ||
        (c == 0xf0 && second < 0x90) || (c == 0xf4 && second > 0x8f)) return 0;
    return width;
}

bool valid_lines(const std::string& source, const SourceLineIndex& lines) {
    if (lines.empty()) return false;
    std::size_t begin = 0;
    for (std::size_t n = 0; n < lines.size(); ++n) {
        const SourceLine& line = lines[n];
        if (line.begin != begin || line.end < begin || line.next < line.end ||
            line.next > source.size()) return false;
        for (std::size_t i = begin; i < line.end; ++i)
            if (source[i] == '\r' || source[i] == '\n') return false;
        if (n + 1 == lines.size())
            return line.end == source.size() && line.next == source.size();
        if (line.end == source.size()) return false;
        std::size_t next = line.end + 1;
        if (source[line.end] == '\r') {
            if (next < source.size() && source[next] == '\n') ++next;
        } else if (source[line.end] != '\n') {
            return false;
        }
        if (line.next != next) return false;
        begin = next;
    }
    return false;
}

bool valid_columns(const std::string& source, const Utf8Columns& columns) {
    const std::size_t size = source.size();
    if (columns.flags.size() != size || columns.lines.size() != size ||
        columns.columns.size() != size) return false;
    std::size_t line = 1, column = 1;
    for (std::size_t i = 0; i < size;) {
        const std::size_t width = utf8_width(source, i);
        std::size_t end = i + (width ? width : 1);
        const bool newline = source[i] == '\r' || source[i] == '\n';
        const bool crlf = source[i] == '\r' && end < size && source[end] == '\n';
        if (crlf) ++end;
        for (std::size_t j = i; j < end; ++j) {
            const std::uint8_t expected = j == i ? (width ? utf8_scalar_lead : utf8_invalid) :
                (crlf ? utf8_scalar_lead : utf8_continuation);
            if (columns.flags[j] != expected || columns.lines[j] != line ||
                columns.columns[j] != column) return false;
        }
        if (newline) { ++line; column = 1; }
        else ++column;
        i = end;
    }
    return true;
}

} // namespace

Outcome<NativeSourcePositions> NativeSourcePositions::from_stages(
    std::string source, const Outcome<SourceLineIndex>& lines,
    const Outcome<Utf8Columns>& columns, NativeSourceOptions options) {
    Outcome<NativeSourcePositions> result;
    result.used = lines.used == columns.used ? lines.used : Device::automatic;
    if (!valid_options(source, options, result.error)) return result;
    if (!lines) { result.error = "Source line stage: " + lines.error; return result; }
    if (!columns) { result.error = "UTF-8 column stage: " + columns.error; return result; }
    if (!valid_lines(source, lines.value)) {
        result.error = "Invalid source line index";
        return result;
    }
    if (!valid_columns(source, columns.value)) {
        result.error = "Invalid UTF-8 column results";
        return result;
    }

    NativeSourcePositions index;
    index.source_ = std::move(source);
    index.lines_ = lines.value;
    index.begin_ = options.begin_offset;
    index.used_ = result.used;
    index.utf16_columns_.resize(index.source_.size());
    const auto& bytes = index.source_;
    const auto& flags = columns.value.flags;
    std::size_t column = 1;
    for (std::size_t i = index.begin_; i < bytes.size();) {
        const bool newline = bytes[i] == '\r' || bytes[i] == '\n';
        std::size_t end = i + 1;
        if (newline) {
            if (bytes[i] == '\r' && end < bytes.size() && bytes[end] == '\n') ++end;
        } else if (flags[i] == utf8_scalar_lead) {
            while (end < bytes.size() && flags[end] == utf8_continuation) ++end;
        }
        for (std::size_t j = i; j < end; ++j) index.utf16_columns_[j] = column;
        if (newline) column = 1;
        else column += end - i == 4 ? 2 : 1;
        i = end;
    }
    index.eof_column_ = column;
    result.value = std::move(index);
    return result;
}

Outcome<NativeSourcePositions> NativeSourcePositions::build_cpu(
    std::string source, NativeSourceOptions options) {
    Outcome<NativeSourcePositions> result;
    if (!valid_options(source, options, result.error)) return result;
    const auto lines = source_line_index_cpu(source);
    if (!lines) { result.error = "Source line stage: " + lines.error; return result; }
    const auto columns = utf8_columns_cpu(source);
    return from_stages(std::move(source), lines, columns, options);
}

Outcome<NativeSourcePosition> NativeSourcePositions::position_at(std::size_t offset) const {
    Outcome<NativeSourcePosition> result;
    result.used = used_;
    if (offset < begin_ || offset > source_.size()) {
        result.error = "Source offset outside the queryable range";
        return result;
    }
    const auto it = std::upper_bound(lines_.begin(), lines_.end(), offset,
        [](std::size_t value, const SourceLine& line) { return value < line.begin; });
    const std::size_t line_index = static_cast<std::size_t>(it - lines_.begin() - 1);
    const std::size_t start = std::max(lines_[line_index].begin, begin_);
    result.value = NativeSourcePosition{offset, line_index + 1, offset - start + 1,
        offset == source_.size() ? eof_column_ : utf16_columns_[offset]};
    return result;
}

} } // namespace cxc::gpu_compile
