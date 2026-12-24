#pragma once

#include "repl.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace cxc::interpret {

enum class ReplTypeCompletionKind { alias, variable_type, function };

struct ReplTypeCompletionCandidate {
    // Replacement text for the identifier immediately before the cursor.
    std::string text;
    ReplTypeCompletionKind kind = ReplTypeCompletionKind::alias;
    std::size_t begin = 0;
    std::size_t end = 0;

    // Present for aliases and variables. A variable's text is its own name;
    // its type remains the actual scalar kind retained by the declaration.
    bool has_type = false;
    K type = K::I32;

    // Present for function candidates. These are copied from the session's
    // declaration and do not invoke the function.
    bool has_signature = false;
    K result_type = K::I32;
    std::vector<ReplParameter> parameters;
};

// A read-only snapshot of type names and callable declarations in a Session.
// Construction and completion do not submit or evaluate source.
class ReplTypeCompletionSnapshot {
public:
    explicit ReplTypeCompletionSnapshot(const Session& session);

    // Match the identifier prefix immediately before cursor. Cursor is a byte
    // offset and is clamped to source.size(). Results are ordered by text.
    std::vector<ReplTypeCompletionCandidate> complete(std::string_view source,
                                                       std::size_t cursor) const;

private:
    std::vector<ReplTypeCompletionCandidate> entries_;
};

} // namespace cxc::interpret
