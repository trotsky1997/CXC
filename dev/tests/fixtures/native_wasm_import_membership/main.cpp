// SPDX-License-Identifier: Apache-2.0
#include "backend/options.h"
#include "driver/wasm_link_options.h"
#include "support/tool_errors.h"
#include <string>
#include <vector>
#include <utility>
#include <cx/native_output.hpp>
int main() {
    backend::WasmLinkOptions dormant;
    if(dormant.requested()||!dormant.imports.empty())return 1;
    dormant.compact_relocations=true;
    if(dormant.requested())return 2; // preserve existing options predicate
    dormant.compact_relocations=false;

    backend::WasmLinkOptions parsed;
    const std::vector<std::string> arguments{
        "--import-function","zeta","--import-function=alpha",
        "--import-function=alpha","--import-function","beta",
        "--export-table","--export-ctors","unrelated"};
    unsigned parsed_count=0,other_count=0;
    for(std::size_t i=0;i<arguments.size();++i) {
        if(driver::parse_wasm_link_option(arguments,i,parsed))++parsed_count;
        else ++other_count;
    }
    const std::string alpha("alpha"),beta("beta"),zeta("zeta"),unknown("unknown");
    if(parsed_count!=6||other_count!=1||!parsed.requested()||!parsed.export_table||
       !parsed.export_constructors||parsed.imports.size()!=3)return 3;
    if(parsed.imports.count(alpha)!=1||parsed.imports.count(beta)!=1||
       parsed.imports.count(zeta)!=1||parsed.imports.count(unknown)!=0)return 4;

    // Same concrete copies used by actual toolchain and wasm backend.
    backend::Options opts;
    opts.wasm_link=parsed;
    backend::Options copied=opts;
    if(copied.wasm_link.imports.size()!=3||!copied.wasm_link.requested()||
       copied.wasm_link.imports.count(alpha)!=1)return 5;
    // The actual selected hash owner detects duplicates before allocating
    // a node; observe the real call without a temporary key allocation.
    auto& output=cx::native::standard_output();
    output.text("duplicate-begin\n").flush();
    const auto duplicate=parsed.imports.insert(alpha);
    output.text("duplicate-end\n").flush();
    if(duplicate.second||parsed.imports.size()!=3)return 6;
    parsed.imports.insert(unknown);
    if(parsed.imports.size()!=4||opts.wasm_link.imports.count(unknown)||
       copied.wasm_link.imports.count(unknown))return 7;
    const std::vector<std::string> bad{"--import-function"};
    const std::vector<std::string> empty{"--import-function="};
    std::size_t index=0;
    try {driver::parse_wasm_link_option(bad,index,opts.wasm_link);return 8;}
    catch(const InvocationError&){}
    index=0;
    try {driver::parse_wasm_link_option(empty,index,opts.wasm_link);return 9;}
    catch(const InvocationError&){}
    if(opts.wasm_link.imports.size()!=3||opts.wasm_link.imports.count(alpha)!=1)return 10;
    backend::Options moved(std::move(copied));
    if(moved.wasm_link.imports.size()!=3||moved.wasm_link.imports.count(zeta)!=1)return 11;
    output.text("parsed ").unsigned_decimal(parsed_count).character(' ')
        .unsigned_decimal(other_count).text(" imports ")
        .unsigned_decimal(opts.wasm_link.imports.size()).character(' ')
        .unsigned_decimal(parsed.imports.size()).character('\n').flush();
    return output.good()?42:12;
}
