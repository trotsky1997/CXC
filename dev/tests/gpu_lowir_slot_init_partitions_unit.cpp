#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/builder.h"

#include <cstdlib>
#include <stdexcept>
#include <vector>

using namespace cxc::gpu_compile;
namespace {

template<class T> void require(const T& value)
{
    if (!static_cast<bool>(value))
        std::abort();
}

// Build actual LowIR instructions and slot operands. The block has a loop
// and a separate return so initialization must flow across block edges.
lowir::FunctionBody make_body(std::size_t slots)
{
    using namespace lowir_model;
    lowir::FunctionBody body;
    const auto i32 = Type::scalar(TypeKind::I32);
    for (std::size_t s = 0; s < slots; ++s) {
        lowir::Slot slot{};
        slot.type = i32;
        body.slots.push_back(slot);
    }
    body.locations.push_back({17, 12, 3, 0});
    body.locations.push_back({17, 24, 8, 0});
    auto append = [&](Opcode op, Type type) {
        auto inst = lowir::make_instruction(op, type);
        const auto id = static_cast<lowir::InstId>(body.instructions.size());
        inst.next = lowir::kNoId;
        if (!body.instructions.empty())
            body.instructions.back().next = id;
        body.instructions.push_back(inst);
        return id;
    };
    // Entry stores slot 0 and slot 64. Other slots begin uninitialized.
    auto store = [&](std::uint32_t slot) {
        const auto id = append(Opcode::Store, i32);
        body.instructions[id].ops[0] = Value::slot(slot);
        body.instructions[id].ops[1] = Value::temp(0);
        body.instructions[id].location = 1;
    };
    auto load = [&](std::uint32_t slot) {
        const auto id = append(Opcode::Load, i32);
        body.instructions[id].ops[0] = Value::slot(slot);
        body.instructions[id].location = 2;
    };
    store(0);
    store(64);
    const auto jump = append(Opcode::Jump, Type::scalar(TypeKind::Void));
    body.instructions[jump].ops[0] = Value::block(1);
    const auto loop_first = static_cast<lowir::InstId>(body.instructions.size());
    load(0);
    load(63);
    load(64);
    load(static_cast<std::uint32_t>(slots - 1));
    const auto branch = append(Opcode::Branch, Type::scalar(TypeKind::Void));
    body.instructions[branch].ops[0] = Value::temp(0);
    body.instructions[branch].ops[1] = Value::block(1);
    body.instructions[branch].ops[2] = Value::block(2);
    const auto exit_first = static_cast<lowir::InstId>(body.instructions.size());
    const auto ret = append(Opcode::Return, i32);
    body.instructions[ret].ops[0] = Value::temp(0);
    lowir::Block entry{};
    entry.first = 0;
    entry.last = jump;
    lowir::Block loop{};
    loop.first = loop_first;
    loop.last = branch;
    lowir::Block exit{};
    exit.first = exit_first;
    exit.last = ret;
    body.blocks = {entry, loop, exit};
    body.layout = {0, 1, 2};
    return body;
}

// Independent reference fixed-point solver for these small test graphs.
// Keep the results in the same form consumed by the aggregation API.
StrictFactsResult reference_result(const LowirInitFacts& graph)
{
    StrictFactsResult result;
    result.in_facts.resize(graph.nodes.size());
    result.out_facts.resize(graph.nodes.size());
    bool changed;
    do {
        changed = false;
        ++result.rounds;
        require(result.rounds < 100);
        for (std::size_t n = 0; n < graph.nodes.size(); ++n) {
            const auto& node = graph.nodes[n];
            std::uint64_t in = 0;
            for (auto pred : node.predecessors) {
                require(pred < graph.nodes.size());
                in |= result.out_facts[pred];
            }
            const auto after = (in & ~node.kill) | node.generate;
            changed = changed || in != result.in_facts[n] || after != result.out_facts[n];
            result.in_facts[n] = in;
            result.out_facts[n] = after;
        }
    } while (changed);
    for (std::size_t n = 0; n < graph.nodes.size(); ++n) {
        const auto mask = result.in_facts[n] & graph.nodes[n].use_mask;
        for (std::uint32_t bit = 0; bit < 64; ++bit) {
            if ((mask & (std::uint64_t(1) << bit)) != 0) {
                StrictDiagnostic diagnostic;
                diagnostic.node_index = static_cast<std::uint32_t>(n);
                diagnostic.fact_id = bit;
                result.diagnostics.push_back(diagnostic);
            }
        }
    }
    return result;
}
}

