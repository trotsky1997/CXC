// SPDX-License-Identifier: Apache-2.0
// Exercise the actual production BMI codec on actual provider bytes.
// All negative mutations stay in test memory; no executable is produced.
#include "driver/native_module_bmi.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using Bytes=std::vector<uint8_t>;
uint32_t word(const Bytes& bytes,size_t at) {
    assert(at<=bytes.size()&&bytes.size()-at>=4);
    uint32_t value=0;
    for(unsigned i=0;i<4;++i)value|=uint32_t(bytes[at+i])<<(8*i);
    return value;
}
void set_word(Bytes& bytes,size_t at,uint32_t value) {
    assert(at<=bytes.size()&&bytes.size()-at>=4);
    for(unsigned i=0;i<4;++i)bytes[at+i]=uint8_t(value>>(8*i));
}
size_t end_string(const Bytes& bytes,size_t at) {
    const auto len=word(bytes,at);
    assert(len<=bytes.size()-at-4);
    return at+4+len;
}
struct RecordOffsets {size_t name,symbol,file,type,flags,parameter_count,end;};
RecordOffsets record(const Bytes& bytes,size_t at) {
    RecordOffsets r{};
    r.name=at;r.symbol=end_string(bytes,r.name);r.file=end_string(bytes,r.symbol);
    r.type=end_string(bytes,r.file)+8;r.flags=r.type+1;r.parameter_count=r.flags+1;
    r.end=r.parameter_count+4+word(bytes,r.parameter_count);
    assert(r.end<=bytes.size());return r;
}
}
int main(int argc,char** argv) {
    assert(argc==2);
    std::ifstream input(argv[1],std::ios::binary);
    assert(input);
    Bytes actual(std::istreambuf_iterator<char>(input),{});
    driver::NativeModuleBmi from_file,decoded;
    driver::NativeModuleBmiWork read{},work{};
    std::string error;
    assert(driver::read_native_module_bmi(argv[1],from_file,read,error));
    assert(driver::decode_native_module_bmi(actual,decoded,work,error)&&decoded==from_file);
    assert(decoded.module=="trace.provider"&&decoded.edition==23);
    assert(decoded.typed_declarations==576&&decoded.private_functions==64&&decoded.exports.size()==512);
    assert(read.records==512&&work.records==512&&read.bytes==actual.size()&&work.bytes==actual.size());
    for(const auto& r:decoded.exports) {
        assert(r.name.starts_with("public_")&&r.name==r.symbol&&r.is_noexcept&&r.line&&r.column);
        assert(r.result>=1&&r.result<=3&&r.parameters.size()==1&&r.parameters[0]==r.result);
    }
    Bytes encoded;
    driver::NativeModuleBmiWork write{};
    assert(driver::encode_native_module_bmi(decoded,encoded,write,error)&&encoded==actual);
    assert(write.records==512&&write.bytes==actual.size());
    unsigned rejected=0;
    auto refuse=[&](const Bytes& bytes,std::string_view diagnostic) {
        driver::NativeModuleBmi out=decoded;driver::NativeModuleBmiWork w{99,99};
        error.clear();
        assert(!driver::decode_native_module_bmi(bytes,out,w,error));
        assert(out.module.empty()&&out.exports.empty()&&out.typed_declarations==0);
        if(error!=diagnostic) {
            std::cerr<<"expected "<<diagnostic<<", observed "<<error<<'\n';return false;
        }
        ++rejected;std::cout<<"BMI boundary: "<<error<<'\n';return true;
    };
    Bytes short_header(actual.begin(),actual.begin()+8);
    assert(refuse(short_header,"invalid native module BMI byte extent"));
    Bytes bad_magic=actual;bad_magic[0]='X';
    assert(refuse(bad_magic,"invalid native module BMI magic"));
    Bytes wrong_version=actual;set_word(wrong_version,8,2);
    assert(refuse(wrong_version,"unsupported native module BMI version"));
    Bytes wrong_target=actual;set_word(wrong_target,12,2);
    assert(refuse(wrong_target,"unsupported native module BMI target"));
    Bytes too_many=actual;set_word(too_many,28,driver::kNativeModuleBmiRecordLimit+1);
    assert(refuse(too_many,"invalid native module BMI header"));
    Bytes impossible_private=actual;set_word(impossible_private,24,driver::kNativeModuleBmiRecordLimit);
    assert(refuse(impossible_private,"invalid native module BMI header"));
    const auto first=record(actual,end_string(actual,32));
    const auto second=record(actual,first.end);
    Bytes long_source=actual;set_word(long_source,first.file,4097);
    assert(refuse(long_source,"invalid native module BMI record extent"));
    Bytes too_many_params=actual;set_word(too_many_params,first.parameter_count,65);
    assert(refuse(too_many_params,"invalid native module BMI record extent"));
    Bytes bad_result=actual;bad_result[first.type]=9;
    assert(refuse(bad_result,"invalid or duplicate native module BMI export"));
    Bytes bad_flags=actual;bad_flags[first.flags]=2;
    assert(refuse(bad_flags,"invalid native module BMI record extent"));
    Bytes duplicate=actual;
    for(auto [src,dst]:{std::pair{first.name,second.name},std::pair{first.symbol,second.symbol}}) {
        const auto n=word(actual,src);
        assert(n==word(actual,dst));
        for(size_t i=0;i<n;++i)duplicate[dst+4+i]=actual[src+4+i];
    }
    assert(refuse(duplicate,"invalid or duplicate native module BMI export"));
    Bytes trailing=actual;trailing.push_back(0);
    assert(refuse(trailing,"native module BMI trailing or truncated record"));
    Bytes oversize(driver::kNativeModuleBmiByteLimit+1,0);
    assert(refuse(oversize,"invalid native module BMI byte extent"));
    std::cout<<"S17_NATIVE_MODULE_BMI_TRACE_UNIT_PASS records="<<read.records
             <<" bytes="<<read.bytes<<" rejected="<<rejected<<'\n';
}
