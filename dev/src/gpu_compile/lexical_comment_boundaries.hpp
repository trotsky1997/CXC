#pragma once

#include "lexical_state_columns.hpp"

namespace cxc { namespace gpu_compile {

enum class CommentKind : std::uint8_t { line, block };
enum class CommentEndStatus : std::uint8_t {
    complete,
    line_eof,
    unterminated_block,
    unsupported,
    invalid_start
};

// The caller supplies a physical offset at a candidate opener. In the lexer,
// establish the opener in the native translation reader before requesting it.
struct CommentQuery {
    std::size_t begin = 0;
    CommentKind kind = CommentKind::line;
};

struct CommentBoundary {
    // Exclusive physical offset, including the opener and any closing */.
    // For line comments the newline is excluded. Use end only for complete
    // and line_eof results. An unterminated block reports source.size().
    std::size_t end = 0;
    CommentEndStatus status = CommentEndStatus::invalid_start;
};

struct CommentBoundaries {
    // One result per query, in input order, including duplicate queries.
    std::vector<CommentBoundary> boundaries;
    std::vector<LexicalUnsupportedCase> unsupported;
};

// Source and columns must describe the same physical bytes. The caller owns
// that correspondence. A zero-length source or query batch is permitted.
Outcome<CommentBoundaries> comment_boundaries_cpu(
    const std::string& source, const LexicalStateColumns& columns,
    const std::vector<CommentQuery>& queries);
Outcome<CommentBoundaries> comment_boundaries_gpu(
    const std::string& source, const LexicalStateColumns& columns,
    const std::vector<CommentQuery>& queries);
Outcome<CommentBoundaries> comment_boundaries(
    const std::string& source, const LexicalStateColumns& columns,
    const std::vector<CommentQuery>& queries, Device requested);

// PPLexer integration: after the native reader confirms an ordinary physical
// opener, batch CommentQuery entries using the source buffer's physical offsets.
// Build columns once with lexical_state_columns and pass the same bytes here.
// At skip_block_comment / skip_comment_bytes, consume a matching complete
// boundary only when the native reader's phase 1/2 and diagnostic requirements
// are satisfied. Preserve token_end_, cur_, and logical reader positioning by
// the same operations as the existing skip path. Use the native path for missing
// queries, unsupported or invalid_start results, unterminated blocks, retained
// comments, and any source requiring translation or diagnostic processing.
// line_eof identifies the physical end without synthesizing a newline. The
// lexer remains responsible for language options and source diagnostics.

} } // namespace cxc::gpu_compile
