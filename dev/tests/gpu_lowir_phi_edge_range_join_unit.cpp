#include "gpu_compile/lowir_phi_edge_range_join.hpp"

#include <cassert>
#include <vector>

using namespace cxc::gpu_compile;

int main()
{
    LowirSignedRanges signed_ranges;
    signed_ranges.temps.resize(3);
    signed_ranges.temps[1] = {true, 32, -20, 20};
    signed_ranges.temps[2] = {true, 32, 5, 12};
    LowirValueIntervals unsigned_ranges;
    unsigned_ranges.temps.resize(3);
    unsigned_ranges.temps[1] = {true, 32, 0, 100};

    LowirPhiRangeIncoming a;
    a.phi = 10;
    a.predecessor = 3;
    a.destination = 8;
    a.temporary = 4;
    a.source = 1;
    auto b = a;
    b.predecessor = 5;
    b.source = 2;
    auto c = a;
    c.source = lowir::kNoId;
    auto d = a;
    d.destination = 9;

    LowirPhiRangeBranchEdge edge;
    edge.branch = 11;
    edge.predecessor = 3;
    edge.destination = 8;
    edge.true_edge = true;
    LowirSignedBranchRangeObservation sf;
    sf.branch = 11;
    sf.destination = 8;
    sf.subject = 1;
    sf.true_edge = true;
    sf.result.state = SignedRangeState::range;
    sf.result.interval = {true, 32, -5, 30};
    LowirBranchRangeObservation uf;
    uf.branch = 11;
    uf.destination = 8;
    uf.subject = 1;
    uf.true_edge = true;
    uf.result.state = UnsignedRangeState::range;
    uf.result.interval = {true, 32, 0, 9};

    auto wrong_subject = sf;
    wrong_subject.subject = 2;
    wrong_subject.result.state = SignedRangeState::contradictory;
    auto wrong_arm = uf;
    wrong_arm.true_edge = false;
    wrong_arm.result.state = UnsignedRangeState::contradictory;
    auto wrong_destination = sf;
    wrong_destination.destination = 9;
    wrong_destination.result.state = SignedRangeState::contradictory;

    auto projected = lowir_phi_edge_range_join({a, b, c, d}, {edge}, signed_ranges,
        unsigned_ranges, {sf, wrong_subject, wrong_destination}, {uf, wrong_arm});
    assert(projected.size() == 4);
    assert(projected[0].incoming.phi == 10 && projected[0].incoming.temporary == 4);
    assert(projected[0].incoming.predecessor == 3 && projected[0].incoming.destination == 8);
    assert(projected[0].incoming.source == 1 && projected[0].branch == 11);
    assert(projected[0].signed_range.state == SignedRangeState::range);
    assert(projected[0].signed_range.interval.minimum == -5);
    assert(projected[0].signed_range.interval.maximum == 20);
    assert(projected[0].unsigned_range.interval.maximum == 9);
    assert(projected[1].branch == lowir::kNoId);
    assert(projected[1].signed_range.interval.minimum == 5);
    assert(projected[1].unsigned_range.state == UnsignedRangeState::unknown);
    assert(projected[2].signed_range.state == SignedRangeState::unknown);
    assert(projected[3].signed_range.interval.minimum == -20);

    auto impossible = sf;
    impossible.result.interval = {true, 32, 21, 30};
    projected = lowir_phi_edge_range_join({a}, {edge}, signed_ranges, unsigned_ranges,
        {impossible}, {});
    assert(projected[0].signed_range.state == SignedRangeState::contradictory);
    assert(projected[0].unsigned_range.state == UnsignedRangeState::range);

    auto other_arm = edge;
    other_arm.true_edge = false;
    projected = lowir_phi_edge_range_join({a}, {edge, other_arm}, signed_ranges,
        unsigned_ranges, {sf}, {uf});
    assert(projected[0].branch == lowir::kNoId);
    assert(projected[0].signed_range.interval.minimum == -20);
    assert(projected[0].unsigned_range.interval.maximum == 100);

    auto unknown_source = a;
    unknown_source.source = 99;
    projected = lowir_phi_edge_range_join({unknown_source}, {}, signed_ranges,
        unsigned_ranges, {}, {});
    assert(projected[0].signed_range.state == SignedRangeState::unknown);
    assert(projected[0].unsigned_range.state == UnsignedRangeState::unknown);
    assert(lowir_phi_edge_range_join({}, {}, signed_ranges, unsigned_ranges, {}, {}).empty());
}
