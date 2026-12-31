// SPDX-License-Identifier: Apache-2.0
#include "cxc_interpret_input_plan.h"
#include "driver/native_module_bmi_json.h"
#include <utility>

int main(){
    using cxc::interpretation::input_plan_starts;
    using cxc::interpretation::input_plan_forbidden;
    // Exact existing literal prefix paths and their near boundaries.
    if(!input_plan_starts(std::string("-ofile"),"-o")||
       !input_plan_starts(std::string("--output=x"),"--output=")||
       !input_plan_starts(std::string("-fmodule-mapper=x"),"-fmodule-mapper")||
       !input_plan_starts(std::string("-fmodule-file=x"),"-fmodule-file")||
       !input_plan_starts(std::string("-fmodule-header"),"-fmodule-header")||
       !input_plan_starts(std::string("-fmodule-output=x"),"-fmodule-output")||
       !input_plan_starts(std::string("--emit-lowir"),"--emit-")||
       !input_plan_starts(std::string("--target=x"),"--target=")||
       !input_plan_starts(std::string("-lfoo"),"-l")||
       !input_plan_starts(std::string("-Lfoo"),"-L")||
       !input_plan_starts(std::string("-Wl,x"),"-Wl,")||
       !input_plan_starts(std::string("--library-directory=x"),"--library-directory=")||
       !input_plan_starts(std::string("-xc"),"-x")||
       !input_plan_starts(std::string("--language=c++"),"--language="))return 1;
    if(input_plan_starts(std::string("--out"),"--output=")||
       input_plan_starts(std::string("--output-"),"--output=")||
       input_plan_starts(std::string(""),"-x")||
       !input_plan_starts(std::string(""),"")||
       !input_plan_starts(std::string("abc"),""))return 2;
    const char high[]={static_cast<char>(0xff),0};
    const char bad[]={'a','b'};
    if(!input_plan_starts(std::string(high,1),high)||
       input_plan_starts(std::string("ab"),bad))return 3;
    const char value[]={'A','\0','B','X'};
    const char wrong[]={'A','\0','X','X'};
    if(!input_plan_starts(std::string(value,4),"A\0B")||
       input_plan_starts(std::string(wrong,4),"A\0B")||
       input_plan_starts(std::string("A"),"A\0B"))return 4;
    if(!input_plan_forbidden(std::string("-ofile"))||
       !input_plan_forbidden(std::string("--library-directory=x"))||
       !input_plan_forbidden(std::string("-fmodule-mapper=x"))||
       !input_plan_forbidden(std::string("--emit-lowir"))||
       input_plan_forbidden(std::string("-x"))||
       input_plan_forbidden(std::string("source.cpp")))return 5;

    using driver::native_module_json_detail::quoted_type;
    std::string tags;
    if(!quoted_type(tags,0)||!quoted_type(tags,1)||!quoted_type(tags,2)||
       !quoted_type(tags,3)||!quoted_type(tags,255)||
       tags!="\"void\"\"i32\"\"u32\"\"bool\"\"invalid\"")return 6;
    // Actual record serializer exercises both result and parameter tag path.
    driver::NativeModuleBmiRecord row;
    row.name="n";row.symbol="s";row.file="f";row.line=1;row.column=2;
    row.result=3;row.is_noexcept=true;
    row.parameters.push_back(static_cast<uint8_t>(0));row.parameters.push_back(static_cast<uint8_t>(1));
    row.parameters.push_back(static_cast<uint8_t>(2));row.parameters.push_back(static_cast<uint8_t>(3));row.parameters.push_back(static_cast<uint8_t>(255));
    std::vector<driver::NativeModuleBmiRecord> rows;
    rows.push_back(std::move(row));
    // Full production BMI records target the actual Native output sink;
    // a string sink supports counted text only, not numeric fields.
    auto& output=cxc::support::byte_output::stdout_sink();
    if(!driver::write_native_module_exports_json(output,rows))return 7;
    if(!cxc::support::byte_output::flush(output))return 8;
    return 42;
}
