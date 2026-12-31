#include "gpu_compile/lowir_phi_constants.hpp"

#include <cassert>
#include <cstdint>

using namespace cxc::gpu_compile;

namespace {

// Use actual LowIR operands and literal table, not a test decoder.
void test_incoming_constants() {
    CriticalEdgeResult edges;
    edges.edges.resize(2);
    edges.edges[0].predecessor = 2;
    edges.edges[0].successor = 7;
    edges.edges[0].transfers.resize(1);
    edges.edges[0].transfers[0].destination = 9;
    edges.edges[0].transfers[0].source = lowir::Value::make(lowir::ValueKind::Integer,0);
    edges.edges[1].predecessor = 4;
    edges.edges[1].successor = 7;
    edges.edges[1].transfers.resize(1);
    edges.edges[1].transfers[0].destination = 9;
    edges.edges[1].transfers[0].source = lowir::Value::temp(3);
    const std::vector<lowir::Literal> literals{{0,0}};
    ConstPropResult propagation;
    propagation.converged = true;
    propagation.temps.resize(4);
    propagation.temps[3].state = ConstState::known;
    propagation.temps[3].value = 42;
    auto result = lowir_phi_constants(edges, propagation, literals);
    assert(result && result.observations.size() == 2);
    assert(result.observations[0].predecessor == 2);
    assert(result.observations[0].successor == 7);
    assert(result.observations[0].destination == 9);
    assert(result.observations[0].status == PhiConstantStatus::literal);
    assert(result.observations[0].value && *result.observations[0].value == 0);
    assert(result.observations[1].predecessor == 4);
    assert(result.observations[1].source_temporary == 3);
    assert(result.observations[1].status == PhiConstantStatus::propagated);
    assert(result.observations[1].value && *result.observations[1].value == 42);

    propagation.converged = false;
    result = lowir_phi_constants(edges, propagation, literals);
    assert(result.observations[0].value && *result.observations[0].value == 0);
    assert(result.observations[1].status == PhiConstantStatus::unavailable);
    assert(!result.observations[1].value);
    assert(result.observations[1].source_temporary == 3);

    propagation.converged = true;
    propagation.temps[3].state = ConstState::unknown;
    result = lowir_phi_constants(edges, propagation, literals);
    assert(result.observations[1].status == PhiConstantStatus::unavailable);
    assert(!result.observations[1].value);
    propagation.temps.clear();
    result = lowir_phi_constants(edges, propagation, literals);
    assert(!result.observations[1].value);
}

void test_duplicate_ambiguity() {
    CriticalEdgeResult edges;
    edges.edges.resize(1);
    auto& edge = edges.edges[0];
    edge.predecessor = 1;
    edge.successor = 2;
    edge.transfers.resize(2);
    edge.transfers[0].destination = 5;
    edge.transfers[1].destination = 5;
    ConstPropResult propagation;
    edge.transfers[0].source=lowir::Value::make(lowir::ValueKind::Integer,0);
    edge.transfers[1].source=lowir::Value::make(lowir::ValueKind::Integer,0);
    const std::vector<lowir::Literal> literals{{17,0}};
    auto result = lowir_phi_constants(edges, propagation, literals);
    assert(result && result.observations.size() == 2);
    for (const auto& observation : result.observations) {
        assert(observation.status == PhiConstantStatus::ambiguous);
        assert(!observation.value);
    }
    edges.error = CriticalEdgeError::DuplicatePhiPredecessor;
    result = lowir_phi_constants(edges, propagation, literals);
    assert(!result && result.observations.empty());
}

void test_actual_operand_boundaries() {
    CriticalEdgeResult edges;
    edges.edges.resize(1);
    auto& edge=edges.edges[0];edge.predecessor=9;edge.successor=2;
    using lowir::Value;using lowir::ValueKind;
    edge.transfers.push_back(PhiTransfer{10,Value::make(ValueKind::Integer,0)});
    edge.transfers.push_back(PhiTransfer{11,Value::make(ValueKind::Integer,1)});
    edge.transfers.push_back(PhiTransfer{12,Value::make(ValueKind::Integer,2)});
    edge.transfers.push_back(PhiTransfer{13,Value::slot(0)});
    edge.transfers.push_back(PhiTransfer{14,Value::temp(lowir::kNoId)});
    edge.transfers.push_back(PhiTransfer{15,Value::temp(4)});
    edge.transfers.push_back(PhiTransfer{16,Value::temp(0)});
    const std::vector<lowir::Literal> literals{{~std::uint64_t{0},0},{5,1}};
    ConstPropResult propagation;
    propagation.converged=true;propagation.temps.resize(1);
    propagation.temps[0].state=ConstState::known;
    propagation.temps[0].value=std::optional<std::uint64_t>{0};
    const auto r=lowir_phi_constants(edges,propagation,literals);
    assert(r&&r.observations.size()==7);
    for(std::size_t i=0;i<r.observations.size();++i) {
        const auto& row=r.observations[i];const auto& source=edge.transfers[i].source;
        assert(row.predecessor==9&&row.successor==2&&row.destination==10+i);
        assert(row.source.kind==source.kind&&row.source.index==source.index);
    }
    assert(r.observations[0].status==PhiConstantStatus::literal&&r.observations[0].value&&*r.observations[0].value==~std::uint64_t{0});
    for(std::size_t i=1;i<6;++i)assert(r.observations[i].status==PhiConstantStatus::unavailable&&!r.observations[i].value);
    assert(r.observations[4].source_temporary==lowir::kNoId&&r.observations[5].source_temporary==4);
    assert(r.observations[6].source_temporary==0&&r.observations[6].status==PhiConstantStatus::propagated&&
           r.observations[6].value&&*r.observations[6].value==0);
    propagation.limit_reached=true;
    const auto limited=lowir_phi_constants(edges,propagation,literals);
    assert(limited&&limited.observations[6].status==PhiConstantStatus::unavailable&&!limited.observations[6].value);
    assert(limited.observations[0].status==PhiConstantStatus::literal&&limited.observations[0].value);
}

} // namespace

int main() {
    test_incoming_constants();
    test_duplicate_ambiguity();
    test_actual_operand_boundaries();
    return 0;
}
