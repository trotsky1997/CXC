#include "../src/gpu_compile/qualified_type_cuda.hpp"
#include <cassert>
#include <vector>

using namespace cxc::gpu_compile;

namespace {
QualifiedType type(std::uint64_t base, TypeQualifier base_q,
                   std::initializer_list<TypeQualifier> pointers,
                   ReferenceKind ref = ReferenceKind::none,
                   QualifiedTypeForm form = QualifiedTypeForm::flattened) {
    QualifiedType t;
    t.base = base;
    t.base_qualifiers = base_q;
    t.pointer_qualifiers.assign(pointers);
    t.reference = ref;
    t.form = form;
    return t;
}
}

int main() {
    std::vector<QualifiedTypeQuery> queries;
    queries.push_back({type(7, TypeQualifier::none, {TypeQualifier::none, TypeQualifier::none}),
                       type(7, TypeQualifier::const_qualified, {TypeQualifier::const_qualified, TypeQualifier::none}),
                       QualifiedQueryKind::qualification_conversion}); // unsafe T** -> const T**
    queries.push_back({type(7, TypeQualifier::none, {TypeQualifier::none, TypeQualifier::none}),
                       type(7, TypeQualifier::const_qualified, {TypeQualifier::const_qualified, TypeQualifier::const_qualified}),
                       QualifiedQueryKind::qualification_conversion}); // safe intermediate const
    queries.push_back({type(7, TypeQualifier::const_qualified, {TypeQualifier::none}, ReferenceKind::lvalue),
                       type(7, TypeQualifier::const_qualified, {TypeQualifier::none}, ReferenceKind::lvalue),
                       QualifiedQueryKind::type_equality});
    queries.push_back({type(0, TypeQualifier::none, {}), type(7, TypeQualifier::none, {}), QualifiedQueryKind::type_equality});
    queries.push_back({type(7, TypeQualifier::none, {}, ReferenceKind::none, QualifiedTypeForm::complex),
                       type(7, TypeQualifier::none, {}), QualifiedQueryKind::type_equality});
    queries.push_back({type(7, static_cast<TypeQualifier>(9), {}), type(7, TypeQualifier::none, {}), QualifiedQueryKind::type_equality});
    queries.push_back({type(7, TypeQualifier::none, {}, static_cast<ReferenceKind>(9)),
                       type(7, TypeQualifier::none, {}), QualifiedQueryKind::type_equality});
    queries.push_back({type(7, TypeQualifier::none, {}), type(7, TypeQualifier::none, {}),
                       static_cast<QualifiedQueryKind>(9)});

    auto cpu = qualified_type_queries(queries, Device::cpu);
    assert(cpu && cpu.used == Device::cpu && cpu.value.size() == queries.size());
    assert(cpu.value[0].state == QualifiedQueryState::ok && !cpu.value[0].compatible);
    assert(cpu.value[1].state == QualifiedQueryState::ok && cpu.value[1].compatible);
    assert(cpu.value[2].state == QualifiedQueryState::ok && cpu.value[2].compatible);
    assert(cpu.value[3].state == QualifiedQueryState::unknown_type);
    assert(cpu.value[4].state == QualifiedQueryState::unsupported_form);
    assert(cpu.value[5].state == QualifiedQueryState::invalid_qualifiers);
    assert(cpu.value[6].state == QualifiedQueryState::invalid_reference);
    assert(cpu.value[7].state == QualifiedQueryState::invalid_query);

    if (gpu_backend_built()) {
        auto gpu = qualified_type_queries(queries, Device::gpu);
        assert(gpu && gpu.used == Device::gpu && gpu.value.size() == cpu.value.size());
        for (std::size_t i = 0; i < cpu.value.size(); ++i) {
            assert(gpu.value[i].state == cpu.value[i].state);
            assert(gpu.value[i].compatible == cpu.value[i].compatible);
        }
    }
    auto automatic = qualified_type_queries(queries, Device::automatic);
    assert(automatic && automatic.value.size() == cpu.value.size());
}
