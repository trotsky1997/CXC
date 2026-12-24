#include "brackets.hpp"

#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {
constexpr std::uint32_t no_match = std::numeric_limits<std::uint32_t>::max();

bool same_delimiter(Delimiter a, Delimiter b) { return a == b; }

void scan_group(const BracketBatch& batch, std::uint32_t group,
                BracketResult& result, std::vector<std::uint32_t>& stack) {
    stack.clear();
    const std::uint32_t begin = batch.group_offsets[group];
    const std::uint32_t end = batch.group_offsets[group + 1];
    for (std::uint32_t i = begin; i < end; ++i) {
        const BracketToken& token = batch.tokens[i];
        if (token.side == BracketSide::open) {
            stack.push_back(i);
        } else if (stack.empty()) {
            result.issues.push_back({i, group, token.source_offset, BracketIssueKind::unmatched_close});
        } else if (!same_delimiter(batch.tokens[stack.back()].delimiter, token.delimiter)) {
            result.issues.push_back({i, group, token.source_offset, BracketIssueKind::mismatched_close});
            stack.pop_back();
        } else {
            const std::uint32_t opener = stack.back();
            stack.pop_back();
            result.match_indices[opener] = i;
            result.match_indices[i] = opener;
        }
    }
    for (std::uint32_t opener : stack) {
        result.issues.push_back({opener, group, batch.tokens[opener].source_offset,
                                 BracketIssueKind::unmatched_open});
    }
}
} // namespace

bool valid_bracket_batch(const BracketBatch& batch, std::string& error) {
    if (batch.group_offsets.empty()) {
        error = "bracket group_offsets must contain at least the initial zero";
        return false;
    }
    if (batch.group_offsets.front() != 0 || batch.group_offsets.back() != batch.tokens.size()) {
        error = "bracket group_offsets must span all tokens from zero";
        return false;
    }
    for (std::size_t i = 1; i < batch.group_offsets.size(); ++i) {
        if (batch.group_offsets[i] < batch.group_offsets[i - 1]) {
            error = "bracket group_offsets must be nondecreasing";
            return false;
        }
    }
    if (batch.tokens.size() > no_match || batch.group_offsets.size() - 1 > no_match) {
        error = "bracket batch exceeds 32-bit index capacity";
        return false;
    }
    for (const BracketToken& token : batch.tokens) {
        if (token.delimiter != Delimiter::paren && token.delimiter != Delimiter::square && token.delimiter != Delimiter::brace) {
            error = "bracket token has an invalid delimiter kind";
            return false;
        }
        if (token.side != BracketSide::open && token.side != BracketSide::close) {
            error = "bracket token has an invalid side";
            return false;
        }
    }
    error.clear();
    return true;
}

Outcome<BracketResult> brackets_cpu(const BracketBatch& batch) {
    Outcome<BracketResult> out;
    out.used = Device::cpu;
    if (!valid_bracket_batch(batch, out.error)) return out;
    out.value.match_indices.assign(batch.tokens.size(), no_match);
    std::vector<std::uint32_t> stack;
    for (std::size_t group = 0; group + 1 < batch.group_offsets.size(); ++group)
        scan_group(batch, static_cast<std::uint32_t>(group), out.value, stack);
    return out;
}

#ifndef CXC_GPU_CUDA
Outcome<BracketResult> brackets_gpu(const BracketBatch&) {
    Outcome<BracketResult> out; out.used = Device::gpu;
    out.error = "GPU backend unavailable"; return out;
}
#endif

Outcome<BracketResult> match_brackets(const BracketBatch& batch, Device requested) {
    if (requested == Device::cpu) return brackets_cpu(batch);
    auto accelerated = brackets_gpu(batch);
    if (requested == Device::gpu || accelerated) return accelerated;
    return brackets_cpu(batch);
}

} } // namespace cxc::gpu_compile
