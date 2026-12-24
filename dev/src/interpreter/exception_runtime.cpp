// SPDX-License-Identifier: Apache-2.0
#include "engine.hpp"
#include "exception_type_match.hpp"
#include <limits>

namespace cxc::interpret {
namespace {
using Ret = Result<RuntimeValue>;
using K = lowir::TypeKind;
std::string_view object_name(const lowir::Program& program, lowir::SymbolId id) {
    const auto& symbol = program.symbols[id];
    return program.spelling(symbol.metadata.object ? symbol.metadata.object : symbol.name);
}
bool null(Address p) { return p.allocation == lowir::kNoId && p.generation == 0 && p.offset == 0; }

}

std::optional<Ret> Engine::exception_external(lowir::SymbolId id,
    const std::vector<RuntimeValue>& args, const lowir::Signature& signature, std::size_t depth) {
    const auto& symbol = program_.symbols[id];
    const auto name = object_name(program_, id);
    const auto role = symbol.metadata.role;
    const bool allocate = role == ir_model::SR_EH_ALLOCATE_EXCEPTION || name == "__cxa_allocate_exception";
    const bool begin = role == ir_model::SR_EH_BEGIN_CATCH || name == "__cxa_begin_catch";
    const bool end = role == ir_model::SR_EH_END_CATCH || name == "__cxa_end_catch";
    const bool throwing = role == ir_model::SR_EH_THROW || name == "__cxa_throw";
    const bool rethrow = role == ir_model::SR_EH_RETHROW || name == "__cxa_rethrow";
    const bool resume = role == ir_model::SR_EH_RESUME || name == "_Unwind_Resume";
    const bool free = name == "__cxa_free_exception";
    if (role == ir_model::SR_TERMINATE || name == "_ZSt9terminatev" || name == "__cxa_call_terminate")
        return Ret::failure(ErrorCode::terminated, "interpreted std::terminate was called");
    if (!(allocate || begin || end || throwing || rethrow || resume || free)) return std::nullopt;
    const std::size_t count = throwing ? 3 : (allocate || begin || resume || free ? 1 : 0);
    const bool pointer_result = allocate || begin;
    if (signature.boundary.arity != ir_model::CAM_FIXED || signature.parameter_count != count ||
        args.size() != count || signature.first_parameter > program_.parameters.size() ||
        count > program_.parameters.size() - signature.first_parameter ||
        (pointer_result ? !signature.result.is_pointer() : !signature.result.is_void()))
        return Ret::failure(ErrorCode::type, "invalid interpreted exception ABI signature");
    for (std::size_t i = 0; i < count; ++i) {
        const auto kind = program_.parameters[signature.first_parameter + i].type.kind();
        if (allocate) {
            const auto* size = std::get_if<Scalar>(&args[i]);
            if (!size || !integer_kind(kind) || kind != size->kind)
                return Ret::failure(ErrorCode::type, "exception allocation size must be an ABI integer");
        } else if (kind != K::Ptr || !std::holds_alternative<Address>(args[i]))
            return Ret::failure(ErrorCode::type, "exception ABI argument must be an interpreter address");
    }
    const auto done = [] { return Ret::success(RuntimeValue{Scalar{}}); };
    if (allocate) {
        const auto size = std::get<Scalar>(args[0]);
        if (size.bits > memory_.byte_limit() || size.bits > std::numeric_limits<std::size_t>::max())
            return Ret::failure(ErrorCode::limit, "exception payload exceeds memory budget");
        auto result = exceptions_.allocate(static_cast<std::size_t>(size.bits));
        if (!result) return Ret::failure(result.error);
        return Ret::success(RuntimeValue{*result});
    }
    if (free) {
        auto result = exceptions_.free_unthrown(std::get<Address>(args[0]));
        return result ? done() : Ret::failure(result.error);
    }
    if (throwing) {
        if (!globals_) return Ret::failure(ErrorCode::malformed, "throw has no interpreter symbol table");
        auto type = globals_->symbol(std::get<Address>(args[1]));
        if (!type) return Ret::failure(type.error);
        const auto& info = program_.symbols[*type];
        if (!lowir::is_global_kind(info.kind) || !ir_model::is_global_role(info.metadata.role))
            return Ret::failure(ErrorCode::type, "throw type is not typed RTTI data");
        lowir::SymbolId destructor = lowir::kNoId;
        const auto dtor = std::get<Address>(args[2]);
        if (!null(dtor)) {
            auto resolved = globals_->symbol(dtor);
            if (!resolved) return Ret::failure(resolved.error);
            if (!lowir::is_function_kind(program_.symbols[*resolved].kind))
                return Ret::failure(ErrorCode::type, "exception destructor is not a function identity");
            destructor = *resolved;
        }
        auto result = exceptions_.start(std::get<Address>(args[0]), *type, destructor);
        if (!result) return Ret::failure(result.error);
        return Ret::failure(exceptions_.pending()->origin);
    }
    if (rethrow) {
        auto result = exceptions_.rethrow();
        if (!result) return Ret::failure(result.error);
        return Ret::failure(exceptions_.pending()->origin);
    }
    if (resume) {
        auto object = exceptions_.pending();
        const auto token = std::get<Address>(args[0]);
        if (!object || object->object.allocation != token.allocation ||
            object->object.generation != token.generation || object->object.offset != token.offset)
            return Ret::failure(ErrorCode::invalid_address, "unwind resume token is not the pending exception");
        return Ret::failure(object->origin);
    }
    if (begin) {
        auto object = exceptions_.begin_catch(std::get<Address>(args[0]));
        if (!object) return Ret::failure(object.error);
        if (pointer_exception_type(program_, (*object)->type)) {
            auto value = memory_.load_pointer((*object)->object);
            if (!value) return Ret::failure(value.error);
            return Ret::success(RuntimeValue{*value});
        }
        return Ret::success(RuntimeValue{(*object)->catch_object});
    }
    auto ended = exceptions_.end_catch();
    if (!ended) return Ret::failure(ended.error);
    if (!*ended) return done();
    auto object = *ended;
    Ret destroyed = done();
    if (object->destructor != lowir::kNoId)
        destroyed = call(object->destructor, {RuntimeValue{object->object}}, depth + 1);
    exceptions_.release(object);
    return destroyed;
}
} // namespace cxc::interpret
