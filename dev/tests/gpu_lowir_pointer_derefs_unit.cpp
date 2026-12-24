#include "gpu_compile/lowir_pointer_derefs.hpp"
#include "lowir/builder.h"

#include <cstdlib>
#include <cstring>

using namespace cxc::gpu_compile;
namespace {
template<class T> void require(const T& value) { if (!static_cast<bool>(value)) std::abort(); }
lowir::NameId name(lowir::Program& p, const char* s) {
    return p.names.intern(s, static_cast<std::uint32_t>(std::strlen(s)));
}
lowir::SymbolId function(lowir::Program& p, const char* s) {
    lowir::Signature sig{};
    sig.first_parameter = static_cast<std::uint32_t>(p.parameters.size());
    sig.result = lowir::Type::scalar(lowir::TypeKind::Void);
    const auto id = p.symbol_for(name(p, s));
    p.declare_function(id, lowir::SymbolKind::FunctionDefinition, p.add_signature(sig));
    return id;
}
}

int main() {
    lowir::Program p;
    const auto fn = function(p, "pointer_derefs");
    lowir::FunctionBuilder b(p, fn);
    const auto slot = b.add_slot(name(p, "object"), lowir::Type::scalar(lowir::TypeKind::I32));
    const auto entry = b.add_block(name(p, "entry"));
    b.place_block(entry);
    b.set_insertion_block(entry);
    const auto address = b.addr(lowir::Value::slot(slot), name(p, "address"));
    const auto null_address = b.copy(lowir::Type::pointer(8), b.integer(0), name(p, "null_address"));
    const auto value = b.load(lowir::Type::scalar(lowir::TypeKind::I32), lowir::Value::temp(null_address), name(p, "loaded"));
    b.store(lowir::Type::scalar(lowir::TypeKind::I32), lowir::Value::temp(value), lowir::Value::temp(address));
    b.ret(lowir::Type::scalar(lowir::TypeKind::Void), lowir::Value::none());
    b.finish();

    const auto& body = *p.functions[p.symbols[fn].detail].body;
    const auto origins = analyze_lowir_pointer_origins(body, Device::cpu, 16);
    require(origins);
    const auto observations = lowir_pointer_dereferences(body, origins.value);
    require(observations.size() == 1);
    require(observations[0].access == PointerAccessKind::load);
    require(observations[0].kind == PointerDereferenceKind::explicit_null);
    require(observations[0].address_temp == null_address);
    require(observations[0].location.line == 0);
}
