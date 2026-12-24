#pragma once
#include "lowir_pointer_origins.hpp"
namespace cxc::gpu_compile {
enum class CopyOverlap : std::uint8_t { unknown, disjoint, identical };
struct LowirMemoryCopyFact {
    lowir::InstId instruction=lowir::kNoId;
    lowir::Value source=lowir::Value::none(),destination=lowir::Value::none();
    std::uint64_t bytes=0;
    bool zero_init=false,extent_known=false;
    CopyOverlap overlap=CopyOverlap::unknown;
};
std::vector<LowirMemoryCopyFact> lowir_memory_copy_facts(const lowir::FunctionBody&,const LowirPointerOrigins&);
}
