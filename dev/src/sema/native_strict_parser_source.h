// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace syntax { struct Expr; }
namespace sema {
struct FunctionEntity;
struct Entity;

// A borrowed, counted text lookup. These are semantic identities in the
// current analysis, never producer-independent summaries. A proof must
// also bind each call and byte sequence to its actual lowering.
enum class NativeParserPhase : uint8_t {
    Prefix,Deployment,Choice,Kernel,VendorPrefix,VendorLoop,VendorTail
};
enum class NativeParserOffset : uint8_t { Zero,Prefix,Vendor };
struct NativeParserTest {
    const syntax::Expr *call=nullptr,*spelling=nullptr;
    const syntax::Expr* literal=nullptr;
    NativeParserPhase phase=NativeParserPhase::Prefix;
    NativeParserOffset offset=NativeParserOffset::Zero;
    std::string key;
    uint32_t ordinal=UINT32_MAX,result=UINT32_MAX,prefix_length=0;
    bool exact=false,group_end=false;
};
// Value identity across graphs. Semantic pointers never escape their unit.
struct NativeParserInterface {
    std::vector<std::string> names;
    uint32_t bytes=0,alignment=0,storage_offset=0,data_offset=0,size_offset=0,empty_offset=0;
    bool operator==(const NativeParserInterface&) const = default;
};
struct NativeParserForwardSource {
    const FunctionEntity *forward=nullptr,*target=nullptr;
    const syntax::Expr* call=nullptr;
};
struct NativeParserSource {
    const FunctionEntity *parse=nullptr,*matches=nullptr,*spelling=nullptr;
    const FunctionEntity* readers[4]{};
    const syntax::Expr* calls[4]{};
    const Entity *input=nullptr,*output=nullptr;
    std::vector<std::string> words;
    std::vector<const syntax::Expr*> word_sites;
    std::vector<NativeParserTest> tests;
    uint32_t vendor_start=UINT32_MAX,separator=UINT32_MAX,linux_result=UINT32_MAX;
    uint32_t bytes=0,alignment=0,storage_offset=UINT32_MAX;
    uint32_t data_offset=UINT32_MAX,size_offset=UINT32_MAX,empty_offset=UINT32_MAX;
};
}