int main()
{
    {
        auto body = make_body(130);
        const auto graphs = lower_slot_init_partitions(body);
        require(graphs.supported());
        require(graphs.partitions.size() == 3);
        require(graphs.partitions[0].fact_to_slot.size() == 64);
        require(graphs.partitions[1].fact_to_slot.size() == 64);
        require(graphs.partitions[2].fact_to_slot.size() == 2);
        require(graphs.partitions[1].fact_to_slot[0] == 64);
        require(graphs.partitions[2].fact_to_slot[1] == 129);
        std::vector<StrictFactsResult> results;
        for (const auto& g : graphs.partitions) {
            require(g.nodes.size() == body.instructions.size() + 1);
            require(g.node_to_inst[0] == UINT32_MAX);
            for (std::size_t n = 1; n < g.nodes.size(); ++n) {
                require(g.node_to_inst[n] == n - 1);
                require(g.nodes[n].predecessors == graphs.partitions[0].nodes[n].predecessors);
            }
            results.push_back(reference_result(g));
        }
        require(graphs.partitions[0].nodes[1].kill == 1);
        require(graphs.partitions[1].nodes[2].kill == 1);
        require(graphs.partitions[0].nodes[4].use_mask == 1);
        require(graphs.partitions[0].nodes[5].use_mask == (std::uint64_t(1) << 63));
        require(graphs.partitions[1].nodes[6].use_mask == 1);
        require(graphs.partitions[2].nodes[7].use_mask == 2);
        const auto diagnostics = slot_init_partition_diagnostics(graphs, results);
        require(diagnostics.size() == 2);
        require(diagnostics[0].slot == 63 && diagnostics[0].instruction == 4);
        require(diagnostics[1].slot == 129 && diagnostics[1].instruction == 6);
        require(diagnostics[0].location.line == 24 && diagnostics[0].location.column == 8);
        require(diagnostics[1].location.line == 24);
        bool rejected = false;
        try { slot_init_partition_diagnostics(graphs, {}); }
        catch (const std::invalid_argument&) { rejected = true; }
        require(rejected);
    }
    {
        auto body = make_body(65);
        const auto graphs = lower_slot_init_partitions(body);
        require(graphs.supported() && graphs.partitions.size() == 2);
        std::vector<StrictFactsResult> results;
        for (const auto& g : graphs.partitions)
            results.push_back(reference_result(g));
        const auto diagnostics = slot_init_partition_diagnostics(graphs, results);
        require(diagnostics.size() == 1 && diagnostics[0].slot == 63);
    }
    {
        auto body = make_body(65);
        body.instructions[3].ops[0] = lowir_model::Value::temp(0);
        const auto graphs = lower_slot_init_partitions(body);
        require(!graphs.supported() && graphs.partitions.empty());
        require(graphs.unsupported_inst == 3);
        require(graphs.unsupported == "indirect or unsupported memory access");
    }
    {
        auto body = make_body(65);
        body.instructions[3].ops[1] = lowir_model::Value::slot(64);
        const auto graphs = lower_slot_init_partitions(body);
        require(!graphs.supported() && graphs.partitions.empty());
        require(graphs.unsupported_inst == 3);
        require(graphs.unsupported == "multiple slot operands");
    }
    {
        auto body = make_body(65);
        body.instructions[3].location = 3;
        const auto graphs = lower_slot_init_partitions(body);
        require(!graphs.supported() && graphs.unsupported_inst == 3);
        require(graphs.unsupported == "invalid debug location");
    }
    {
        auto body = make_body(lowir_slot_init_bits_per_partition * lowir_slot_init_max_partitions + 1);
        const auto graphs = lower_slot_init_partitions(body);
        require(!graphs.supported() && graphs.partitions.empty());
        require(graphs.unsupported == "scalar slot partition limit exceeded");
    }
}
