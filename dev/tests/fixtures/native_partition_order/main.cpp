// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/strict_fact_partitions.hpp"
#include <cstdint>
#include <vector>

int main()
{
	using namespace cxc::gpu_compile;
	const uint32_t high = UINT32_MAX;
	// Sparse identities at a band boundary and in the last band. Repeated
	// IDs are set members, not separate diagnostics.
	std::vector<StrictFactPartitionNode> graph(3);
	graph[0].generate = { high, 64, 0, 63, 64, high };
	graph[1].predecessors = { 0 };
	graph[1].use = { high, 64, 63, 0, 0 };
	graph[1].kill = { 64, 0 };
	graph[1].source_byte_offset = 111;
	graph[2].predecessors = { 1 };
	graph[2].use = { high, 63, 0, 64, high };
	graph[2].source_byte_offset = 222;
	const auto result = analyze_strict_fact_partitions(graph, Device::cpu, 16);
	if (!result || result.used != Device::cpu || result.value.diagnostics.size() != 6 ||
		result.value.in_facts.size() != 3 || result.value.out_facts.size() != 3)
		return 1;
	const uint32_t expected[] = { 0, 63, 64, high, 63, high };
	for (unsigned i = 0; i < 6; ++i)
	{
		const auto& d = result.value.diagnostics[i];
		if (d.node_index != (i < 4 ? 1u : 2u) || d.source_byte_offset != (i < 4 ? 111u : 222u) ||
			d.fact_id != expected[i] || d.invalid_after_transfer != (i != 0 && i != 2))
			return 2;
	}
	const auto& incoming = result.value.in_facts[1];
	const auto& outgoing = result.value.out_facts[1];
	if (incoming.size() != 4 || outgoing.size() != 2)
		return 3;
	for (unsigned i = 0; i < 4; ++i)
		if (incoming[i] != expected[i])
			return 4;
	if (outgoing[0] != 63 || outgoing[1] != high)
		return 5;
	if (analyze_strict_fact_partitions(graph, Device::cpu, 0))
		return 6;
	graph[1].generate = { 64 };
	const auto invalid = analyze_strict_fact_partitions(graph, Device::cpu, 16);
	if (invalid || invalid.error.empty() || !invalid.value.diagnostics.empty() || !invalid.value.out_facts.empty())
		return 7;
	return 42;
}
