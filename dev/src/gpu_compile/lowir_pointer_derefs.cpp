#include "gpu_compile/lowir_pointer_derefs.hpp"

#include <algorithm>
#include <map>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {
const LowirPointerOriginRow* find_row(const LowirPointerOrigins& origins, lowir::TempId temp)
{
    const auto it = std::lower_bound(origins.rows.begin(), origins.rows.end(), temp,
        [](const LowirPointerOriginRow& row, lowir::TempId id) { return row.temp < id; });
    return it != origins.rows.end() && it->temp == temp ? &*it : nullptr;
}

bool pointer_temp(const lowir::FunctionBody& body, lowir::Value value)
{
    return value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
        body.temps[value.index].type.is_pointer();
}

bool has_null_origin(const LowirPointerOriginRow& row)
{
    for (const auto& origin : row.origins)
        if (origin.kind == PointerOriginKind::nullable && origin.id == lowir::kNoId)
            return true;
    return false;
}

bool dereference_before(const LowirPointerDereference& a, const LowirPointerDereference& b)
{
    if (a.instruction != b.instruction) return a.instruction < b.instruction;
    if (a.address_temp != b.address_temp) return a.address_temp < b.address_temp;
    if (a.access != b.access)
        return static_cast<std::uint8_t>(a.access) < static_cast<std::uint8_t>(b.access);
    return static_cast<std::uint8_t>(a.kind) < static_cast<std::uint8_t>(b.kind);
}

void exchange_dereference(LowirPointerDereference& a, LowirPointerDereference& b)
{
    LowirPointerDereference saved=std::move(a);
    a=std::move(b);b=std::move(saved);
}

void sift_dereferences(std::vector<LowirPointerDereference>& rows, std::size_t root, std::size_t end)
{
    // root<end/2 bounds child arithmetic and accesses. Move whole owners.
    while (root < end / 2) {
        std::size_t child = root * 2 + 1;
        if (child + 1 < end && dereference_before(rows[child], rows[child + 1])) ++child;
        if (!dereference_before(rows[root], rows[child])) break;
        exchange_dereference(rows[root], rows[child]);
        root = child;
    }
}

void order_dereferences(std::vector<LowirPointerDereference>& rows)
{
    const std::size_t n = rows.size();
    for (std::size_t root = n / 2; root != 0;) sift_dereferences(rows, --root, n);
    for (std::size_t end = n; end > 1;) {
        --end;
        exchange_dereference(rows[0], rows[end]);
        sift_dereferences(rows, 0, end);
    }
}
} // namespace

std::vector<LowirPointerDereference> lowir_pointer_dereferences(
    const lowir::FunctionBody& body, const LowirPointerOrigins& origins)
{
    std::vector<LowirPointerDereference> result;
    std::vector<bool> seen(body.instructions.size(), false);
    for (lowir::BlockId block_id : body.layout) {
        if (block_id >= body.blocks.size()) continue;
        const auto& block = body.blocks[block_id];
        lowir::InstId id = block.first;
        while (id != lowir::kNoId && id < body.instructions.size() && !seen[id]) {
            seen[id] = true;
            const auto& inst = body.instructions[id];
            int address_operand = -1;
            PointerAccessKind access = PointerAccessKind::load;
            if (inst.op == lowir::Opcode::Load) {
                address_operand = 0;
            } else if (inst.op == lowir::Opcode::Store) {
                // LowIR store's documented address is operand 1; operand 0 is
                // the value being written.
                address_operand = 1;
                access = PointerAccessKind::store;
            }
            if (address_operand >= 0 && pointer_temp(body, inst.ops[address_operand])) {
                const auto temp = inst.ops[address_operand].index;
                const auto* row = find_row(origins, temp);
                if (row && has_null_origin(*row)) {
                    const bool exclusive_null = !row->unknown && row->origins.size() == 1;
                    result.push_back({id, temp, body.location_of(inst), access,
                        exclusive_null ? PointerDereferenceKind::explicit_null : PointerDereferenceKind::nullable});
                }
            }
            if (id == block.last) break;
            id = inst.next;
        }
    }
    order_dereferences(result);
    return result;
}

} } // namespace cxc::gpu_compile
