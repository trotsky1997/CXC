#include "gpu_compile/lowir_return_origins.hpp"

#include <cassert>
#include <utility>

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
void test_reverse_returns_and_evidence()
{
    constexpr lowir::InstId count = 70;
    lowir::FunctionBody body{};
    body.parameter_count = 0;
    body.slots.resize(2);
    body.temps.resize(count);
    body.instructions.resize(count);
    body.blocks.resize(count);
    LowirPointerOrigins origins;
    for (lowir::InstId i = 0; i < count; ++i) {
        body.temps[i].type = lowir::Type::pointer(8);
        body.temps[i].def = lowir::kNoId;
        auto& inst = body.instructions[i];
        inst.op = lowir::Opcode::Return;
        inst.ops[0] = temp_value(i);
        inst.next = lowir::kNoId;
        body.locations.push_back({i + 1, i + 100, i + 7, i + 10});
        inst.location = i + 1;
        body.blocks[i].first = i;
        body.blocks[i].last = i;
        body.layout.push_back(count - 1 - i);
        LowirPointerOriginRow row;
        row.temp = i;
        if (i == 0) {
            row.unknown = true;
            row.origins.push_back({PointerOriginKind::slot, 1});
            row.origins.push_back({PointerOriginKind::nullable, lowir::kNoId});
            for (unsigned id = count; id != 0; --id)
                row.origins.push_back({PointerOriginKind::global, id});
            row.origins.push_back({PointerOriginKind::slot, 1});
            row.origins.push_back({PointerOriginKind::global, count});
            row.origins.push_back({PointerOriginKind::nullable, lowir::kNoId});
            row.origins.push_back({PointerOriginKind::global, lowir::kNoId});
        } else {
            row.origins.push_back({PointerOriginKind::global, 1000 + i});
        }
        origins.rows.push_back(std::move(row));
    }
    body.layout.push_back(0); // Duplicate placed block must not add a return.
    const auto observations = lowir_return_pointer_origins(body, origins);
    assert(observations.size() == count);
    for (lowir::InstId i = 0; i < count; ++i) {
        const auto& r = observations[i];
        assert(r.instruction == i && r.block == i && r.value_temp == i);
        assert(r.location.file == i + 1 && r.location.line == i + 100 &&
               r.location.column == i + 7 && r.location.scope == i + 10);
        if (i != 0) {
            assert(r.evidence.size() == 1);
            assert(r.evidence[0].kind == ReturnPointerOriginKind::global_symbol);
            assert(r.evidence[0].id == 1000 + i);
            continue;
        }
        assert(r.evidence.size() == count + 3);
        assert(r.evidence[0].kind == ReturnPointerOriginKind::local_slot && r.evidence[0].id == 1);
        for (unsigned id = 1; id <= count; ++id) {
            assert(r.evidence[id].kind == ReturnPointerOriginKind::global_symbol);
            assert(r.evidence[id].id == id);
        }
        assert(r.evidence[count + 1].kind == ReturnPointerOriginKind::null_pointer);
        assert(r.evidence[count + 1].id == lowir::kNoId);
        assert(r.evidence[count + 2].kind == ReturnPointerOriginKind::unknown);
        assert(r.evidence[count + 2].id == lowir::kNoId);
    }
}

} // namespace

int main()
{
    test_return_origins();
    test_incomplete_and_nonreturn_facts();
    test_reverse_returns_and_evidence();
}
