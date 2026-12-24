#include "repl_completion.hpp"
#include "repl.hpp"

#include <algorithm>
#include <utility>

namespace cxc::interpret {
namespace {

bool identifier_start(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool identifier_continue(char c) noexcept {
    return identifier_start(c) || (c >= '0' && c <= '9');
}

// REPL control-flow and scalar type spellings.
constexpr const char* keywords[] = {
    "bool", "break", "continue", "do", "double", "else", "float", "for",
    "if", "int", "long", "return", "short", "signed", "unsigned", "void", "while"
};

} // namespace

ReplCompletionSnapshot::ReplCompletionSnapshot(const Session& session) {
    const auto declarations = ReplTypeCompletionSnapshot(session).complete({}, 0);
    const auto append = [&](ReplTypeCompletionKind selected, ReplCompletionKind kind) {
        for (const auto& declaration : declarations) if (declaration.kind == selected) {
            ReplCompletionCandidate entry;
            entry.text = declaration.text;
            entry.kind = kind;
            entry.has_type = declaration.has_type;
            entry.type = declaration.type;
            entry.has_signature = declaration.has_signature;
            entry.result_type = declaration.result_type;
            entry.parameters = declaration.parameters;
            entries_.push_back(std::move(entry));
        }
    };
    // Insert declarations first so they take precedence over keyword spellings.
    append(ReplTypeCompletionKind::variable_type, ReplCompletionKind::variable);
    for (const auto& text : session.texts())
        entries_.push_back({text.first, ReplCompletionKind::variable});
    for (const auto& array : session.arrays())
        entries_.push_back({array.first, ReplCompletionKind::variable});
    append(ReplTypeCompletionKind::alias, ReplCompletionKind::type);
    append(ReplTypeCompletionKind::function, ReplCompletionKind::function);
    for (const char* keyword : keywords)
        entries_.push_back({keyword, ReplCompletionKind::keyword});

    // Preserve insertion order for equal names, including variable/function ties.
    std::stable_sort(entries_.begin(), entries_.end(),
                     [](const auto& a, const auto& b) { return a.text < b.text; });
    entries_.erase(std::unique(entries_.begin(), entries_.end(),
                               [](const auto& a, const auto& b) { return a.text == b.text; }),
                   entries_.end());
}

std::vector<ReplCompletionCandidate> ReplCompletionSnapshot::complete(
    std::string_view source, std::size_t cursor) const {
    cursor = std::min(cursor, source.size());
    std::size_t begin = cursor;
    while (begin > 0 && identifier_continue(source[begin - 1])) --begin;
    std::size_t end = cursor;
    while (end < source.size() && identifier_continue(source[end])) ++end;

    // Do not offer identifier completions inside a numeric word such as 123abc.
    if (begin < end && !identifier_start(source[begin])) return {};
    const auto prefix = source.substr(begin, cursor - begin);
    std::vector<ReplCompletionCandidate> result;
    const auto first = std::lower_bound(entries_.begin(), entries_.end(), prefix,
        [](const auto& entry, std::string_view value) { return std::string_view(entry.text) < value; });
    for (auto it = first; it != entries_.end(); ++it) {
        if (std::string_view(it->text).substr(0, prefix.size()) != prefix) break;
        auto candidate = *it;
        candidate.begin = begin;
        candidate.end = end;
        result.push_back(std::move(candidate));
    }
    return result;
}

} // namespace cxc::interpret
