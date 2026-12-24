#include "lowir_phi_constants.hpp"

#include <map>
#include <tuple>
#include <utility>

namespace cxc { namespace gpu_compile {

PhiConstantResult lowir_phi_constants(const CriticalEdgeResult& edges,
                                    const ConstPropResult& propagation,
                                    const PhiConstantDecoder& decode) {
    PhiConstantResult result;
    if (!edges) {
        result.error = edges.diagnostic.empty() ? "Critical edge analysis failed" : edges.diagnostic;
        return result;
    }
    if (!decode) {
        result.error = "Missing LowIR operand decoder";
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
            const auto operand = decode(transfer.source);
            if (operand.kind == PhiConstantOperand::Kind::temporary) {
                observation.source_temporary = operand.temporary;
            }
            if (counts.at(Key{edge.predecessor, edge.successor, transfer.destination}) > 1) {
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
