#include "lowir_integer_lean.hpp"
#include "lowir/text_reader.h"

#include <fstream>
#include <iostream>
#include <string>

namespace {
void quote(std::ostream& out,const std::string& value)
{
    static const char hex[]="0123456789abcdef";
    out<<'"';
    for(unsigned char c:value) {
        if(c=='"' || c=='\\') out<<'\\'<<static_cast<char>(c);
        else if(c<0x20) out<<"\\u00"<<hex[c>>4]<<hex[c&15];
        else out<<static_cast<char>(c);
    }
    out<<'"';
}
void report(std::ostream& stream,const cxc::formal::LowirIntegerLeanResult& result)
{
    stream<<"{\"schema\":\"cxc.formal.lowir-integers.v1\",\"complete\":"<<(result.complete?"true":"false")
          <<",\"functionsSeen\":"<<result.functions_seen<<",\"functionsEmitted\":"<<result.functions_emitted
          <<",\"instructionsEmitted\":"<<result.instructions_emitted<<",\"diagnostics\":[";
    bool first=true;
    for(const auto& item:result.diagnostics) {
        if(!first) stream<<',';
        first=false;
        stream<<"{\"symbol\":"<<item.symbol<<",\"instruction\":";
        if(item.instruction==lowir::kNoId) stream<<"null"; else stream<<item.instruction;
        stream<<",\"fileId\":"<<item.location.file<<",\"line\":"<<item.location.line<<",\"column\":"<<item.location.column
              <<",\"reason\":";
        quote(stream,item.reason);
        stream<<'}';
    }
    stream<<"]}\n";
}
void usage() { std::cout<<"cxc-formal --from FILE.lowir [--out FILE.lean] [--report FILE.json]\n"; }
}
int main(int argc,char** argv)
{
    std::string input,output,report_path;
    for(int i=1;i<argc;++i) {
        const std::string arg=argv[i];
        if(arg=="--help") { usage(); return 0; }
        if(arg=="--capabilities") {
            std::cout<<"{\"schema\":\"cxc.formal.capabilities.v1\",\"lowirIntegerDefinitions\":true,\"scope\":\"single-block-modular-bitvectors\",\"theoremProofs\":false}\n";
            return 0;
        }
        if((arg=="--from" || arg=="--out" || arg=="--report") && i+1<argc) {
            auto& target=arg=="--from"?input:arg=="--out"?output:report_path;
            target=argv[++i];
        } else { std::cerr<<"cxc-formal: unknown or incomplete option "<<arg<<'\n'; return 2; }
    }
    if(input.empty()) { usage(); return 2; }
    if((!output.empty() && (output==input || output==report_path)) || (!report_path.empty() && report_path==input)) {
        std::cerr<<"cxc-formal: input and result paths must be distinct\n"; return 2;
    }
    lowir::Program program;
    std::string error;
    if(!lowir::read_program_files(program,{input},error)) {
        std::cerr<<"cxc-formal: "<<error<<'\n'; return 2;
    }
    const auto result=cxc::formal::emit_lowir_integer_lean(program);
    if(output.empty()) std::cout<<result.source;
    else {
        std::ofstream out(output,std::ios::binary|std::ios::trunc);
        out<<result.source;
        if(!out) { std::cerr<<"cxc-formal: could not write Lean definitions\n"; return 2; }
    }
    if(report_path.empty()) report(std::cerr,result);
    else {
        std::ofstream out(report_path,std::ios::binary|std::ios::trunc);
        report(out,result);
        if(!out) { std::cerr<<"cxc-formal: could not write report\n"; return 2; }
    }
    return result.complete?0:1;
}
