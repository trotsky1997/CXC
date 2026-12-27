#include "lowir_branch_facts.hpp"

#include <cassert>
#include <cstdint>

namespace cxc { namespace gpu_compile {
namespace {

lowir::Value integer_value(std::uint32_t id)
{
    return lowir::Value::make(lowir::ValueKind::Integer, id);
}

lowir::Value block_value(std::uint32_t id)
{
    return lowir::Value::block(id);
}

lowir::Instruction branch(lowir::Value condition, std::uint32_t yes,
                          std::uint32_t no, std::uint32_t location)
{
    lowir::Instruction inst{};
    inst.op = lowir::Opcode::Branch;
    inst.next = lowir::kNoId;inst.result = lowir::kNoId;
    inst.ops[0] = condition;
    inst.ops[1] = block_value(yes);
    inst.ops[2] = block_value(no);
    inst.location = location;
    return inst;
}

lowir::Block block_with(lowir::InstId last)
{
    lowir::Block block{};
    block.first = last;
    block.last = last;
    return block;
}

} // namespace

void lowir_branch_facts_unit()
{
    lowir::FunctionBody body;
    body.literals.push_back(lowir::Literal{1, 0});
    body.literals.push_back(lowir::Literal{0, 0});
    body.instructions.push_back(branch(integer_value(0), 1, 2, 41));
    body.instructions.push_back(branch(integer_value(1), 2, 3, 42));
    body.instructions.push_back(branch(lowir::Value::temp(0), 3, 4, 43));
    body.instructions.push_back(branch(lowir::Value::temp(1), 4, 5, 44));
    body.instructions.push_back(branch(lowir::Value::temp(2), 5, 6, 45));
    // Real destination blocks 5 and 6 existed in the branch records but not
    // the previously uninvoked source-only fixture. Give each a real return.
    lowir::Instruction exit{};exit.op=lowir::Opcode::Return;
    exit.next=lowir::kNoId;exit.result=lowir::kNoId;
    body.instructions.push_back(exit);body.instructions.push_back(exit);
    for (lowir::InstId i = 0; i < body.instructions.size(); ++i)
        body.blocks.push_back(block_with(i));
    body.layout={0,1,2,3,4,5,6};
    body.locations.resize(45);

    ConstPropResult constants;
    constants.temps.resize(3);
    constants.temps[0].state = ConstState::known;
    constants.temps[0].value = 7;
    constants.temps[1].state = ConstState::known;
    constants.temps[1].value = 0;
    constants.temps[2].state = ConstState::unknown;

    const LowirBranchFactsResult facts = lowir_branch_facts(body, constants);
    assert(facts);
    assert(facts.branches.size() == 4);

    assert(facts.branches[0].instruction == 0);
    assert(facts.branches[0].location == 41);
    assert(facts.branches[0].taken == 1 && facts.branches[0].untaken == 2);

    assert(facts.branches[1].instruction == 1);
    assert(facts.branches[1].location == 42);
    assert(facts.branches[1].taken == 3 && facts.branches[1].untaken == 2);

    assert(facts.branches[2].instruction == 2);
    assert(facts.branches[2].location == 43);
    assert(facts.branches[2].taken == 3 && facts.branches[2].untaken == 4);

    assert(facts.branches[3].instruction == 3);
    assert(facts.branches[3].location == 44);
    assert(facts.branches[3].taken == 5 && facts.branches[3].untaken == 4);

    ConstPropResult failed;
    failed.error = "failed propagation";
    const LowirBranchFactsResult rejected = lowir_branch_facts(body, failed);
    assert(!rejected);
    assert(rejected.branches.empty());
    assert(rejected.error=="constant propagation result contains an error");

    const lowir::FunctionBody empty;
    const auto no_facts=lowir_branch_facts(empty,constants);
    assert(no_facts&&no_facts.branches.empty());
    body.literals.push_back(lowir::Literal{1,1});
    constants.temps.resize(5);
    constants.temps[3].state=ConstState::known; // no value
    constants.temps[4].state=ConstState::unsupported;constants.temps[4].value=9;
    body.instructions.push_back(branch(integer_value(2),1,2,0)); // nonzero high
    body.instructions.push_back(branch(integer_value(99),1,2,0));
    body.instructions.push_back(branch(lowir::Value::temp(99),1,2,0));
    body.instructions.push_back(branch(lowir::Value::none(),1,2,0));
    body.instructions.push_back(branch(lowir::Value::temp(3),1,2,0));
    body.instructions.push_back(branch(lowir::Value::temp(4),1,2,0));
    // Deliberately unplaced known branch: this collector scans instruction
    // storage, not CFG reachability. No claims about execution are made.
    body.instructions.push_back(branch(integer_value(0),1,2,0));
    const auto storage=lowir_branch_facts(body,constants);
    assert(storage&&storage.branches.size()==5);
    assert(storage.branches[4].instruction==13&&storage.branches[4].location==0);
    assert(storage.branches[4].taken==1&&storage.branches[4].untaken==2);

    body.instructions.push_back(branch(integer_value(0),99,2,0));
    const auto invalid_target=lowir_branch_facts(body,constants);
    assert(!invalid_target&&invalid_target.branches.empty()&&invalid_target.error=="branch has an invalid block destination");
    body.instructions.back().ops[1]=integer_value(0);
    const auto invalid_kind=lowir_branch_facts(body,constants);
    assert(!invalid_kind&&invalid_kind.branches.empty()&&invalid_kind.error=="branch has an invalid block destination");
}

} } // namespace cxc::gpu_compile

int main()
{
    cxc::gpu_compile::lowir_branch_facts_unit();
    return 0;
}
