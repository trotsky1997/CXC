#include "gpu_compile/native_strict_local_policy.hpp"

namespace cxc { namespace gpu_compile {
namespace {

bool available(const FactStage& stage) {
    return (stage.state == FactState::computed || stage.state == FactState::empty)
        && stage.completed;
}

void unsupported(NativeStrictLocalResult& result, const std::string& area,
                 const std::string& reason) {
    result.unsupported.push_back({area, reason});
}

void diagnostic(NativeStrictLocalResult& result, const LowirFunctionFacts& fn,
                const char* code, lowir::InstId instruction,
                const lowir::DebugLocation& location, const std::string& source_file,
                const char* reason) {
    NativeStrictLocalDiagnostic d;
    d.code = code;
    d.function_name = fn.name;
    d.source_file = source_file.empty() ? fn.source_file : source_file;
    d.location = location;
    d.instruction = instruction;
    d.reason = reason;
    result.diagnostics.push_back(d);
}

} // namespace

NativeStrictLocalResult evaluate_native_strict_local(const LowirFacts& facts) {
    NativeStrictLocalResult result;
    unsupported(result, "native_strict", "This local policy does not establish full native Strict safety.");
    unsupported(result, "initialization", "The supplied interface does not expose the classification or source fields of LowirInitDiagnostic; initialization findings cannot be classified as proven here.");
    unsupported(result, "memory_access_bounds", "Index ranges classify pointer formation. They do not establish the bounds of subsequent loads or stores.");
    unsupported(result, "alias_and_unknown", "May-alias, nullable and unknown observations do not establish a violation.");

    if (!facts.ok || !facts.complete) {
        unsupported(result, "analysis", "The overall facts analysis is incomplete or failed.");
    }
    for (const auto& fn : facts.functions) {
        const std::string prefix = fn.name + ": ";
        if (available(fn.pointer_origin_stage)) {
            for (const auto& access : fn.pointer_dereferences) {
                if (access.kind != PointerDereferenceKind::explicit_null ||
                    access.instruction == lowir::kNoId) continue;
                diagnostic(result, fn, "CXN1001", access.instruction, access.location,
                           access.source_file, "Memory access has explicit null pointer provenance.");
            }
        } else {
            unsupported(result, "pointer_nullness", prefix + "Pointer origin analysis is unavailable.");
        }
        if (available(fn.index_range_stage)) {
            for (const auto& index : fn.index_ranges) {
                if (index.status != IndexRangeStatus::outside ||
                    index.instruction == lowir::kNoId || index.slot == lowir::kNoId) continue;
                diagnostic(result, fn, "CXN1002", index.instruction, index.location,
                           index.source_file, "Local pointer formation is outside the slot and its permitted one-past position.");
            }
        } else {
            unsupported(result, "local_pointer_bounds", prefix + "Index range analysis is unavailable.");
        }
    }
    return result;
}

} } // namespace cxc::gpu_compile
