#include "lowir_phi_constants.hpp"

#include <map>
#include <tuple>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {
// Actual original LowIR operand projection; no callback/alternate decode.
struct PhiConstantOperand {
    enum class Kind { literal, temporary, other };
    Kind kind = Kind::other;
    std::optional<std::uint64_t> literal;
    lowir::TempId temporary = lowir::kNoId;
};
PhiConstantOperand decode_phi_constant(const lowir::Value& value,
                                       const std::vector<lowir::Literal>& literals) {
    PhiConstantOperand result;
    if(value.is(lowir::ValueKind::Temp)) {
        result.kind=PhiConstantOperand::Kind::temporary;
        result.temporary=value.index;
    } else if(value.is(lowir::ValueKind::Integer)&&value.index<literals.size()&&!literals[value.index].high) {
        result.kind=PhiConstantOperand::Kind::literal;
        result.literal=std::optional<std::uint64_t>{literals[value.index].low};
    }
    return result;
}
}

PhiConstantResult lowir_phi_constants(const CriticalEdgeResult& edges,
                                    const ConstPropResult& propagation,
                                    const std::vector<lowir::Literal>& literals) {
    PhiConstantResult result;
    if (!edges) {
        result.error = edges.diagnostic.empty() ? "Critical edge analysis failed" : edges.diagnostic;
        return result;
    }

    using Key = std::tuple<lowir::BlockId, lowir::BlockId, lowir::TempId>;
    std::map<Key, std::size_t> counts;
    for (const auto& edge : edges.edges) {
        for (const auto& transfer : edge.transfers) {
            ++counts[Key{edge.predecessor, edge.successor, transfer.destination}];
        }
    }

    const bool facts_available = static_cast<bool>(propagation) &&
                                 propagation.converged && !propagation.limit_reached;
    for (const auto& edge : edges.edges) {
        for (const auto& transfer : edge.transfers) {
            PhiConstantObservation observation;
            observation.predecessor = edge.predecessor;
            observation.successor = edge.successor;
            observation.destination = transfer.destination;
            observation.source = transfer.source;
            const auto operand = decode_phi_constant(transfer.source,literals);
            if (operand.kind == PhiConstantOperand::Kind::temporary) {
                observation.source_temporary = operand.temporary;
            }
            const auto counted = counts.find(Key{edge.predecessor, edge.successor, transfer.destination});
            if (counted == counts.end()) {
                result.error = "Missing PHI transfer count";
                result.observations.clear();
                return result;
            }
            if (counted->second > 1) {
                observation.status = PhiConstantStatus::ambiguous;
            } else if (operand.kind == PhiConstantOperand::Kind::literal && operand.literal) {
                observation.status = PhiConstantStatus::literal;
                observation.value = operand.literal;
            } else if (operand.kind == PhiConstantOperand::Kind::temporary && facts_available &&
                       operand.temporary != lowir::kNoId &&
                       static_cast<std::size_t>(operand.temporary) < propagation.temps.size()) {
                const auto& fact = propagation.temps[static_cast<std::size_t>(operand.temporary)];
                if (fact.state == ConstState::known && fact.value) {
                    observation.status = PhiConstantStatus::propagated;
                    observation.value = fact.value;
                }
            }
            result.observations.push_back(std::move(observation));
        }
    }
    return result;
}

} } // namespace cxc::gpu_compile
