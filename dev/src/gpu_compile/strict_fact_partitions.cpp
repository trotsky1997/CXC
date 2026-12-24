#include "strict_fact_partitions.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <string>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

struct Partition {
    // Sorted original IDs, with local bit position equal to ID - band_base.
    std::vector<std::uint32_t> ids;
};

bool fail(Outcome<StrictFactPartitionsResult>& result, const char* message) {
    result.error = message;
    return false;
}

void append_ids(std::vector<std::uint32_t>& output,
                std::uint64_t bits,
                std::uint32_t band_base) {
    for (std::uint32_t bit = 0; bit < 64; ++bit) {
        if ((bits & (std::uint64_t{1} << bit)) != 0)
            output.push_back(band_base + bit);
    }
}

} // namespace

Outcome<StrictFactPartitionsResult> analyze_strict_fact_partitions(
    const std::vector<StrictFactPartitionNode>& nodes,
    Device requested,
    std::uint32_t maximum_rounds) {
    Outcome<StrictFactPartitionsResult> result;
    if (nodes.size() > std::numeric_limits<std::uint32_t>::max()) {
        fail(result, "strict-fact partition node count exceeds uint32 range");
        return result;
    }

    // An ordered map makes solver invocation and merging deterministic. Only
    // occupied numeric 64-ID bands are materialized, even for very high IDs.
    std::map<std::uint32_t, Partition> partitions;
    for (const StrictFactPartitionNode& node : nodes) {
        for (std::uint32_t id : node.generate)
            partitions[id / 64].ids.push_back(id);
        for (std::uint32_t id : node.kill)
            partitions[id / 64].ids.push_back(id);
        for (std::uint32_t id : node.use)
            partitions[id / 64].ids.push_back(id);
    }
    for (auto& entry : partitions) {
        std::vector<std::uint32_t>& ids = entry.second.ids;
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    }

    StrictFactPartitionsResult combined;
    combined.in_facts.resize(nodes.size());
    combined.out_facts.resize(nodes.size());
    bool have_device = false;

    for (const auto& entry : partitions) {
        const std::uint32_t band = entry.first;
        if (band > std::numeric_limits<std::uint32_t>::max() / 64) {
            fail(result, "strict-fact partition base exceeds uint32 range");
            return result;
        }
        const std::uint32_t base = band * 64;
        std::vector<StrictNode> local;
        local.reserve(nodes.size());
        for (const StrictFactPartitionNode& source : nodes) {
            StrictNode target;
            target.predecessors = source.predecessors;
            target.source_byte_offset = source.source_byte_offset;
            for (std::uint32_t id : source.generate)
                if (id / 64 == band) target.generate |= std::uint64_t{1} << (id - base);
            for (std::uint32_t id : source.kill)
                if (id / 64 == band) target.kill |= std::uint64_t{1} << (id - base);
            for (std::uint32_t id : source.use)
                if (id / 64 == band) target.use_mask |= std::uint64_t{1} << (id - base);
            local.push_back(std::move(target));
        }

        Outcome<StrictFactsResult> solved =
            analyze_strict_facts(local, requested, maximum_rounds);
        if (!solved) {
            result.error = solved.error;
            result.used = solved.used;
            return result;
        }
        if (!have_device) {
            combined.used = solved.used;
            have_device = true;
        } else if (combined.used != solved.used) {
            fail(result, "strict-fact partitions reported inconsistent devices");
            result.used = solved.used;
            return result;
        }
        if (solved.value.rounds >
            std::numeric_limits<std::uint32_t>::max() - combined.rounds) {
            fail(result, "strict-fact partition round count exceeds uint32 range");
            result.used = solved.used;
            return result;
        }
        combined.rounds += solved.value.rounds;

        for (std::size_t i = 0; i < nodes.size(); ++i) {
            append_ids(combined.in_facts[i], solved.value.in_facts[i], base);
            append_ids(combined.out_facts[i], solved.value.out_facts[i], base);
        }
        for (const StrictDiagnostic& diagnostic : solved.value.diagnostics) {
            StrictFactPartitionDiagnostic merged;
            merged.node_index = diagnostic.node_index;
            merged.source_byte_offset = diagnostic.source_byte_offset;
            merged.fact_id = base + diagnostic.fact_id;
            merged.invalid_after_transfer = diagnostic.invalid_after_transfer;
            combined.diagnostics.push_back(merged);
        }
    }

    // Bands are processed by ascending base, and each underlying solver emits
    // diagnostics in node order. Sort explicitly to define the public order.
    for (auto& facts : combined.in_facts) {
        std::sort(facts.begin(), facts.end());
        facts.erase(std::unique(facts.begin(), facts.end()), facts.end());
    }
    for (auto& facts : combined.out_facts) {
        std::sort(facts.begin(), facts.end());
        facts.erase(std::unique(facts.begin(), facts.end()), facts.end());
    }
    std::sort(combined.diagnostics.begin(), combined.diagnostics.end(),
        [](const StrictFactPartitionDiagnostic& a,
           const StrictFactPartitionDiagnostic& b) {
            if (a.node_index != b.node_index) return a.node_index < b.node_index;
            return a.fact_id < b.fact_id;
        });

    result.value = std::move(combined);
    result.used = result.value.used;
    return result;
}

} } // namespace cxc::gpu_compile
