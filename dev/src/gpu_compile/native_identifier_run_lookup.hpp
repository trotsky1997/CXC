#pragma once

#include "identifier_runs.hpp"

#include <cstddef>
#include <string>
#include <string_view>

namespace cxc { namespace gpu_compile {

// Owns a source snapshot and its identifier-run metadata. The index answers
// only whether an ASCII run is a safe raw-spelling hint at a physical offset;
// PPLexer must still make every tokenization decision.
//
// Caller integration: after producing IdentifierRuns for a source snapshot,
// construct this index from that same source and result. At a candidate
// physical offset, use find() only to skip a known-safe ASCII spelling scan;
// fall back to the normal PPLexer path whenever it returns false. Do not use
// this as an independent tokenizer or to replace phase 1-3 processing.
class NativeIdentifierRunLookup final {
public:
    NativeIdentifierRunLookup(std::string source, IdentifierRuns runs);

    // Returns true and assigns the exact raw ASCII candidate if `physical_start`
    // is the beginning of a whole safe run. On false, `candidate` is cleared.
    bool find(std::size_t physical_start, std::string_view& candidate) const noexcept;

    const std::string& source() const noexcept { return source_; }

private:
    bool is_safe_run(const IdentifierRun& run) const noexcept;

    std::string source_;
    IdentifierRuns runs_;
};

} } // namespace cxc::gpu_compile
