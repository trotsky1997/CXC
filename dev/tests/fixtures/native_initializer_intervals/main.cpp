// SPDX-License-Identifier: Apache-2.0
#include "sema/c_initializer_intervals.h"

using sema::CArrayWrite;
using sema::CInitializerResets;
using sema::WinningInitializerSpans;
using sema::WinningUnionSelections;

namespace {

// Independent pointwise oracle. The implementation under test uses an
// active heap and a compressed interval tree, never a dense element array.
bool matches(const std::vector<CArrayWrite>& writes)
{
	auto working = writes;
	const auto spans = WinningInitializerSpans(working);
	const auto selections = WinningUnionSelections(writes);
	for (uint64_t element = 0; element < 3; ++element)
	{
		uint32_t ranks[2] = {};
		for (const auto& w : writes)
			if (w.first <= element && element < w.limit && ranks[w.value] < w.rank)
				ranks[w.value] = w.rank;
		const uint32_t winner = ranks[1] > ranks[0] ? 1 : 0;
		unsigned overlap = 0;
		for (const auto& span : spans)
			if (span.first <= element && element < span.limit)
			{
				if (span.rank != ranks[winner] || span.value != winner)
					return false;
				++overlap;
			}
		unsigned selected = 0;
		for (const auto& item : selections)
			if (item.selection.first <= element && element < item.selection.limit)
			{
				if (item.selection.rank != ranks[winner] || item.selection.value != winner ||
					item.different != ranks[1 - winner])
					return false;
				++selected;
			}
		const unsigned expected = ranks[winner] ? 1 : 0;
		if (overlap != expected || selected != expected)
			return false;
	}
	return true;
}

bool persistent_resets()
{
	// Above the 32-bit boundary. Child resets mask only overlapping older
	// writes, and querying the old version must still observe its old spans.
	const uint64_t base = uint64_t(1) << 33;
	const CArrayWrite parent{ base, base + 8, 0, 1 };
	const CArrayWrite child{ base + 2, base + 6, 1, 3 };
	const CArrayWrite candidate{ base, base + 8, 7, 2 };
	CInitializerResets resets({ parent, child }, base + 8);
	const auto root = resets.root({ parent });
	const auto nested = resets.add(root, child);
	std::vector<CArrayWrite> retained;
	resets.clip(nested, candidate, retained);
	if (retained.size() != 2 || retained[0].first != base || retained[0].limit != child.first ||
		retained[1].first != child.limit || retained[1].limit != base + 8)
		return false;
	retained.clear();
	resets.clip(root, candidate, retained);
	if (retained.size() != 1 || retained[0].first != base || retained[0].limit != base + 8)
		return false;
	retained.clear();
	resets.clip(resets.restrict_to(root, { child }), candidate, retained);
	return retained.empty();
}

} // namespace

int main()
{
	if (!matches({}) || !matches({ { 1, 2, 0, 1 } }))
		return 1;
	// Every nonempty interval on three elements, every ordered triple
	// of such intervals, and all eight assignments of two union members.
	const uint64_t starts[] = { 0, 0, 0, 1, 1, 2 };
	const uint64_t limits[] = { 1, 2, 3, 2, 3, 3 };
	for (unsigned code = 0; code != 216; ++code)
		for (unsigned mask = 0; mask != 8; ++mask)
		{
			auto state = code;
			std::vector<CArrayWrite> writes;
			for (unsigned i = 0; i != 3; ++i)
			{
				const auto interval = state % 6;
				state /= 6;
				writes.push_back({ starts[interval], limits[interval], (mask >> i) & 1u, i + 1 });
			}
			if (!matches(writes))
				return 2;
		}
	return persistent_resets() ? 42 : 3;
}
