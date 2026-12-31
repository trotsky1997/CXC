// SPDX-License-Identifier: Apache-2.0
#include "opt/optimizer_analysis.h"
#include "opt/optimizer_report.h"
#include "support/phase_clock.h"

namespace {
std::string line(const opt::OptimizerStats& stats)
{
#if __STDC_HOSTED__
    return opt::describe_stats(stats);
#else
    return opt::report::stats(stats, "pa33_opt_stats");
#endif
}
}

int main(int argc, char**)
{
    if (argc > 1) {
        opt::report::unlinked("promote_slots", "a%b");
        opt::report::invalid("cleanup_cfg", "f", "broken: \xce\xb1");
        opt::report::stale(false, "remove_dead_code", "x");
        opt::report::stale(true, "fold", "y");
        opt::report::stop();
    }

    const auto start = cxc::support::phase_now();
    opt::Cfg a, b;
    if (opt::analysis::stale(a.succs, b.succs)) return 5;
    a.block_count = 2;
    a.succs.push_back(11);
    b.succs.push_back(12);
    if (!opt::analysis::stale(a.succs, b.succs)) return 6;
    b.succs[0] = 11;
    if (opt::analysis::stale(a.succs, b.succs)) return 7;
    b.succs.push_back(15);
    if (!opt::analysis::stale(a.succs, b.succs) || !opt::analysis::stale(b.succs, a.succs)) return 8;
    a.tree.children.push_back(33);
    b.flags.push_back(9);
    auto* first = a.succs.data();
    auto* second = b.succs.data();
    auto* tree = a.tree.children.data();
    opt::analysis::exchange_cfg(a, b);
    if (a.block_count || b.block_count != 2 || a.succs.data() != second || b.succs.data() != first ||
        b.tree.children.data() != tree || a.flags[0] != 9 || !b.flags.empty()) return 9;
    opt::analysis::exchange_cfg(a, b);
    if (a.succs.data() != first || b.succs.data() != second || a.tree.children[0] != 33) return 10;
    opt::OptimizerStats s;
#if CPPGM_TELEMETRY_ENABLED
    s.functions = 1;
    s.instructions_in = 18446744073709551615ULL;
    s.instructions_out = 4294967296ULL;
    s.blocks_in = 4;
    s.blocks_out = 5;
    s.folded = 6;
    s.propagated = 7;
    s.reused = 8;
    s.dead = 9;
    s.branches_folded = 10;
    s.blocks_removed = 11;
    s.blocks_merged = 12;
    s.slots_promoted = 13;
    s.phis_inserted = 14;
    s.calls_inlined = 15;
    s.calls_forwarded = 16;
    s.inlined_instructions = 17;
    s.functions_pruned = 18;
    s.loads_reused = 19;
    s.stores_removed = 20;
    s.loops_removed = 21;
    s.loops_unrolled = 22;
    s.bit_recurrences_folded = 23;
    s.bit_table_bytes = 24;
    s.invariants_hoisted = 25;
    s.stores_sunk = 26;
    s.loops_vectorized = 27;
    s.loops_interchanged = 28;
    s.loops_unswitched = 29;
    s.counters_shifted = 30;
    s.counters_widened = 31;
    s.multiplies_reduced = 32;
    s.tail_calls_removed = 33;
    s.math_calls_shared = 34;
    s.specialized = 35;
    s.calls_speculated = 36;
    const double times[] = {0.0, -0.0, 0.00001, 0.0001, 123456.5, 123455.5,
                            999999.5, 0x1p-1074, 0x1.fffffffffffffp1023};
    for (double value : times) {
        s.optimize_ms = value;
        if (!opt::report::bytes::write_report_line(opt::report::bytes::stdout_sink(), line(s)))
            return 1;
    }
#else
    if (!line(s).empty())
        return 2;
#endif
    return cxc::support::milliseconds_since(start) >= 0.0 ? 42 : 4;
}
