#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class RawLiteralUnsupportedKind : std::uint8_t {
    malformed_candidate,
    unterminated_literal,
    trigraph,
    line_splice,
    preprocessing_boundary
};

struct RawLiteralUnsupportedCase {
    RawLiteralUnsupportedKind kind = RawLiteralUnsupportedKind::malformed_candidate;
    std::size_t offset = 0;
};

struct RawLiteralRegion {
    // [begin,end) covers the optional encoding prefix through the closing quote.
    // content_begin and content_end delimit the literal body in [content_begin, content_end).
    std::size_t begin = 0;
    std::size_t content_begin = 0;
    std::size_t content_end = 0;
    std::size_t end = 0;
    std::string delimiter;
};

struct RawLiteralRegions {
    std::vector<RawLiteralRegion> regions;
    std::vector<RawLiteralUnsupportedCase> unsupported;
};

// Finds raw literals in source order. The accepted spellings are R, u8R, uR,
// UR and LR at identifier-token boundaries. Delimiters obey the C++ 16-byte
// limit and may not contain whitespace, parentheses, backslash or control bytes.
// The first exact )delimiter\" sequence closes the literal and may span lines.
Outcome<RawLiteralRegions> raw_literal_regions_cpu(const std::string& source);

// Candidate offsets point at the R byte. Each offset is checked independently;
// results are sorted by candidate offset regardless of input order.
Outcome<RawLiteralRegions> raw_literal_candidates_cpu(
    const std::string& source, const std::vector<std::size_t>& candidate_starts);

// Without a CUDA build or usable device this reports an error. The dispatcher
// falls back to CPU only for Device::automatic.
Outcome<RawLiteralRegions> raw_literal_candidates_gpu(
    const std::string& source, const std::vector<std::size_t>& candidate_starts);
Outcome<RawLiteralRegions> raw_literal_candidates(
    const std::string& source, const std::vector<std::size_t>& candidate_starts,
    Device requested);

} } // namespace cxc::gpu_compile
