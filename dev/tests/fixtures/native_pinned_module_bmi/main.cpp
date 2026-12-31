// SPDX-License-Identifier: Apache-2.0
#include "driver/native_module_bmi.h"
#include "support/file_bytes.h"
#include <string>
#include <vector>
#include <utility>
#include "support/byte_output.h"

using namespace driver;
namespace {
NativeModuleBmi value() {
    NativeModuleBmi result;
    result.module="pinned.example";result.edition=23;
    result.typed_declarations=1;
    NativeModuleBmiRecord rec;
    rec.name="probe";rec.symbol="probe";rec.file="source.cpp";rec.line=1;rec.column=1;
    rec.result=1;rec.is_noexcept=true;rec.parameters.push_back(1);
    result.exports.push_back(std::move(rec));return result;
}
}
int main(int argc,char** argv) {
    if(argc!=3)return 1;
    const std::string mode=argv[1],path=argv[2];
    std::string error;NativeModuleBmiWork w;
    const auto expected=value();
    if(mode=="write") {
        std::vector<uint8_t> image;
        if(!encode_native_module_bmi(expected,image,w,error)||w.records!=1||w.bytes!=image.size())return 2;
        return cxc::support::file_bytes::write(path.c_str(),image.data(),image.size())==cxc::support::file_bytes::Status::ok?42:3;
    }
    NativeModuleBmi got;
    if(mode=="read") {
        if(!read_native_module_bmi(path,got,w,error))return 4;
        if(got.module!=expected.module||got.edition!=expected.edition||got.typed_declarations!=1||got.private_functions!=0||
           got.exports.size()!=1||w.records!=1||!w.bytes)return 5;
        const auto& rec=got.exports[0];
        if(rec.name!="probe"||rec.symbol!="probe"||rec.file!="source.cpp"||rec.line!=1||rec.column!=1||
           rec.result!=1||!rec.is_noexcept||rec.parameters.size()!=1||rec.parameters[0]!=1)return 6;
        auto& sink=cxc::support::byte_output::stdout_sink();
        return cxc::support::byte_output::write_report(sink,"bmi ",w.bytes,' ',w.records,'\n')&&
            cxc::support::byte_output::flush(sink)?42:12;
    }
    if(mode!="path"&&mode!="extent"&&mode!="corrupt")return 12;
    const uint64_t budget=mode=="extent"?1:kNativeModuleBmiByteLimit;
    if(read_native_module_bmi(path,got,w,error,budget))return 7;
    if(mode=="path"&&error!="native module BMI is not a regular file")return 8;
    if(mode=="extent"&&error!="invalid native module BMI file extent")return 9;
    if(mode=="corrupt"&&(error!="invalid native module BMI byte extent"&&error!="invalid native module BMI magic"))return 10;
    if(!got.module.empty()||!got.exports.empty()||w.records||w.bytes)return 11;
    return 42;
}
