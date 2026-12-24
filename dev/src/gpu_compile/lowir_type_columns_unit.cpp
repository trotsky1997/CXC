#include "lowir_type_columns.hpp"

#include <cassert>
#include <cstdint>

namespace cxc::gpu_compile::unit {

// Small fixture built from the production LowIR model, rather than a parallel
// test-only type vocabulary.
void lowir_type_columns_fixture()
{
    lowir::Program program;
    lowir::FunctionBody body;
    body.parameter_count = 1;
    body.temps.push_back({0, lowir::Type::scalar(lowir::TypeKind::I64), lowir::kNoId,
                          lowir::TempKind::Plain});
    body.temps.push_back({0, lowir::Type::scalar(lowir::TypeKind::U32), 7,
                          lowir::TempKind::Plain});
    body.slots.push_back({0, lowir::Type::scalar(lowir::TypeKind::I16), lowir::SlotKind::Plain});
    (void)program;

    LowIrTypeColumns columns;
    columns.append({body.temps[0].type.kind, 8, 8, 0, LowIrValueSource::parameter, 0, lowir::kNoId});
    columns.append({body.temps[1].type.kind, 4, 4, 0, LowIrValueSource::temporary, 1, 7});
    columns.append({body.slots[0].type.kind, 2, 2, 0, LowIrValueSource::slot, 0, lowir::kNoId});

    const auto i64 = query_lowir_integer_type(columns.kinds()[0]);
    assert(i64.supported && i64.value.bits == 64);
    assert(query_lowir_integer_type(columns.kinds()[1]).value.sign == LowIrIntegerSign::unsigned_integer);
    assert(columns.size() == 3 && columns.definitions()[1] == 7);
}

} // namespace cxc::gpu_compile::unit
