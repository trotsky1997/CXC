#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class Delimiter : std::uint8_t { paren, square, brace };
enum class BracketSide : std::uint8_t { open, close };

struct BracketToken {
    Delimiter delimiter = Delimiter::paren;
    BracketSide side = BracketSide::open;
    // Byte offset in the original source, preserved through every result.
    std::uint64_t source_offset = 0;
};

struct BracketBatch {
    // CSR-style ranges into tokens. Must start at 0, end at tokens.size(),
    // and be nondecreasing. Each range is matched independently.
    std::vector<std::uint32_t> group_offsets;
    std::vector<BracketToken> tokens;
};

enum class BracketIssueKind : std::uint8_t {
    unmatched_open, unmatched_close, mismatched_close, depth_limit
};

struct BracketIssue {
    std::uint32_t token_index = 0;
    std::uint32_t group_index = 0;
    std::uint64_t source_offset = 0;
    BracketIssueKind kind = BracketIssueKind::unmatched_open;
};

struct BracketResult {
    // Global token indices; UINT32_MAX means that no matching token exists.
    std::vector<std::uint32_t> match_indices;
    std::vector<BracketIssue> issues;
};

bool valid_bracket_batch(const BracketBatch&, std::string& error);
Outcome<BracketResult> brackets_cpu(const BracketBatch&);
Outcome<BracketResult> brackets_gpu(const BracketBatch&);
inline Outcome<BracketResult> brackets_cuda(const BracketBatch& batch) { return brackets_gpu(batch); }
// A mismatching close consumes the current opener for recovery, records a
// mismatch at the close, and leaves both match indices unresolved.
Outcome<BracketResult> match_brackets(const BracketBatch&, Device requested);

} } // namespace cxc::gpu_compile
