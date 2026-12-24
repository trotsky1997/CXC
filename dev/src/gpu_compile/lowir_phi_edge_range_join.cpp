#include "lowir_phi_edge_range_join.hpp"

#include <cstddef>

namespace cxc { namespace gpu_compile {
namespace {

template<class EdgeRange, class Interval, class State>
EdgeRange initial_range(const std::vector<Interval>& temps, lowir::TempId source)
{
    EdgeRange result;
    if (source == lowir::kNoId || static_cast<std::size_t>(source) >= temps.size())
        return result;
    const auto& interval = temps[static_cast<std::size_t>(source)];
    if (interval.known && interval.width > 0 && interval.width <= 64 &&
        interval.minimum <= interval.maximum) {
        result.state = State::range;
        result.interval = interval;
    }
    return result;
}

template<class EdgeRange, class State>
void intersect_range(EdgeRange& result, const EdgeRange& fact)
{
    if (result.state == State::contradictory || fact.state == State::unknown)
        return;
    if (fact.state == State::contradictory) {
        result = fact;
        return;
    }
    if (fact.state != State::range || !fact.interval.known ||
        fact.interval.width == 0 || fact.interval.width > 64 ||
        fact.interval.minimum > fact.interval.maximum)
        return;
    if (result.state == State::unknown) {
        result = fact;
        return;
    }
    // Different interpretations of the source width cannot be intersected.
    if (result.interval.width != fact.interval.width)
        return;
    if (fact.interval.minimum > result.interval.minimum)
        result.interval.minimum = fact.interval.minimum;
    if (fact.interval.maximum < result.interval.maximum)
        result.interval.maximum = fact.interval.maximum;
    if (result.interval.minimum > result.interval.maximum) {
        result.state = State::contradictory;
        result.interval = {};
    }
}

template<class Observation>
bool matches(const Observation& fact, const LowirPhiRangeBranchEdge& edge,
             lowir::TempId source)
{
    return fact.branch == edge.branch && fact.destination == edge.destination &&
        fact.true_edge == edge.true_edge && fact.subject == source;
}

} // namespace

std::vector<LowirPhiEdgeRangeProjection> lowir_phi_edge_range_join(
    const std::vector<LowirPhiRangeIncoming>& incoming,
    const std::vector<LowirPhiRangeBranchEdge>& edges,
    const LowirSignedRanges& signed_ranges,
    const LowirValueIntervals& unsigned_ranges,
    const std::vector<LowirSignedBranchRangeObservation>& signed_facts,
    const std::vector<LowirBranchRangeObservation>& unsigned_facts)
{
    std::vector<LowirPhiEdgeRangeProjection> results;
    results.reserve(incoming.size());
    for (const auto& value : incoming) {
        LowirPhiEdgeRangeProjection projection;
        projection.incoming = value;
        projection.signed_range = initial_range<SignedEdgeRange, SignedRange, SignedRangeState>(
            signed_ranges.temps, value.source);
        projection.unsigned_range = initial_range<UnsignedEdgeRange, LowirValueInterval, UnsignedRangeState>(
            unsigned_ranges.temps, value.source);

        const LowirPhiRangeBranchEdge* matching_edge = nullptr;
        bool ambiguous = false;
        if (value.predecessor != lowir::kNoId && value.destination != lowir::kNoId) {
            for (const auto& edge : edges) {
                if (edge.branch == lowir::kNoId || edge.predecessor != value.predecessor ||
                    edge.destination != value.destination)
                    continue;
                if (matching_edge) {
                    ambiguous = true;
                    break;
                }
                matching_edge = &edge;
            }
        }
        if (matching_edge && !ambiguous && value.source != lowir::kNoId) {
            projection.branch = matching_edge->branch;
            projection.true_edge = matching_edge->true_edge;
            for (const auto& fact : signed_facts) {
                if (matches(fact, *matching_edge, value.source))
                    intersect_range<SignedEdgeRange, SignedRangeState>(projection.signed_range, fact.result);
            }
            for (const auto& fact : unsigned_facts) {
                if (matches(fact, *matching_edge, value.source))
                    intersect_range<UnsignedEdgeRange, UnsignedRangeState>(projection.unsigned_range, fact.result);
            }
        }
        results.push_back(projection);
    }
    return results;
}

} } // namespace cxc::gpu_compile
