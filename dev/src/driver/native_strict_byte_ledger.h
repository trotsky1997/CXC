// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "support/json_string.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace driver {
struct NativeByteLedger {
    struct Entry {
        std::string name,bytes;
        unsigned binding=0;
        bool operator==(const Entry&) const=default;
    };
    struct Reference {
        std::string owner,target;
        uint32_t offset,type;
        bool operator==(const Reference&) const=default;
    };
    std::vector<Entry> functions,literals;
    std::vector<Reference> references;
    bool verified=false;
    std::size_t source_functions=0;
    std::size_t source_inputs=0;
    std::size_t source_calls=0;
    std::size_t source_aggregates=0;
    std::size_t source_literals=0;
    std::size_t source_returns=0;
    std::size_t source_switches=0;
    std::size_t source_cases=0;
    std::size_t lowir_functions=0;
    std::size_t lowir_inputs=0;
    std::size_t lowir_calls=0;
    std::size_t lowir_arguments=0;
    std::size_t lowir_aggregate_calls=0;
    std::size_t lowir_record_calls=0;
    std::size_t lowir_copies=0;
    std::size_t lowir_returns=0;
    std::size_t lowir_switches=0;
    std::size_t lowir_cases=0;
    std::size_t lowir_branches=0;
    std::size_t lowir_literals=0;
    std::size_t lowir_literal_bytes=0;
    std::size_t lowir_field_reads=0;
    std::size_t lowir_field_writes=0;
    std::size_t machine_functions=0;
    std::size_t machine_calls=0;
    std::size_t machine_groups=0;
    std::size_t machine_literals=0;
    std::size_t machine_literal_bytes=0;
    bool operator==(const NativeByteLedger&) const=default;
    void write(support::JsonWriter& out) const {
        if(!source_functions)return;
        out << ",\"byteUnitPhysicalVerified\":" << (verified?"true":"false")
            << ",\"byteUnitSourceFunctions\":" << source_functions
            << ",\"byteUnitSourceInputs\":" << source_inputs
            << ",\"byteUnitSourceCalls\":" << source_calls
            << ",\"byteUnitSourceAggregates\":" << source_aggregates
            << ",\"byteUnitSourceLiterals\":" << source_literals
            << ",\"byteUnitSourceReturns\":" << source_returns
            << ",\"byteUnitSourceSwitches\":" << source_switches
            << ",\"byteUnitSourceCases\":" << source_cases
            << ",\"byteUnitLowIRFunctions\":" << lowir_functions
            << ",\"byteUnitLowIRInputs\":" << lowir_inputs
            << ",\"byteUnitLowIRCalls\":" << lowir_calls
            << ",\"byteUnitLowIRArguments\":" << lowir_arguments
            << ",\"byteUnitLowIRAggregateCalls\":" << lowir_aggregate_calls
            << ",\"byteUnitLowIRRecordCalls\":" << lowir_record_calls
            << ",\"byteUnitLowIRCopies\":" << lowir_copies
            << ",\"byteUnitLowIRReturns\":" << lowir_returns
            << ",\"byteUnitLowIRSwitches\":" << lowir_switches
            << ",\"byteUnitLowIRCases\":" << lowir_cases
            << ",\"byteUnitLowIRBranches\":" << lowir_branches
            << ",\"byteUnitLowIRLiterals\":" << lowir_literals
            << ",\"byteUnitLowIRLiteralBytes\":" << lowir_literal_bytes
            << ",\"byteUnitLowIRFieldReads\":" << lowir_field_reads
            << ",\"byteUnitLowIRFieldWrites\":" << lowir_field_writes
            << ",\"byteUnitMachineFunctions\":" << machine_functions
            << ",\"byteUnitMachineCalls\":" << machine_calls
            << ",\"byteUnitMachineGroups\":" << machine_groups
            << ",\"byteUnitMachineLiterals\":" << machine_literals
            << ",\"byteUnitMachineLiteralBytes\":" << machine_literal_bytes
            << ",\"byteUnitFunctions\":[";
        const auto entries=[&](const auto& rows,bool code) {
            bool comma=false;
            for(const auto& r:rows) {
                if(comma)out << ",";
                comma=true;
                out << "{\"name\":";support::write_json_string(out,r.name);
                if(code)out << ",\"binding\":" << r.binding;
                out << ",\"hex\":\"";
                static constexpr char hex[]="0123456789abcdef";
                for(unsigned char x:r.bytes) {
                    const char pair[]={hex[x>>4],hex[x&15],0};
                    out << pair;
                }
                out << "\"}";
            }
        };
        entries(functions,true);
        out << "],\"byteUnitLiterals\":[";
        entries(literals,false);
        out << "],\"byteUnitReferences\":[";
        bool comma=false;
        for(const auto& r:references) {
            if(comma)out << ",";
            comma=true;
            out << "{\"owner\":";support::write_json_string(out,r.owner);
            out << ",\"target\":";support::write_json_string(out,r.target);
            out << ",\"offset\":" << r.offset << ",\"type\":" << r.type << "}";
        }
        out << "]";
    }
};
}
