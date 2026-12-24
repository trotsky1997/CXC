#include "gpu_compile/lowir_phi_constants.hpp"

#include <cassert>
#include <cstdint>

using namespace cxc::gpu_compile;

namespace {

// Decode test operands by their original location. This keeps the tests
// independent of the spelling of LowIR's Value constructors.
void test_incoming_constants() {
    CriticalEdgeResult edges;
    edges.edges.resize(2);
    edges.edges[0].predecessor = 2;
    edges.edges[0].successor = 7;
    edges.edges[0].transfers.resize(1);
    edges.edges[0].transfers[0].destination = 9;
    edges.edges[1].predecessor = 4;
    edges.edges[1].successor = 7;
    edges.edges[1].transfers.resize(1);
    edges.edges[1].transfers[0].destination = 9;
    ConstPropResult propagation;
    propagation.converged = true;
    propagation.temps.resize(4);
    propagation.temps[3].state = ConstState::known;
    propagation.temps[3].value = 42;
    const PhiConstantDecoder decode = [&](const lowir::Value& value) {
        PhiConstantOperand operand;
        if (&value == &edges.edges[0].transfers[0].source) {
            operand.kind = PhiConstantOperand::Kind::literal;
            operand.literal = 0;
        } else {
            operand.kind = PhiConstantOperand::Kind::temporary;
            operand.temporary = 3;
        }
        return operand;
    };
    auto result = lowir_phi_constants(edges, propagation, decode);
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
    result = lowir_phi_constants(edges, propagation, decode);
    assert(result.observations[0].value && *result.observations[0].value == 0);
    assert(result.observations[1].status == PhiConstantStatus::unavailable);
    assert(!result.observations[1].value);
    assert(result.observations[1].source_temporary == 3);

    propagation.converged = true;
    propagation.temps[3].state = ConstState::unknown;
    result = lowir_phi_constants(edges, propagation, decode);
    assert(result.observations[1].status == PhiConstantStatus::unavailable);
    assert(!result.observations[1].value);
    propagation.temps.clear();
    result = lowir_phi_constants(edges, propagation, decode);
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
    const PhiConstantDecoder decode = [](const lowir::Value&) {
        PhiConstantOperand operand;
        operand.kind = PhiConstantOperand::Kind::literal;
        operand.literal = 17;
        return operand;
    };
    auto result = lowir_phi_constants(edges, propagation, decode);
    assert(result && result.observations.size() == 2);
    for (const auto& observation : result.observations) {
        assert(observation.status == PhiConstantStatus::ambiguous);
        assert(!observation.value);
    }
    edges.error = CriticalEdgeError::DuplicatePhiPredecessor;
    result = lowir_phi_constants(edges, propagation, decode);
    assert(!result && result.observations.empty());
}

} // namespace

int main() {
    test_incoming_constants();
    test_duplicate_ambiguity();
}
