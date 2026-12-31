// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native_strict_string_lowir.hpp"

namespace cxc::gpu_compile {

// Only numeric lowering identities and independently checked source values
// survive. Enum values agree with the semantic source and machine plans.
enum class NativeParserPhase : uint8_t {
    Prefix=0,Deployment=1,Choice=2,Kernel=3,VendorPrefix=4,VendorLoop=5,VendorTail=6
};
enum class NativeParserOffset : uint8_t { Zero=0,Prefix=1,Vendor=2 };
struct NativeParserFunction {
    uint32_t source=UINT32_MAX;
    lowir::SymbolId symbol=lowir::kNoId;
    lowir::SignatureId signature=lowir::kNoId;
};
struct NativeParserTest {
    NativeParserPhase phase=NativeParserPhase::Prefix;
    NativeParserOffset offset=NativeParserOffset::Zero;
    // Actual parser instructions. A literal uses key + literal. An enum
    // uses ordinal + spelling and leaves key empty and literal absent.
    lowir::InstId call=lowir::kNoId,spelling=lowir::kNoId;
    lowir::SymbolId literal=lowir::kNoId;
    std::string key;
    uint32_t ordinal=UINT32_MAX,result=UINT32_MAX,prefix_length=0;
    bool exact=false,group_end=false;
};
struct NativeParserContracts {
    NativeStringContracts readers;
    NativeParserFunction spelling,matches,parse;
    lowir::InstId data_call=lowir::kNoId,size_call=lowir::kNoId;
    // Same order as the checked source table: 0..max, then default.
    std::vector<std::string> words;
    std::vector<lowir::SymbolId> spelling_literals;
    std::vector<NativeParserTest> tests;
    uint32_t vendor_start=UINT32_MAX,separator=UINT32_MAX,linux_result=UINT32_MAX;
};

struct NativeParserCall {
    lowir::InstId instruction;
    lowir::SymbolId target;
    lowir::SignatureId signature;
    uint32_t source_target,arguments,test; // test is absent on reader calls
};
enum class NativeParserAccess : uint8_t { Text,Key,Output,Literal,Computation };
struct NativeParserEvidence {
    lowir::InstId instruction;
    NativeParserAccess access;
    // Literal -> symbol, Output -> assigned ordinal, Text/Key -> guarded
    // Index instruction; Computation -> result temp. All ids are LowIR.
    uint32_t identity;
};
struct NativeParserEffects {
    std::size_t inputs=0,calls=0,arguments=0,reads=0,writes=0,branches=0,returns=0;
    std::size_t operations=0,literals=0,switches=0,cases=0;
    std::vector<NativeParserCall> edges;
    std::vector<NativeParserEvidence> evidence;
};

// Standard validation, complete semantic binding, disjoint input/output
// lifetimes, CPU solving and actual machine/ABI reconciliation are separate
// obligations. Use once per function, plus all four string projections.
LowirSlotInitPartitions lower_native_strict_parser_partitions(
    const lowir::Program&,lowir::SymbolId,const NativeParserContracts&,NativeParserEffects&);

} // namespace cxc::gpu_compile
