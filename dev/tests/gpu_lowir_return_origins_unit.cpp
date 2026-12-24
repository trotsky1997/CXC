#include "gpu_compile/lowir_return_origins.hpp"

#include <cassert>

using namespace cxc::gpu_compile;

namespace {
lowir::Value temp_value(lowir::TempId id)
{
    lowir::Value value{};
    value.kind = lowir::ValueKind::Temp;
    value.index = id;
    return value;
}

lowir::FunctionBody return_fixture()
{
    lowir::FunctionBody body{};
    body.parameter_count = 2;
    for (unsigned i = 0; i < 6; ++i) {
        lowir::Temp temp{};
        temp.type = lowir::Type::pointer(8);
        temp.def = lowir::kNoId;
        body.temps.push_back(temp);
    }
    body.slots.resize(2);
    body.locations.push_back({1, 12, 4});
    for (lowir::TempId temp : {1u, 2u, 3u, 4u, 5u}) {
        lowir::Instruction inst{};
        inst.op = lowir::Opcode::Return;
        inst.ops[0] = temp_value(temp);
        inst.next = lowir::kNoId;
        inst.location = 1;
        const auto id = static_cast<lowir::InstId>(body.instructions.size());
        body.instructions.push_back(inst);
        lowir::Block block{};
        block.first = id;
        block.last = id;
        body.blocks.push_back(block);
        body.layout.push_back(id);
    }
    return body;
}

bool has_evidence(const LowirReturnPointerObservation& observation,
                  ReturnPointerOriginKind kind, std::uint32_t id = lowir::kNoId)
{
    for (const auto& evidence : observation.evidence)
        if (evidence.kind == kind && evidence.id == id) return true;
    return false;
}

void test_return_origins()
{
    const auto body = return_fixture();
    LowirPointerOrigins origins;
    origins.rows.push_back({2, false, {{PointerOriginKind::slot, 1}}});
    origins.rows.push_back({3, false, {{PointerOriginKind::global, 17}}});
    origins.rows.push_back({4, true, {{PointerOriginKind::nullable, lowir::kNoId},
                                     {PointerOriginKind::slot, 0},
                                     {PointerOriginKind::slot, 0}}});
    const auto observations = lowir_return_pointer_origins(body, origins);
    assert(observations.size() == 5);
    assert(observations[0].instruction == 0 && observations[0].block == 0);
    assert(observations[0].value_temp == 1);
    assert(observations[0].evidence.size() == 1);
    assert(has_evidence(observations[0], ReturnPointerOriginKind::parameter_temp, 1));
    assert(has_evidence(observations[1], ReturnPointerOriginKind::local_slot, 1));
    assert(has_evidence(observations[2], ReturnPointerOriginKind::global_symbol, 17));
    assert(observations[3].evidence.size() == 3);
    assert(has_evidence(observations[3], ReturnPointerOriginKind::local_slot, 0));
    assert(has_evidence(observations[3], ReturnPointerOriginKind::null_pointer));
    assert(has_evidence(observations[3], ReturnPointerOriginKind::unknown));
    assert(has_evidence(observations[4], ReturnPointerOriginKind::unknown));
    assert(observations[0].location.line == body.locations[0].line);
}

void test_incomplete_and_nonreturn_facts()
{
    auto body = return_fixture();
    body.instructions[0].op = lowir::Opcode::Load;
    body.temps[3].type = lowir::Type{};
    LowirPointerOrigins origins;
    origins.rows.push_back({2, false, {{PointerOriginKind::slot, 99}}});
    origins.rows.push_back({4, false, {}});
    const auto observations = lowir_return_pointer_origins(body, origins);
    assert(observations.size() == 3);
    assert(observations[0].instruction == 1);
    for (const auto& observation : observations)
        assert(has_evidence(observation, ReturnPointerOriginKind::unknown));
}
} // namespace

int main()
{
    test_return_origins();
    test_incomplete_and_nonreturn_facts();
}
