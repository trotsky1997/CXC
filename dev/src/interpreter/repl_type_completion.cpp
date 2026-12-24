// SPDX-License-Identifier: Apache-2.0
#include "repl_type_completion.hpp"

#include <algorithm>
#include <utility>

namespace cxc::interpret {
namespace {
bool identifier_start(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool identifier_continue(unsigned char c) {
    return identifier_start(c) || (c >= '0' && c <= '9');
}

bool starts_with(std::string_view text, std::string_view prefix) {
    return text.size() >= prefix.size() && text.substr(0, prefix.size()) == prefix;
}
}

ReplTypeCompletionSnapshot::ReplTypeCompletionSnapshot(const Session& session) {
    entries_.reserve(session.types().size() + session.variables().size() +
                     session.functions().size());

    for (const auto& [name, type] : session.types()) {
        ReplTypeCompletionCandidate candidate;
        candidate.text = name;
        candidate.kind = ReplTypeCompletionKind::alias;
        candidate.has_type = true;
        candidate.type = type;
        entries_.push_back(std::move(candidate));
    }

    // Keep each declared name once. Its type is metadata, rather than a second
    // candidate for every alias of the same scalar kind.
    for (const auto& [name, variable] : session.variables()) {
        ReplTypeCompletionCandidate candidate;
        candidate.text = name;
        candidate.kind = ReplTypeCompletionKind::variable_type;
        candidate.has_type = true;
        candidate.type = variable.type;
        entries_.push_back(std::move(candidate));
    }

    for (const auto& [name, function] : session.functions()) {
        ReplTypeCompletionCandidate candidate;
        candidate.text = name;
        candidate.kind = ReplTypeCompletionKind::function;
        candidate.has_signature = true;
        candidate.result_type = function.result;
        candidate.parameters = function.parameters;
        entries_.push_back(std::move(candidate));
    }

    std::stable_sort(entries_.begin(), entries_.end(),
                     [](const auto& left, const auto& right) {
                         if (left.text != right.text) return left.text < right.text;
                         return left.kind < right.kind;
                     });
}

std::vector<ReplTypeCompletionCandidate> ReplTypeCompletionSnapshot::complete(
    std::string_view source, std::size_t cursor) const {
    cursor = std::min(cursor, source.size());
    std::size_t begin = cursor;
    while (begin && identifier_continue(static_cast<unsigned char>(source[begin - 1])))
        --begin;
    const auto prefix = source.substr(begin, cursor - begin);
    std::size_t end = cursor;
    while (end < source.size() && identifier_continue(static_cast<unsigned char>(source[end])))
        ++end;
    if (begin < end && !identifier_start(static_cast<unsigned char>(source[begin])))
        return {};

    std::vector<ReplTypeCompletionCandidate> result;
    for (const auto& entry : entries_) {
        if (!starts_with(entry.text, prefix)) continue;
        auto candidate = entry;
        candidate.begin = begin;
        candidate.end = end;
        result.push_back(std::move(candidate));
    }
    return result;
}

} // namespace cxc::interpret
