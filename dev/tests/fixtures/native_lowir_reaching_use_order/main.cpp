// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_reaching_defs.hpp"
#include <cx/native_output_api.hpp>
using namespace cxc::gpu_compile;

int main() {
    std::vector<ReachingDefinitionUse> empty;
    detail::order_reaching_definition_uses(empty);
    if(!empty.empty())return 1;
    empty.push_back(ReachingDefinitionUse{7,9,{}});
    empty[0].definitions.push_back(42);
    const auto* singleton=empty[0].definitions.data();
    detail::order_reaching_definition_uses(empty);
    if(empty.size()!=1||empty[0].slot!=7||empty[0].instruction!=9||
       empty[0].definitions.size()!=1||empty[0].definitions[0]!=42||empty[0].definitions.data()!=singleton)return 2;

    constexpr std::size_t count=132;
    std::vector<ReachingDefinitionUse> rows;rows.reserve(count);
    const std::uint32_t* owners[count]{};
    // Reverse input including equal instruction/different slot groups,
    // every definition payload independently allocated by its actual owner.
    for(std::size_t remaining=count;remaining!=0;) {
        const auto i=static_cast<std::uint32_t>(--remaining);
        ReachingDefinitionUse row{i%3,i/3,{}};
        row.definitions.push_back(i);
        row.definitions.push_back(i+1000);
        row.definitions.push_back(lowir::kNoId);
        rows.push_back(std::move(row));
        owners[i]=rows.back().definitions.data();
        if(!owners[i])return 3;
    }
    const auto* row_storage=rows.data();
    auto& out=cx::native::standard_output();
    if(!cx::native::output_write(out,"sort-begin\n",11)||!cx::native::output_flush(out))return 4;
    detail::order_reaching_definition_uses(rows);
    if(!cx::native::output_write(out,"sort-end\n",9)||!cx::native::output_flush(out))return 5;
    if(rows.size()!=count||rows.data()!=row_storage)return 6;
    for(std::size_t i=0;i<count;++i) {
        const auto& row=rows[i];
        if(row.instruction!=i/3||row.slot!=i%3||row.definitions.data()!=owners[i]||
           row.definitions.size()!=3||row.definitions[0]!=i||row.definitions[1]!=i+1000||
           row.definitions[2]!=lowir::kNoId)return 7;
    }
    return 42;
}
