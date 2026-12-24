#include "lowir_critical_edges.hpp"

#include <stdexcept>

namespace cxc { namespace gpu_compile {
namespace {

void require_critical_edges(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

lowir::FunctionBody critical_edge_fixture()
{
    lowir::FunctionBody body;
    // Original IDs differ from dense CFG indices. Block 2 is unplaced.
    body.blocks.resize(5);
    body.layout = { 3, 0, 4, 1 };

    lowir::Instruction branch{};
    branch.op = lowir::Opcode::Branch;
    branch.ops[1] = lowir::Value::block(0);
    branch.ops[2] = lowir::Value::block(1);
    body.instructions.push_back(branch);
    body.blocks[3].first = body.blocks[3].last = 0;

    lowir::Instruction jump{};
    jump.op = lowir::Opcode::Jump;
    jump.ops[0] = lowir::Value::block(1);
    body.instructions.push_back(jump);
    body.blocks[0].first = body.blocks[0].last = 1;

    lowir::Instruction ret{};
    ret.op = lowir::Opcode::Return;
    body.instructions.push_back(ret);
    body.blocks[4].first = body.blocks[4].last = 2;

    lowir::Instruction phi{};
    phi.op = lowir::Opcode::Phi;
    phi.result = 17;
    phi.extra_first = 0;
    phi.extra_count = 4;
    body.operands = {
        lowir::Value::block(0), lowir::Value::make(lowir::ValueKind::Integer, 42),
        lowir::Value::block(3), lowir::Value::make(lowir::ValueKind::Integer, 9)
    };
    body.instructions.push_back(phi);
    body.instructions.push_back(ret);
    body.blocks[1].first = 3;
    body.blocks[1].last = 4;
    return body;
}

const CriticalEdgeWork& find_edge(const CriticalEdgeResult& result,
                                  lowir::BlockId pred, lowir::BlockId succ)
{
    for (const auto& edge : result.edges)
        if (edge.predecessor == pred && edge.successor == succ) return edge;
    throw std::runtime_error("Expected CFG edge was absent");
}

} // namespace

// Local harness entry point. Failures remain active in release builds.
void test_lowir_critical_edges()
{
    auto body = critical_edge_fixture();
    const auto result = lower_critical_edges(body);
    require_critical_edges(static_cast<bool>(result), "Expected successful analysis");
    require_critical_edges(result.edges.size() == 3, "Expected three distinct edges");
    const auto& critical = find_edge(result, 3, 1);
    const auto& ordinary = find_edge(result, 0, 1);
    const auto& no_phi = find_edge(result, 3, 0);
    require_critical_edges(critical.critical, "Expected a critical edge");
    require_critical_edges(!ordinary.critical && !no_phi.critical, "Unexpected critical edge");
    require_critical_edges(no_phi.transfers.empty(), "Unexpected transfer on non-PHI edge");
    require_critical_edges(critical.transfers.size() == 1 && ordinary.transfers.size() == 1,
                           "Expected one transfer per incoming edge");
    require_critical_edges(critical.transfers[0].destination == 17 &&
                           ordinary.transfers[0].destination == 17, "Destination ID changed");
    require_critical_edges(critical.transfers[0].source.is(lowir::ValueKind::Integer) &&
                           critical.transfers[0].source.index == 9 &&
                           ordinary.transfers[0].source.index == 42, "PHI source mapping changed");
    require_critical_edges(body.layout == std::vector<std::uint32_t>({3, 0, 4, 1}) &&
                           body.instructions[3].result == 17 && body.operands.size() == 4,
                           "Analysis changed the input");

    body.operands[2] = lowir::Value::block(0);
    require_critical_edges(lower_critical_edges(body).error == CriticalEdgeError::DuplicatePhiPredecessor,
                           "Expected duplicate predecessor error");
    body.operands[2] = lowir::Value::block(4);
    require_critical_edges(lower_critical_edges(body).error == CriticalEdgeError::UnknownPhiPredecessor,
                           "Expected unknown predecessor error");
    body = critical_edge_fixture();
    body.instructions[3].extra_count = 2;
    require_critical_edges(lower_critical_edges(body).error == CriticalEdgeError::MissingPhiPredecessor,
                           "Expected missing predecessor error");
    body.instructions[3].extra_count = 3;
    require_critical_edges(lower_critical_edges(body).error == CriticalEdgeError::InvalidPhiOperands,
                           "Expected malformed PHI error");
    body.instructions[3].extra_count = 4;
    body.instructions[3].extra_first = UINT32_MAX;
    require_critical_edges(lower_critical_edges(body).error == CriticalEdgeError::InvalidPhiOperands,
                           "Expected out-of-range PHI error");
    body = critical_edge_fixture();
    body.instructions[0].ops[1] = lowir::Value::block(2);
    require_critical_edges(lower_critical_edges(body).error == CriticalEdgeError::InvalidCfg,
                           "Expected invalid CFG error");

    body = critical_edge_fixture();
    body.instructions[0].ops[1] = lowir::Value::block(1);
    body.instructions[0].ops[2] = lowir::Value::block(1);
    const auto repeated_arm = lower_critical_edges(body);
    require_critical_edges(static_cast<bool>(repeated_arm) && repeated_arm.edges.size() == 2,
                           "Duplicate branch arms must form one edge");
    require_critical_edges(!find_edge(repeated_arm, 3, 1).critical,
                           "Duplicate branch arms must not increase successor count");
}

} } // namespace cxc::gpu_compile
