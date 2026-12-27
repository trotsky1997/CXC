#include "gpu_compile/lowir_return_origins.hpp"

#include <algorithm>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {
const LowirPointerOriginRow* find_origin_row(const LowirPointerOrigins& origins,
                                            lowir::TempId temp)
{
    const auto it = std::lower_bound(origins.rows.begin(), origins.rows.end(), temp,
        [](const LowirPointerOriginRow& row, lowir::TempId id) { return row.temp < id; });
    return it != origins.rows.end() && it->temp == temp ? &*it : nullptr;
}

bool evidence_before(const LowirReturnPointerEvidence& a, const LowirReturnPointerEvidence& b)
{
    if (a.kind != b.kind)
        return static_cast<std::uint8_t>(a.kind) < static_cast<std::uint8_t>(b.kind);
    return a.id < b.id;
}

bool same_evidence(const LowirReturnPointerEvidence& a, const LowirReturnPointerEvidence& b)
{
    return a.kind == b.kind && a.id == b.id;
}

void exchange_evidence(LowirReturnPointerEvidence& a, LowirReturnPointerEvidence& b)
{
    const LowirReturnPointerEvidence saved = a;
    a = b;
    b = saved;
}

void sift_evidence(std::vector<LowirReturnPointerEvidence>& rows, std::size_t root, std::size_t end)
{
    while (root < end / 2) {
        std::size_t child = root * 2 + 1;
        if (child + 1 < end && evidence_before(rows[child], rows[child + 1])) ++child;
        if (!evidence_before(rows[root], rows[child])) break;
        exchange_evidence(rows[root], rows[child]);
        root = child;
    }
}

void order_unique_evidence(std::vector<LowirReturnPointerEvidence>& rows)
{
    const std::size_t n = rows.size();
    for (std::size_t root = n / 2; root != 0;) sift_evidence(rows, --root, n);
    for (std::size_t end = n; end > 1;) {
        --end;
        exchange_evidence(rows[0], rows[end]);
        sift_evidence(rows, 0, end);
    }
    // The sorted prefix is compacted in-place. Only exact kind/id
    // duplicates are discarded, and the vector can only shrink.
    std::size_t write = 0;
    for (std::size_t read = 0; read < n; ++read) {
        if (write != 0 && same_evidence(rows[write - 1], rows[read])) continue;
        if (write != read) rows[write] = rows[read];
        ++write;
    }
    rows.resize(write);
}

void exchange_return_observation(LowirReturnPointerObservation& a,
                                 LowirReturnPointerObservation& b)
{
    LowirReturnPointerObservation saved = std::move(a);
    a = std::move(b);
    b = std::move(saved);
}

void sift_returns(std::vector<LowirReturnPointerObservation>& rows, std::size_t root,
                  std::size_t end)
{
    // root < end/2 bounds the child arithmetic and accesses.
    while (root < end / 2) {
        std::size_t child = root * 2 + 1;
        if (child + 1 < end && rows[child].instruction < rows[child + 1].instruction) ++child;
        if (rows[root].instruction >= rows[child].instruction) break;
        exchange_return_observation(rows[root], rows[child]);
        root = child;
    }
}

void order_returns(std::vector<LowirReturnPointerObservation>& rows)
{
    const std::size_t n = rows.size();
    for (std::size_t root = n / 2; root != 0;) sift_returns(rows, --root, n);
    for (std::size_t end = n; end > 1;) {
        --end;
        exchange_return_observation(rows[0], rows[end]);
        sift_returns(rows, 0, end);
    }
}

void append_origin_evidence(LowirReturnPointerObservation& observation,
                            const lowir::FunctionBody& body,
                            const LowirPointerOrigins& origins)
{
    const auto temp = observation.value_temp;
    if (temp < body.parameter_count) {
        observation.evidence.push_back({ReturnPointerOriginKind::parameter_temp, temp});
        return;
    }

    const auto* row = find_origin_row(origins, temp);
    if (!row) {
        observation.evidence.push_back({ReturnPointerOriginKind::unknown, lowir::kNoId});
        return;
    }

    for (const auto& origin : row->origins) {
        switch (origin.kind) {
        case PointerOriginKind::slot:
            if (origin.id != lowir::kNoId && origin.id < body.slots.size())
                observation.evidence.push_back({ReturnPointerOriginKind::local_slot, origin.id});
            else
                observation.evidence.push_back({ReturnPointerOriginKind::unknown, lowir::kNoId});
            break;
        case PointerOriginKind::global:
            observation.evidence.push_back(origin.id == lowir::kNoId
                ? LowirReturnPointerEvidence{ReturnPointerOriginKind::unknown, lowir::kNoId}
                : LowirReturnPointerEvidence{ReturnPointerOriginKind::global_symbol, origin.id});
            break;
        case PointerOriginKind::nullable:
            observation.evidence.push_back(origin.id == lowir::kNoId
                ? LowirReturnPointerEvidence{ReturnPointerOriginKind::null_pointer, lowir::kNoId}
                : LowirReturnPointerEvidence{ReturnPointerOriginKind::unknown, lowir::kNoId});
            break;
        default:
            observation.evidence.push_back({ReturnPointerOriginKind::unknown, lowir::kNoId});
            break;
        }
    }
    if (row->unknown || observation.evidence.empty())
        observation.evidence.push_back({ReturnPointerOriginKind::unknown, lowir::kNoId});

    order_unique_evidence(observation.evidence);
}
} // namespace

std::vector<LowirReturnPointerObservation> lowir_return_pointer_origins(
    const lowir::FunctionBody& body, const LowirPointerOrigins& origins)
{
    std::vector<LowirReturnPointerObservation> result;
    std::vector<bool> seen(body.instructions.size(), false);
    for (lowir::BlockId block_id : body.layout) {
        if (block_id >= body.blocks.size()) continue;
        const auto& block = body.blocks[block_id];
        lowir::InstId id = block.first;
        while (id != lowir::kNoId && id < body.instructions.size() && !seen[id]) {
            seen[id] = true;
            const auto& inst = body.instructions[id];
            if (inst.op == lowir::Opcode::Return) {
                const auto value = inst.ops[0];
                if (value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
                    body.temps[value.index].type.is_pointer()) {
                    LowirReturnPointerObservation observation;
                    observation.instruction = id;
                    observation.block = block_id;
                    observation.value_temp = value.index;
                    observation.location = body.location_of(inst);
                    append_origin_evidence(observation, body, origins);
                    result.push_back(std::move(observation));
                }
            }
            if (id == block.last) break;
            id = inst.next;
        }
    }
    order_returns(result);
    return result;
}

} } // namespace cxc::gpu_compile
