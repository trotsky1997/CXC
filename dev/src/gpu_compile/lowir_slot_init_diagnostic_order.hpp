// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir_init_facts.hpp"
#include <utility>

namespace cxc { namespace gpu_compile { namespace detail {

inline bool slot_init_diagnostic_before(const LowirInitDiagnostic& a,
                                         const LowirInitDiagnostic& b,
                                         std::size_t* measured_comparisons) {
    if (measured_comparisons) *measured_comparisons += 1;
    if (a.instruction != b.instruction)
        return a.instruction < b.instruction;
    return a.slot != b.slot ? a.slot < b.slot : a.field_offset < b.field_offset;
}

inline void exchange_slot_init_diagnostic(LowirInitDiagnostic& a, LowirInitDiagnostic& b) {
    LowirInitDiagnostic saved=std::move(a);
    a=std::move(b);
    b=std::move(saved);
}

inline void sift_slot_init_diagnostics(std::vector<LowirInitDiagnostic>& rows,
                                       std::size_t root, std::size_t end,
                                       std::size_t* measured_comparisons) {
    // Bounded child arithmetic, whole-row ownership moves, no scratch storage.
    while (root < end / 2) {
        std::size_t child = root * 2 + 1;
        if (child + 1 < end && slot_init_diagnostic_before(rows[child], rows[child+1], measured_comparisons)) ++child;
        if (!slot_init_diagnostic_before(rows[root], rows[child], measured_comparisons)) break;
        exchange_slot_init_diagnostic(rows[root],rows[child]);
        root=child;
    }
}

// Exact previous lexicographic comparator; as before, equivalent rows do
// not have a promised tie ordering. Keep the complete diagnostic owner.
inline void order_slot_init_diagnostics(std::vector<LowirInitDiagnostic>& rows,
                                        std::size_t* measured_comparisons=nullptr) {
    const auto n=rows.size();
    for (std::size_t root=n/2; root!=0;) sift_slot_init_diagnostics(rows,--root,n,measured_comparisons);
    for (std::size_t end=n; end>1;) {
        --end;
        exchange_slot_init_diagnostic(rows[0],rows[end]);
        sift_slot_init_diagnostics(rows,0,end,measured_comparisons);
    }
}

} } } // namespace cxc::gpu_compile::detail
