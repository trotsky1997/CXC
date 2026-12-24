#include "gpu_compile/lowir_pointer_origins.hpp"
#include "lowir/builder.h"
#include <cstdlib>
#include <cstring>
using namespace cxc::gpu_compile;
namespace {
template<class T> void require(const T& value) { if (!static_cast<bool>(value)) std::abort(); }
lowir::NameId name(lowir::Program& p, const char* s) { return p.names.intern(s, static_cast<std::uint32_t>(std::strlen(s))); }
lowir::SymbolId function(lowir::Program& p, const char* s) {
    lowir::Signature sig{}; sig.first_parameter = static_cast<std::uint32_t>(p.parameters.size());
    sig.result = lowir::Type::scalar(lowir::TypeKind::Void);
    const auto id = p.symbol_for(name(p, s));
    p.declare_function(id, lowir::SymbolKind::FunctionDefinition, p.add_signature(sig)); return id;
}
}
int main() {
    lowir::Program p; const auto fn = function(p, "origins"); lowir::FunctionBuilder b(p, fn);
    const auto a = b.add_slot(name(p, "a"), lowir::Type::scalar(lowir::TypeKind::I32));
    const auto c = b.add_slot(name(p, "c"), lowir::Type::scalar(lowir::TypeKind::I32));
    const auto entry = b.add_block(name(p, "entry")); const auto left = b.add_block(name(p, "left"));
    const auto right = b.add_block(name(p, "right")); const auto merge = b.add_block(name(p, "merge"));
    for (auto block : {entry, left, right, merge}) b.place_block(block);
    b.set_insertion_block(entry); const auto pa = b.addr(lowir::Value::slot(a), name(p, "pa"));
    const auto pc = b.addr(lowir::Value::slot(c), name(p, "pc"));
    const auto flag = b.copy(lowir::Type::scalar(lowir::TypeKind::I1), b.integer(1), name(p, "flag"));
    b.branch(lowir::Value::temp(flag), left, right);
    b.set_insertion_block(left); b.jump(merge);
    b.set_insertion_block(right); b.jump(merge);
    b.set_insertion_block(merge);
    const auto phi = b.phi(lowir::Type::pointer(8), {{left, lowir::Value::temp(pa)}, {right, lowir::Value::temp(pc)}}, name(p, "phi"));
    const auto copied = b.copy(lowir::Type::pointer(8), lowir::Value::temp(phi), name(p, "copied"));
    const auto selected = b.select(lowir::Type::pointer(8), lowir::Value::temp(flag), lowir::Value::temp(copied), lowir::Value::temp(pa), name(p, "selected"));
    const auto indexed = b.index(lowir::Type::scalar(lowir::TypeKind::I32), lowir::Value::temp(selected), b.integer(1), name(p, "indexed"));
    b.ret(lowir::Type::scalar(lowir::TypeKind::Void), lowir::Value::none()); b.finish();
    const auto facts = analyze_lowir_pointer_origins(*p.functions[p.symbols[fn].detail].body, Device::cpu, 16);
    require(facts);
    auto row = [&](lowir::TempId id) -> const LowirPointerOriginRow& {
        for (const auto& r : facts.value.rows) if (r.temp == id) return r;
        std::abort();
    };
    require(row(phi).origins.size() == 2 && !row(phi).unknown);
    require(row(copied).origins.size() == 2 && row(selected).origins.size() == 2);
    require(row(indexed).origins.size() == 2 && !row(indexed).unknown);
}
