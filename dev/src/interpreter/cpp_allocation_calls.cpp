// SPDX-License-Identifier: Apache-2.0
#include "cpp_allocation_calls.hpp"
#include <string_view>
namespace cxc::interpret {
std::optional<Result<RuntimeValue>> cpp_allocation_call(const lowir::Program& program, lowir::SymbolId id,
    const lowir::Signature& signature, const std::vector<RuntimeValue>& args,
    HeapAllocations& heap, std::size_t pointer_bytes) {
    using Ret = Result<RuntimeValue>;
    if (id >= program.symbols.size()) return std::nullopt;
    const auto& symbol = program.symbols[id];
    const std::string_view name = program.spelling(symbol.metadata.object ? symbol.metadata.object : symbol.name);
    const bool allocate = symbol.metadata.role == ir_model::SR_ALLOCATE_MEMORY ||
        name == "cppgm_builtin_operator_new" || name == "cppgm_builtin_operator_new_array";
    const bool deallocate = symbol.metadata.role == ir_model::SR_FREE_MEMORY ||
        name == "cppgm_builtin_operator_delete" || name == "cppgm_builtin_operator_delete_array";
    if (!allocate && !deallocate) return std::nullopt;
    if (signature.boundary.arity != ir_model::CAM_FIXED || args.size() != signature.parameter_count ||
        signature.first_parameter > program.parameters.size() ||
        signature.parameter_count > program.parameters.size() - signature.first_parameter)
        return Ret::failure(ErrorCode::type, "invalid native C++ allocation call boundary");
    const auto size_argument = [&](std::size_t index) {
        if (index >= args.size()) return false;
        const auto* value = std::get_if<Scalar>(&args[index]);
        const auto kind = program.parameters[signature.first_parameter + index].type.kind();
        const std::uint64_t mask = pointer_bytes == 4 ? UINT32_MAX : UINT64_MAX;
        return value && integer_kind(kind) && value->kind == kind && integer_mask(kind) == mask;
    };
    if (allocate) {
        if (args.size() != 1)
            return Ret::failure(ErrorCode::unsupported,
                "interpreted imported new supports basic allocation; aligned/nothrow overloads require a definition");
        if (signature.result != program.pointer_type() || !size_argument(0))
            return Ret::failure(ErrorCode::type, "native new requires target size_t and pointer result");
        const auto size = std::get<Scalar>(args[0]).bits;
        auto allocation = heap.allocate(size ? size : 1);
        if (!allocation) return Ret::failure(allocation.error);
        if (allocation->allocation == lowir::kNoId)
            return Ret::failure(ErrorCode::limit, "interpreted C++ allocation exceeds the owned memory budget");
        return Ret::success(RuntimeValue{*allocation});
    }
    if (args.empty() || args.size() > 2 || !signature.result.is_void() ||
        program.parameters[signature.first_parameter].type != program.pointer_type() ||
        !std::holds_alternative<Address>(args[0]) || (args.size() == 2 && !size_argument(1)))
        return Ret::failure(ErrorCode::type, "native delete requires an owned pointer and optional target size_t");
    auto released = heap.release(std::get<Address>(args[0]));
    if (!released) return Ret::failure(released.error);
    return Ret::success(RuntimeValue{Scalar{}});
}
}
