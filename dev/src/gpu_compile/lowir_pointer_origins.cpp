#include "gpu_compile/lowir_pointer_origins.hpp"

#include <algorithm>
#include <map>
#include <string>

namespace cxc { namespace gpu_compile {
namespace {
using OriginKey = std::pair<PointerOriginKind, std::uint32_t>;
struct OriginKeyLess {
    bool operator()(const OriginKey& a, const OriginKey& b) const noexcept {
        const auto ak=static_cast<std::uint8_t>(a.first);
        const auto bk=static_cast<std::uint8_t>(b.first);
        return ak<bk || (ak==bk && a.second<b.second);
    }
};

bool pointer_temp(const lowir::FunctionBody& body, lowir::Value value) {
    return value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
        body.temps[value.index].type.is_pointer();
}

void add_operand(std::vector<lowir::TempId>& deps, const lowir::FunctionBody& body, lowir::Value value) {
    if (pointer_temp(body, value)) deps.push_back(value.index);
}

} // namespace

Outcome<LowirPointerOrigins> analyze_lowir_pointer_origins(
    const lowir::FunctionBody& body, Device device, std::uint32_t max_rounds) {
    Outcome<LowirPointerOrigins> out;
    out.used = device == Device::automatic ? Device::cpu : device;
    out.value.used = out.used;
    const std::size_t count = body.temps.size();
    if (body.parameter_count > count) {
        out.error = "LowIR parameter count exceeds temporary table";
        return out;
    }

    std::vector<std::vector<lowir::TempId>> deps(count);
    std::vector<std::vector<OriginKey>> seeds(count);
    std::vector<bool> unknown(count, false);
    for (lowir::TempId t = 0; t < body.parameter_count; ++t)
        if (body.temps[t].type.is_pointer()) unknown[t] = true;

    std::vector<bool> seen(body.instructions.size(), false);
    for (lowir::BlockId b : body.layout) {
        if (b >= body.blocks.size()) { out.error = "LowIR layout contains an invalid block id"; return out; }
        const auto& block = body.blocks[b];
        if (block.first == lowir::kNoId && block.last != lowir::kNoId) {
            out.error = "LowIR block instruction chain is invalid"; return out;
        }
        lowir::InstId id = block.first;
        while (id != lowir::kNoId) {
            if (id >= body.instructions.size() || seen[id]) {
                out.error = "LowIR block instruction chain is invalid"; return out;
            }
            seen[id] = true;
            const auto& inst = body.instructions[id];
            if (inst.result != lowir::kNoId) {
                if (inst.result >= count) { out.error = "LowIR result id is invalid"; return out; }
                const auto result = inst.result;
                if (body.temps[result].type.is_pointer()) {
                    auto dep = [&](lowir::Value v) { add_operand(deps[result], body, v); };
                    switch (inst.op) {
                    case lowir::Opcode::Addr:
                        if (inst.ops[0].is(lowir::ValueKind::Slot))
                            seeds[result].push_back(OriginKey{PointerOriginKind::slot, inst.ops[0].index});
                        else if (inst.ops[0].is(lowir::ValueKind::Symbol))
                            seeds[result].push_back(OriginKey{PointerOriginKind::global, inst.ops[0].index});
                        else unknown[result] = true;
                        break;
                    case lowir::Opcode::Copy:
                        if (inst.type.is_pointer()) dep(inst.ops[0]); else unknown[result] = true;
                        break;
                    case lowir::Opcode::Index:
                        dep(inst.ops[0]);
                        if (!pointer_temp(body, inst.ops[0])) unknown[result] = true;
                        break;
                    case lowir::Opcode::Phi:
                        if (inst.extra_first > body.operands.size() ||
                            inst.extra_count > body.operands.size() - inst.extra_first) {
                            out.error = "LowIR phi operand range is invalid"; return out;
                        }
                        for (std::uint32_t i = 1; i < inst.extra_count; i += 2) {
                            const auto v = body.operands[inst.extra_first + i];
                            if (pointer_temp(body, v)) dep(v); else unknown[result] = true;
                        }
                        break;
                    case lowir::Opcode::Select:
                        for (unsigned i = 1; i != 3; ++i) {
                            if (pointer_temp(body, inst.ops[i])) dep(inst.ops[i]);
                            else unknown[result] = true;
                        }
                        break;
                    case lowir::Opcode::Const:
                        if (inst.ops[0].is_literal() && inst.ops[0].kind == lowir::ValueKind::Integer &&
                            inst.ops[0].index < body.literals.size() &&
                            body.literals[inst.ops[0].index].low == 0 && body.literals[inst.ops[0].index].high == 0)
                            seeds[result].push_back(OriginKey{PointerOriginKind::nullable, lowir::kNoId});
                        else unknown[result] = true;
                        break;
                    default:
                        // Loads, conversions, calls, and all other producers do not
                        // reveal provenance; pointer operands are not guessed through.
                        unknown[result] = true;
                        break;
                    }
                }
            }
            if (id == block.last) break;
            if (inst.next == lowir::kNoId) { out.error = "LowIR block chain ends before its last instruction"; return out; }
            id = inst.next;
        }
    }

    std::map<OriginKey, std::uint32_t, OriginKeyLess> origin_ids;
    for (const auto& row : seeds) for (const auto& key : row) origin_ids.emplace(key, 0);
    std::uint32_t next_id = 0;
    for (auto& entry : origin_ids) entry.second = next_id++;
    const std::uint32_t slices = (next_id + 62) / 63;
    if (count && slices > static_cast<std::uint32_t>(UINT32_MAX / count)) {
        out.error = "LowIR pointer origin graph exceeds 32-bit node range";
        return out;
    }
    FlowGraph graph;
    const std::uint32_t nodes = static_cast<std::uint32_t>(count * slices);
    graph.generate.assign(nodes, 0); graph.kill.assign(nodes, 0);
    graph.predecessor_offsets.push_back(0);
    for (std::uint32_t t = 0; t < count; ++t) {
        for (std::uint32_t s = 0; s < slices; ++s) {
            const std::uint32_t node = t * slices + s;
            if (body.temps[t].type.is_pointer()) {
                if (unknown[t]) graph.generate[node] |= (std::uint64_t(1) << 63);
                for (const auto& key : seeds[t]) {
                    const auto bit = origin_ids[key];
                    if (bit / 63 == s) graph.generate[node] |= std::uint64_t(1) << (bit % 63);
                }
                for (lowir::TempId d : deps[t]) graph.predecessors.push_back(d * slices + s);
            }
            graph.predecessor_offsets.push_back(static_cast<std::uint32_t>(graph.predecessors.size()));
        }
    }
    auto solved = solve_flow(graph, device, max_rounds);
    if (!solved) { out.error = solved.error; return out; }
    out.used = solved.used; out.value.used = solved.used; out.value.rounds = solved.value.rounds;
    for (lowir::TempId t = 0; t < count; ++t) {
        if (!body.temps[t].type.is_pointer()) continue;
        LowirPointerOriginRow row; row.temp = t;
        for (std::uint32_t s = 0; s < slices; ++s) {
            const auto bits = solved.value.values[t * slices + s];
            row.unknown = row.unknown || ((bits >> 63) != 0);
            for (unsigned bit = 0; bit < 63; ++bit) if (bits & (std::uint64_t(1) << bit)) {
                const std::uint32_t ordinal = s * 63 + bit;
                for (const auto& entry : origin_ids) if (entry.second == ordinal)
                    row.origins.push_back(PointerOrigin{entry.first.first, entry.first.second});
            }
        }
        out.value.rows.push_back(std::move(row));
    }
    return out;
}

} } // namespace cxc::gpu_compile
