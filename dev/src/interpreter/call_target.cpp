// SPDX-License-Identifier: Apache-2.0
#include "call_target.hpp"
namespace cxc::interpret {
Result<CallTarget> resolve_call_target(const lowir::Program& program, Frame& frame,
    const lowir::Instruction& instruction) {
    using Ret = Result<CallTarget>;
    if (instruction.op != lowir::Opcode::Call)
        return Ret::failure(ErrorCode::malformed, "call target requested for a non-call instruction");
    const bool indirect = instruction.ops[0].kind != lowir::ValueKind::Symbol;
    lowir::SymbolId target = instruction.ops[0].index;
    if (indirect) {
        if (!(instruction.flags & lowir::IF_SIGNATURE))
            return Ret::failure(ErrorCode::unsupported, "indirect calls require an explicit native LowIR signature");
        if (!frame.globals) return Ret::failure(ErrorCode::malformed, "indirect call has no interpreter symbol table");
        auto pointer = address_operand(frame, instruction.ops[0]);
        if (!pointer) return Ret::failure(pointer.error);
        auto symbol = frame.globals->symbol(*pointer);
        if (!symbol) return Ret::failure(symbol.error);
        target = *symbol;
    }
    if (target >= program.symbols.size()) return Ret::failure(ErrorCode::missing_symbol, "call function identity is unavailable");
    const auto& symbol = program.symbols[target];
    if (!lowir::is_function_kind(symbol.kind))
        return Ret::failure(ErrorCode::type, "call target is not an interpreted function identity");
    if (symbol.detail >= program.functions.size())
        return Ret::failure(ErrorCode::malformed, "call target has no function record");
    const auto actual = program.functions[symbol.detail].signature;
    if (actual >= program.signatures.size())
        return Ret::failure(ErrorCode::malformed, "call target has no function signature");
    if (instruction.flags & lowir::IF_SIGNATURE) {
        if (instruction.immediate < 0 || static_cast<std::uint64_t>(instruction.immediate) >= program.signatures.size())
            return Ret::failure(ErrorCode::malformed, "call-site signature is outside the native program");
        const auto stated = static_cast<lowir::SignatureId>(instruction.immediate);
        if (indirect && !program.same_signature_abi(stated, actual))
            return Ret::failure(ErrorCode::type, "indirect function pointer does not match the stated call ABI");
        if (indirect && program.signatures[stated].boundary.unwind == ir_model::CUM_NO &&
            program.signatures[actual].boundary.unwind != ir_model::CUM_NO)
            return Ret::failure(ErrorCode::type, "indirect noexcept call targets a potentially throwing function");
    }
    if (instruction.type != program.signatures[actual].result)
        return Ret::failure(ErrorCode::type, "call result type differs from the resolved function ABI");
    return Ret::success({target, actual});
}
}
