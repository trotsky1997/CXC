// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "opt/optimizer.h"
#include "support/cppgm_counted_io.h"
#include <cstdlib>
#if __STDC_HOSTED__
#include <sstream>
#else
// The selected stdio archive exports this termination ABI in host.obj.
extern "C" [[noreturn]] void cxcrt_exit(int) noexcept;
#endif

namespace opt::report {
namespace bytes = cxc::support::byte_output;

inline void unlinked(const char* pass, const char* symbol)
{
	bytes::write_report_line(bytes::stderr_sink(),
		"lowiropt verify: unlinked definition used after ", pass, " in @", symbol);
}

inline void invalid(const char* pass, const char* symbol, const char* message)
{
	bytes::write_report_line(bytes::stderr_sink(),
		"lowiropt verify: invalid after ", pass, " in @", symbol, ": ", message);
}

inline void stale(bool missed, const char* pass, const char* symbol)
{
	bytes::write_report_line(bytes::stderr_sink(), "lowiropt verify: stale ",
		missed ? "EH reading" : "block map or use counts", " after ", pass, " in @", symbol);
}

[[noreturn]] inline void stop()
{
#if __STDC_HOSTED__
	std::exit(3);
#else
	// write_report_line already flushed the diagnostic.
	cxcrt_exit(3);
#endif
}

inline std::string stats(const OptimizerStats& s, const char* key)
{
#if CPPGM_TELEMETRY_ENABLED
#if __STDC_HOSTED__
	// Keep the maintenance tool's stream formatting and locale.
	std::ostringstream out;
	out << key;
	const auto counter = [&](const char* label, uint64_t value) { out << label << value; };
#else
	std::string out = key;
	const auto counter = [&](const char* label, uint64_t value) {
		out += label;
		out += std::to_string(value);
	};
#endif
	counter(" functions=", s.functions);
	counter(" instructions_in=", s.instructions_in);
	counter(" instructions_out=", s.instructions_out);
	counter(" blocks_in=", s.blocks_in);
	counter(" blocks_out=", s.blocks_out);
	counter(" folded=", s.folded);
	counter(" propagated=", s.propagated);
	counter(" reused=", s.reused);
	counter(" dead=", s.dead);
	counter(" branches_folded=", s.branches_folded);
	counter(" blocks_removed=", s.blocks_removed);
	counter(" blocks_merged=", s.blocks_merged);
	counter(" slots_promoted=", s.slots_promoted);
	counter(" phis_inserted=", s.phis_inserted);
	counter(" calls_inlined=", s.calls_inlined);
	counter(" calls_forwarded=", s.calls_forwarded);
	counter(" inlined_instructions=", s.inlined_instructions);
	counter(" functions_pruned=", s.functions_pruned);
	counter(" loads_reused=", s.loads_reused);
	counter(" stores_removed=", s.stores_removed);
	counter(" loops_removed=", s.loops_removed);
	counter(" loops_unrolled=", s.loops_unrolled);
	counter(" bit_recurrences_folded=", s.bit_recurrences_folded);
	counter(" bit_table_bytes=", s.bit_table_bytes);
	counter(" invariants_hoisted=", s.invariants_hoisted);
	counter(" stores_sunk=", s.stores_sunk);
	counter(" loops_vectorized=", s.loops_vectorized);
	counter(" loops_interchanged=", s.loops_interchanged);
	counter(" loops_unswitched=", s.loops_unswitched);
	counter(" counters_shifted=", s.counters_shifted);
	counter(" counters_widened=", s.counters_widened);
	counter(" multiplies_reduced=", s.multiplies_reduced);
	counter(" tail_calls_removed=", s.tail_calls_removed);
	counter(" math_calls_shared=", s.math_calls_shared);
	counter(" specialized=", s.specialized);
	counter(" calls_speculated=", s.calls_speculated);
#if __STDC_HOSTED__
	out << " optimize_ms=" << s.optimize_ms;
	return out.str();
#else
	bytes::write_report(out, " optimize_ms=", bytes::PhaseMilliseconds{s.optimize_ms});
	return out;
#endif
#else
	(void)s;
	(void)key;
	return {};
#endif
}
} // namespace opt::report
