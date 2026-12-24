// SPDX-License-Identifier: Apache-2.0
#include "engine.hpp"
#include <new>
#include <string_view>

namespace cxc::interpret {
namespace { using Ret = Result<RuntimeValue>; using K = lowir::TypeKind; }
std::optional<Ret> Engine::lifetime_external(lowir::SymbolId id,
    const std::vector<RuntimeValue>& args, const lowir::Signature& signature) {
    const auto& symbol = program_.symbols[id];
    const std::string_view name = program_.spelling(symbol.metadata.object ? symbol.metadata.object : symbol.name);
    const bool acquire = name == "__cxa_guard_acquire";
    const bool release = name == "__cxa_guard_release";
    const bool abort = name == "__cxa_guard_abort";
    const bool at_exit = name == "atexit";
    if (!(acquire || release || abort || at_exit)) return std::nullopt;
    if (signature.boundary.arity != ir_model::CAM_FIXED || signature.parameter_count != 1 || args.size() != 1 ||
        signature.first_parameter >= program_.parameters.size() ||
        program_.parameters[signature.first_parameter].type != program_.pointer_type() ||
        !std::holds_alternative<Address>(args[0]) ||
        ((acquire || at_exit) ? signature.result.kind() != K::I32 : !signature.result.is_void()))
        return Ret::failure(ErrorCode::type, "invalid native static-lifetime runtime signature");
    const auto integer = [](std::uint64_t value) { return Ret::success(RuntimeValue{Scalar{K::I32, value}}); };
    const auto done = [] { return Ret::success(RuntimeValue{Scalar{}}); };
    const Address address = std::get<Address>(args[0]);
    if (at_exit) {
        if (!globals_) return Ret::failure(ErrorCode::malformed, "atexit has no interpreter symbol table");
        auto target = globals_->symbol(address);
        if (!target) return Ret::failure(target.error);
        const auto& function = program_.symbols[*target];
        if (!lowir::is_function_kind(function.kind) || function.detail >= program_.functions.size())
            return Ret::failure(ErrorCode::type, "atexit requires an interpreted function identity");
        const auto signature_id = program_.functions[function.detail].signature;
        if (signature_id >= program_.signatures.size())
            return Ret::failure(ErrorCode::malformed, "atexit callback has no signature");
        const auto& callback = program_.signatures[signature_id];
        if (!callback.result.is_void() || callback.parameter_count != 0 || callback.boundary.arity != ir_model::CAM_FIXED)
            return Ret::failure(ErrorCode::type, "atexit callback must have the native type void()");
        if (exit_callbacks_.size() >= limits_.memory.max_objects) return integer(UINT32_MAX);
        try { exit_callbacks_.push_back(*target); }
        catch (const std::bad_alloc&) { return integer(UINT32_MAX); }
        return integer(0);
    }
    // Use the target guard width recorded by the same frontend ABI model:
    // initialized in byte zero, acquisition-in-progress in byte one. One executor
    // thread, so no host lock or atomic operation is part of this ABI subset.
    const auto guard_bytes = target_model::cxx_abi(program_.target).guard_bytes;
    if (guard_bytes != 4 && guard_bytes != 8)
        return Ret::failure(ErrorCode::unsupported, "native local-static guard width is unavailable");
    const auto guard_kind = guard_bytes == 4 ? K::I32 : K::I64;
    auto state = memory_.load(address, guard_kind);
    if (!state) return Ret::failure(state.error);
    if (acquire) {
        if (state->bits & 1u) return integer(0);
        if (state->bits & 256u)
            return Ret::failure(ErrorCode::terminated, "recursive initialization of an interpreted local static");
        auto entered = memory_.store(address, Scalar{guard_kind, 256});
        return entered ? integer(1) : Ret::failure(entered.error);
    }
    if (!(state->bits & 256u) || (state->bits & 1u))
        return Ret::failure(ErrorCode::malformed, "guard completion requires an active local-static initialization");
    auto completed = memory_.store(address, Scalar{guard_kind, release ? 1u : 0u});
    return completed ? done() : Ret::failure(completed.error);
}

Ret Engine::finish_exit_callbacks() {
    // Pop before calling: a callback can register more callbacks, and an error
    // can never result in an already-invoked action being invoked again.
    while (!exit_callbacks_.empty()) {
        const auto target = exit_callbacks_.back(); exit_callbacks_.pop_back();
        auto returned = call(target, {}, 0);
        if (!returned) {
            auto error = std::move(returned.error);
            if (error.code == ErrorCode::thrown) {
                error.code = ErrorCode::terminated;
                error.message = "C++ exception escaped an interpreted exit callback";
            }
            return Ret::failure(std::move(error));
        }
    }
    return Ret::success(RuntimeValue{Scalar{}});
}
}
