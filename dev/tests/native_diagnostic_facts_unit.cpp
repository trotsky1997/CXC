// SPDX-License-Identifier: Apache-2.0
#include "driver/native_diagnostic_facts.h"
#include "lex/language_mode.h"
#include "syntax/syntax_unit.h"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
unsigned cases=0;
void require(bool b,const char* m) {if(!b)throw std::runtime_error(m);}
void pass(const char* m) {++cases;std::cout<<m<<" PASS\n";}
void actual_parse(const std::string& path,const char* name,bool accepted,const char* severity) {
    PreprocessorOptions o;o.cxx_edition=23;o.literals=ReadLanguageMode("c++23").literals;
    syntax::SyntaxUnit unit(o,path+"/"+name+".cpp");
    driver::NativeDiagnosticReport report;report.source=path+"/"+name+".cpp";
    unit.observe_diagnostics(&report,&driver::NativeDiagnosticReport::observe);
    require(unit.parse()==accepted,name);
    if(severity) {
        require(report.complete() && report.diagnostics.size()==1 &&
            report.diagnostics[0].severity==severity && report.diagnostics[0].location &&
            report.diagnostics[0].location->line==1 && report.location_queries==1,name);
    } else require(report.diagnostics.empty() && report.location_queries==0 && report.range_queries==0,name);
    std::ostringstream one,two;report.write(one,accepted);report.write(two,accepted);
    require(one.str()==two.str() && one.str().back()=='\n',name);
    pass(name);
}
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    try {
        actual_parse(argv[1],"clean",true,nullptr);
        actual_parse(argv[1],"warning",true,"warning");
        actual_parse(argv[1],"preprocess-error",false,"error");
        actual_parse(argv[1],"parse-error",false,"error");
        driver::NativeDiagnosticReport unknown;unknown.source="virtual";
        unknown.add("semantic","error","no real point",nullptr,UINT32_MAX);
        require(unknown.diagnostics.size()==1 && !unknown.diagnostics[0].location &&
            !unknown.diagnostics[0].range && unknown.location_queries==0 && unknown.range_queries==0,
            "unknown source no invented point");
        pass("unknown-point");
        driver::NativeDiagnosticReport mapped;mapped.source="file";
        mapped.add_at("strict","error","test rule message",driver::NativeDiagnosticPoint{"file",3,12,{}},"CXN1003");
        require(mapped.diagnostics[0].code=="CXN1003" && mapped.diagnostics[0].location &&
            !mapped.diagnostics[0].range && mapped.location_queries==0,"actual mapped rule/point no invented span");
        std::ostringstream mapped_json;mapped.write(mapped_json,false);
        require(mapped_json.str().find("\"system\":null")!=std::string::npos,"unknown system status remains null");
        pass("mapped-rule");
        driver::NativeDiagnosticReport escaping;escaping.source="a\"b";
        escaping.add_at("parse","error",std::string("quote \" slash \\ newline\n")+char(0xff)+" unicode \xc3\xa9");
        std::ostringstream encoded;escaping.write(encoded,false);auto bytes=encoded.str();
        require(bytes.find("a\\\"b")!=std::string::npos && bytes.find("\\n")==std::string::npos &&
            bytes.find("\\u000a")!=std::string::npos && bytes.find("\\ufffd")!=std::string::npos &&
            bytes.find("\xc3\xa9")!=std::string::npos,"valid deterministic UTF8 and JSON controls");
        pass("json-escaping");
        driver::NativeDiagnosticReport capped;capped.source="cap";
        for(size_t i=0;i<driver::NativeDiagnosticReport::record_limit+1;++i)capped.add_at("parse","warning","event");
        require(!capped.complete() && capped.omitted==1 &&
            capped.diagnostics.size()==driver::NativeDiagnosticReport::record_limit,"bounded diagnostic records");
        std::ostringstream limited;capped.write(limited,true);
        require(limited.str().find("\"accepted\":false")!=std::string::npos &&
            limited.str().find("\"complete\":false")!=std::string::npos &&
            limited.str().find("\"omittedDiagnostics\":1")!=std::string::npos,"honest incomplete receipt");
        pass("record-budget");
        driver::NativeDiagnosticReport field;field.add_at("semantic","error",std::string(driver::NativeDiagnosticReport::field_limit+1,'q'));
        require(!field.complete() && field.omitted==1 && field.diagnostics.empty(),"bounded individual field");
        pass("field-budget");
        driver::NativeDiagnosticReport total;const std::string large(driver::NativeDiagnosticReport::field_limit,'s');
        for(size_t i=0;i<40;++i)total.add_at("semantic","error",large);
        require(!total.complete() && total.omitted>0 && total.diagnostics.size()<40,"bounded cumulative bytes");
        pass("byte-budget");
        std::cout<<"NATIVE_DIAGNOSTIC_FACTS_UNIT_PASS cases="<<cases<<'\n';
    } catch(const std::exception& e) {std::cerr<<e.what()<<" FAILED\n";return 1;}
}
