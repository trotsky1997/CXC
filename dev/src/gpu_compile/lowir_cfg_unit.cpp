#include "lowir_cfg.hpp"

// Source-only direct fixtures. These small bodies can be used by a local
// unit harness without a parser, Program, or reachability invocation.
namespace cxc { namespace gpu_compile { namespace lowir_cfg_fixtures {

lowir::FunctionBody branch_fixture()
{
    lowir::FunctionBody body;
    body.blocks.resize(4); // BlockId 2 is deliberately unplaced.
    body.layout = { 0, 3, 1 };

    lowir::Instruction branch{};
    branch.op = lowir::Opcode::Branch;
    branch.ops[1] = lowir::Value::block(3);
    branch.ops[2] = lowir::Value::block(1);
    body.instructions.push_back(branch);
    body.blocks[0].first = body.blocks[0].last = 0;

    lowir::Instruction ret{};
    ret.op = lowir::Opcode::Return;
    body.instructions.push_back(ret);
    body.blocks[3].first = body.blocks[3].last = 1;
    body.instructions.push_back(ret);
    body.blocks[1].first = body.blocks[1].last = 2;
    return body;
}

lowir::FunctionBody switch_fixture()
{
    lowir::FunctionBody body;
    body.blocks.resize(3);
    body.layout = { 2, 0, 1 };

    lowir::Instruction sw{};
    sw.op = lowir::Opcode::Switch;
    sw.ops[1] = lowir::Value::block(0); // default
    sw.extra_first = 0;
    sw.extra_count = 4; // (case, destination) pairs
    body.operands = { lowir::Value::make(lowir::ValueKind::Integer, 0), lowir::Value::block(1),
                      lowir::Value::make(lowir::ValueKind::Integer, 1), lowir::Value::block(0) };
    body.instructions.push_back(sw);
    body.blocks[2].first = body.blocks[2].last = 0;

    lowir::Instruction ret{};
    ret.op = lowir::Opcode::Return;
    body.instructions.push_back(ret);
    body.blocks[0].first = body.blocks[0].last = 1;
    body.instructions.push_back(ret);
    body.blocks[1].first = body.blocks[1].last = 2;
    return body;
}

} } } // namespace cxc::gpu_compile::lowir_cfg_fixtures
