#pragma once

#include "scalar.hpp"
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

enum class ScriptStatementKind { expression, declaration, function_definition };

struct ScriptStatement {
    ScriptStatementKind kind = ScriptStatementKind::expression;
    std::string source;             // Owning copy, including comments and whitespace.
    std::size_t byte_begin = 0;     // Zero-based, inclusive source byte offset.
    std::size_t byte_end = 0;       // Zero-based, exclusive source byte offset.
    std::size_t line_begin = 1;     // One-based source line.
    std::size_t line_end = 1;       // One-based line containing the last source byte.
};

enum class ScriptIncompleteKind { unterminated_string, unterminated_block_comment,
                                  unmatched_closer, unclosed_group, unfinished_statement };
struct ScriptDiagnostic {
    ScriptIncompleteKind kind = ScriptIncompleteKind::unfinished_statement;
    std::string message;
    std::size_t byte_offset = 0;
    std::size_t line = 1;
};

struct ScriptFeed {
    std::vector<ScriptStatement> statements;
    bool needs_more_input = false;
};
struct ScriptFinish {
    std::vector<ScriptStatement> statements;
    std::optional<ScriptDiagnostic> incomplete;
};

// A source-only segmenter. Offsets are byte offsets into the concatenation of
// all successful feed() inputs. No statement is executed by this class.
class ReplScriptSegmenter {
    std::string source_;
    std::size_t emitted_ = 0;
    bool finished_ = false;
public:
    Result<ScriptFeed> feed(std::string_view chunk);
    Result<ScriptFinish> finish();
    void reset() noexcept { source_.clear(); emitted_ = 0; finished_ = false; }
    std::size_t bytes_received() const noexcept { return source_.size(); }
};

// Segment one complete source buffer. A final top-level newline may terminate
// an expression; declarations and function definitions require their grammar's
// explicit terminator (semicolon or closing function body).
Result<std::vector<ScriptStatement>> segment_repl_script(std::string_view source);

} } // namespace cxc::interpret
