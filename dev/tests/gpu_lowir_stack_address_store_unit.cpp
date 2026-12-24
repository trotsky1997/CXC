#include "gpu_compile/lowir_stack_address_store.hpp"

#include <cassert>

namespace {
using namespace cxc::gpu_compile;

lowir::Value temp(lowir::TempId id)
{
    return lowir::Value::temp(id);
}

lowir::FunctionBody make_body()
{
    lowir::FunctionBody body;
    body.temps.resize(4);
    for (auto& t : body.temps) t.type = body.pointer_type();
    body.slots.resize(2);
    body.instructions.resize(3);
    body.blocks.resize(1);
    body.layout = {0};
    body.blocks[0].first = 0;
    body.blocks[0].last = 2;
    for (lowir::InstId i = 0; i < 3; ++i) {
        auto& inst = body.instructions[i];
        inst.op = lowir::Opcode::Store;
        inst.next = i == 2 ? lowir::kNoId : i + 1;
        inst.location = 0;
        inst.ops[0] = temp(0);
        inst.ops[1] = temp(i + 1);
    }
    return body;
}

void global_and_unknown_destinations()
{
    auto body = make_body();
    LowirPointerOrigins origins;
    origins.rows = {
        {0, false, {{PointerOriginKind::slot, 1}}},
        {1, false, {{PointerOriginKind::global, 42}}},
        {2, true, {{PointerOriginKind::global, 73}, {PointerOriginKind::slot, 0}}},
        {3, false, {{PointerOriginKind::slot, 0}}}
    };
    const auto rows = lowir_stack_address_stores(body, origins);
    assert(rows.size() == 3);
    assert(rows[0].instruction == 0 && rows[0].value_temp == 0);
    assert(rows[0].slot == 1 && rows[0].address_temp == 1);
    assert(rows[0].destination == StackAddressStoreDestination::global && rows[0].symbol == 42);
    assert(rows[0].definite_slot_origin);
    assert(rows[1].instruction == 1 && rows[1].address_temp == 2);
    assert(rows[1].destination == StackAddressStoreDestination::global && rows[1].symbol == 73);
    assert(rows[2].instruction == 1 && rows[2].address_temp == 2);
    assert(rows[2].destination == StackAddressStoreDestination::unknown && rows[2].symbol == lowir::kNoId);
    assert(rows[0].location.file == 0);
}

void mixed_and_missing_origins()
{
    auto body = make_body();
    LowirPointerOrigins origins;
    origins.rows = {
        {0, true, {{PointerOriginKind::slot, 0}, {PointerOriginKind::slot, 1},
                   {PointerOriginKind::nullable, lowir::kNoId}}},
        {1, false, {{PointerOriginKind::nullable, lowir::kNoId}}},
        {3, false, {{PointerOriginKind::slot, 1}}}
    };
    const auto rows = lowir_stack_address_stores(body, origins);
    assert(rows.size() == 2);
    assert(rows[0].instruction == 1 && rows[0].slot == 0);
    assert(rows[1].instruction == 1 && rows[1].slot == 1);
    for (const auto& row : rows) {
        assert(!row.definite_slot_origin);
        assert(row.destination == StackAddressStoreDestination::unknown);
        assert(row.address_temp == 2);
    }
}

void only_stored_pointer_values()
{
    auto body = make_body();
    body.instructions[0].op = lowir::Opcode::Load;
    body.temps[0].type = lowir::Type::pointer(body.pointer_bytes);
    body.instructions[1].ops[0] = temp(2);
    LowirPointerOrigins origins;
    origins.rows = {
        {0, false, {{PointerOriginKind::global, 5}}},
        {1, false, {{PointerOriginKind::slot, 0}}},
        {2, true, {}},
        {3, false, {{PointerOriginKind::global, 7}}}
    };
    assert(lowir_stack_address_stores(body, origins).empty());
    origins.rows[0].origins = {{PointerOriginKind::slot, 1}};
    const auto rows = lowir_stack_address_stores(body, origins);
    assert(rows.size() == 1 && rows[0].instruction == 2 && rows[0].symbol == 7);
    body.temps[0].type = lowir::Type{};
    assert(lowir_stack_address_stores(body, origins).empty());
}
} // namespace

int main()
{
    global_and_unknown_destinations();
    mixed_and_missing_origins();
    only_stored_pointer_values();
}
