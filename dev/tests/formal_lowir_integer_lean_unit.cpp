#include "formal/lowir_integer_lean.hpp"
#include "lowir/builder.h"

#include <cstdlib>
#include <cstring>
#include <string>

namespace {
template<class T> void require(const T& value) { if (!static_cast<bool>(value)) std::abort(); }
lowir::NameId name(lowir::Program& p, const char* s)
{ return p.names.intern(s, static_cast<std::uint32_t>(std::strlen(s))); }
lowir::SymbolId function(lowir::Program& p, const char* spelling, lowir::TypeKind parameter = lowir::TypeKind::Void)
{
    lowir::Signature sig{}; sig.first_parameter = static_cast<std::uint32_t>(p.parameters.size());
    sig.result = lowir::Type::scalar(lowir::TypeKind::I32);
    if (parameter != lowir::TypeKind::Void) {
        lowir::Parameter arg{}; arg.name = name(p, "x"); arg.type = lowir::Type::scalar(parameter);
        p.parameters.push_back(arg); sig.parameter_count = 1;
    }
    const auto id = p.symbol_for(name(p, spelling));
    p.declare_function(id, lowir::SymbolKind::FunctionDefinition, p.add_signature(sig));
    return id;
}
}

int main()
{
    {
        lowir::Program p; const auto id = function(p, "sum", lowir::TypeKind::I32);
        lowir::FunctionBuilder b(p, id); const auto entry = b.add_block(name(p, "entry"));
        b.place_block(entry); b.set_insertion_block(entry);
        const auto sum = b.binary(lowir::BinaryOp::Add, lowir::Type::scalar(lowir::TypeKind::I32),
            lowir::Value::temp(0), b.integer(7), name(p, "sum"));
        const auto product = b.binary(lowir::BinaryOp::Mul, lowir::Type::scalar(lowir::TypeKind::I32),
            lowir::Value::temp(sum), b.integer(3), name(p, "product"));
        b.ret(lowir::Type::scalar(lowir::TypeKind::I32), lowir::Value::temp(product)); b.finish();
        const auto result = cxc::formal::emit_lowir_integer_lean(p);
        require(result.complete && result.functions_seen == 1 && result.functions_emitted == 1);
        require(result.source.find("def lowir_fn_0 (t0 : BitVec 32) : BitVec 32") != std::string::npos);
        require(result.source.find("BitVec.ofNat 32 7") != std::string::npos);
        require(result.source.find("(t0 + BitVec.ofNat 32 7)") != std::string::npos);
        require(result.source.find("* BitVec.ofNat 32 3") != std::string::npos);
    }
    {
        lowir::Program p; const auto id = function(p, "unsupported");
        lowir::FunctionBuilder b(p, id); const auto entry = b.add_block(name(p, "entry"));
        b.place_block(entry); b.set_insertion_block(entry);
        b.append(lowir::make_instruction(lowir::Opcode::IndirectJump, lowir::Type::scalar(lowir::TypeKind::Void)));
        b.finish();
        const auto result = cxc::formal::emit_lowir_integer_lean(p);
        require(!result.complete && result.functions_emitted == 0 && result.diagnostics.size() == 1);
        require(result.diagnostics[0].symbol == id);
        require(result.diagnostics[0].reason.find("control flow") != std::string::npos);
    }
    {
        lowir::Program p; const auto id = function(p, "division");
        lowir::FunctionBuilder b(p, id); const auto entry = b.add_block(name(p, "entry"));
        b.place_block(entry); b.set_insertion_block(entry);
        const auto q = b.binary(lowir::BinaryOp::Div, lowir::Type::scalar(lowir::TypeKind::I32),
            b.integer(8), b.integer(2), name(p, "q"));
        b.ret(lowir::Type::scalar(lowir::TypeKind::I32), lowir::Value::temp(q)); b.finish();
        const auto result = cxc::formal::emit_lowir_integer_lean(p);
        require(!result.complete && result.functions_emitted == 0 && result.diagnostics.size() == 1);
        require(result.diagnostics[0].instruction != lowir::kNoId);
        require(result.diagnostics[0].reason.find("unsupported binary operation") != std::string::npos);
    }
}
