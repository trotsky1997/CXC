#pragma once

#include "repl_type_completion.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace cxc::interpret {

class Session;

enum class ReplCompletionKind { variable, function, keyword, type };

struct ReplCompletionCandidate {
    std::string text;
    ReplCompletionKind kind = ReplCompletionKind::keyword;
    // Half-open byte range in the supplied source, including any identifier suffix.
    std::size_t begin = 0;
    std::size_t end = 0;
    bool has_type = false;
    K type = K::I32;
    bool has_signature = false;
    K result_type = K::I32;
    std::vector<ReplParameter> parameters;
};

// Owns the names captured from the session. Subsequent session changes do not
// affect this snapshot. Capturing and querying never submit source for execution.
class ReplCompletionSnapshot {
public:
    explicit ReplCompletionSnapshot(const Session& session);

    // Match the identifier prefix immediately before cursor. Cursor is a byte
    // offset and is clamped to source.size(). Results are ordered by text.
    std::vector<ReplCompletionCandidate> complete(std::string_view source,
                                                  std::size_t cursor) const;

private:
    std::vector<ReplCompletionCandidate> entries_;
};

} // namespace cxc::interpret
