// SPDX-License-Identifier: Apache-2.0
#include "cxdbg_pdb_msf.hpp"
#include "cxlint_typed_rules.hpp"

void write32(std::vector<std::byte>& bytes,std::size_t offset,unsigned word) {
    for(int i=0;i<4;++i)bytes[offset+i]=static_cast<std::byte>((word>>(i*8))&255u);
}
int main() {
    using namespace cx::debug;
    using namespace cx::lint;
    std::vector<TypedFact> facts;
    facts.push_back(UnreachableSourceFact{{0,3},true});
    facts.push_back(OptionalValueAccessFact{{4,1},true,true,false});
    facts.push_back(OptionalValueAccessFact{{7,1},true,true,false});
    auto diagnostics=typed_rule_findings("foo=x",facts);
    if(diagnostics.size()!=2||diagnostics[0].rule!="cx.control.unreachable"||
       diagnostics[1].rule!="cx.optional.unchecked-value"||diagnostics[1].offset!=4)return 1;
    std::vector<std::byte> bytes(2048);
    auto failure=extract_msf_stream(bytes,0);
    if(!std::holds_alternative<MsfError>(failure)||std::get<MsfError>(failure).code!=MsfErrorCode::bad_signature)return 2;
    constexpr char signature[]="Microsoft C/C++ MSF 7.00\r\n\032DS\0\0\0";
    static_assert(sizeof(signature)==33);
    for(int i=0;i<32;++i)bytes[i]=static_cast<std::byte>(signature[i]);
    write32(bytes,32,512);
    write32(bytes,40,4);
    write32(bytes,44,12);
    write32(bytes,52,1);
    write32(bytes,512,2);
    write32(bytes,1024,1);
    write32(bytes,1028,4);
    write32(bytes,1032,3);
    write32(bytes,1536,0x01230042);
    auto stream=extract_msf_stream(bytes,0);
    auto* payload=std::get_if<std::vector<std::byte>>(&stream);
    if(!payload||payload->size()!=4||std::to_integer<int>((*payload)[0])!=0x42||
       std::to_integer<int>((*payload)[3])!=1)return 3;
    auto absent=extract_msf_stream(bytes,1);
    if(std::get<MsfError>(absent).code!=MsfErrorCode::stream_out_of_range)return 4;
    return 42;
}
