// SPDX-License-Identifier: Apache-2.0
#include <cx/native_output.hpp>
#include "../../../src/driver/native_module_bmi_json.h"
#include <utility>
int main() {
    driver::NativeModuleBmi model;
    model.module="sample";model.edition=23;model.typed_declarations=2;model.private_functions=1;
    driver::NativeModuleBmiRecord record;
    record.name="selected";record.symbol="selected";
    const char file[]={'x','"','\\',static_cast<char>(0xc3),static_cast<char>(0xa9),static_cast<char>(0x80),static_cast<char>(0x7f)};
    record.file=std::string(file,sizeof(file));record.line=4294967295u;record.column=7u;record.result=2;
    record.parameters.push_back(static_cast<uint8_t>(1));record.parameters.push_back(static_cast<uint8_t>(3));record.is_noexcept=true;
    model.exports.push_back(std::move(record));
    driver::NativeModuleBmiWork work{134,1};
    auto& sink=cxc::support::byte_output::stdout_sink();
    if(!driver::write_native_module_bmi_json(sink,model,work))return 1;
    const char source[]={'a','\0','\n','\r','\t','\1','\x1f','"','\\',static_cast<char>(0xff)};
    if(!driver::write_native_module_bmi_json(sink,model,work,std::string(source,sizeof(source)),std::string("o.obj"),std::string("m.bmi"),18446744073709551615ULL,1))return 2;
    if(!driver::write_native_module_exports_json(sink,model.exports)||!cxc::support::byte_output::write_report(sink,'\n'))return 3;
    const driver::NativeModuleBmi empty;
    if(!driver::write_native_module_exports_json(sink,empty.exports)||!cxc::support::byte_output::write_report(sink,'\n')||!sink.flush().good())return 4;
    // Real borrowed, read-only task file: writer must fail and remain sticky.
    FILE* file_handle=::fopen("read-only.bin","rb");
    if(!file_handle)return 5;
    bool failed=false;
    {
        cx::native::OutputStream borrowed(file_handle);
        if(driver::write_native_module_bmi_json(borrowed,model,work))return 6;
        if(driver::write_native_module_exports_json(borrowed,model.exports))return 7;
        failed=!borrowed.good()&&borrowed.status()==cx::native::OutputStatus::io_error;
    }
    if(!failed||::fclose(file_handle)!=0)return 8;
    return 42;
}
