// SPDX-License-Identifier: Apache-2.0
#include "driver/native_cpp2.h"
#include <cassert>
#include <sstream>
using driver::NativeCpp2Translation;
using driver::translate_native_cpp2;
int main(){
    const std::string source="pick: (in x: int) -> int = {\n  y: int = x;\n  if (y == 7) { y = 42; } else { y = 17; }\n  return y;\n}\nmain: () -> int = pick(7);\n";
    NativeCpp2Translation t;
    assert(translate_native_cpp2(source,t));
    assert(t.functions==2&&t.parameters==1&&t.statements==6);
    assert(t.generated.find("int pick ( const int x )")!=std::string::npos);
    assert(t.generated.find("int y = x")!=std::string::npos);
    assert(t.generated.find("int main ( ) { return pick ( 7 ) ; }")!=std::string::npos);
    assert(t.map.generated_bytes()==t.generated.size());
    assert(t.map.copied_bytes()+t.map.anchored_bytes()+t.map.unmapped_bytes()==t.generated.size());
    driver::NativeCpp2MappedPoint p;
    auto n=t.generated.find("pick");
    assert(t.map.point(n,p)&&p.exact&&p.offset==0&&p.line==1&&p.column==1);
    uint32_t begin=99,end=99;
    assert(t.map.copied_range(n,n+4,begin,end)&&begin==0&&end==4);
    assert(t.map.point(t.generated.find("const"),p)&&!p.exact&&p.column==11);
    assert(!t.map.copied_range(t.generated.find("const"),t.generated.find("const")+5,begin,end));
    std::ostringstream report;assert(t.write(report,"unit.cpp2","unit.obj",1,23,true));
    assert(report.str().find("\"objectBytes\":1")!=std::string::npos);
    for(const auto* invalid:{"#include <x>\nmain: () -> int = 42;","main: () -> int = ++x;","main: () -> int = { x : int; return x; }","main: (out x: int) -> int = x;","main: () -> long = 42;","main: () -> int = { if (true) return 42; }","int main(){ return 42; }","main: () -> int = __LINE__;","main: () -> int = 012;","main: () -> int = 1; /* unterminated"}){
        assert(!translate_native_cpp2(invalid,t)&&!t.error.empty());
    }
    std::string many;for(unsigned i=0;i<NativeCpp2Translation::max_functions;++i)many+="f"+std::to_string(i)+": () -> int = 1;\n";
    assert(translate_native_cpp2(many,t)&&t.functions==NativeCpp2Translation::max_functions);
    const auto previous=many.size();many+="over: () -> int = 1;\n";
    assert(!translate_native_cpp2(many,t)&&t.error=="Cpp2 function budget exceeded"&&t.error_offset==previous);
    assert(!translate_native_cpp2(std::string(NativeCpp2Translation::max_source_bytes+1,' '),t));
    std::string deep="main: () -> int = "+std::string(65,'(')+"1"+std::string(65,')')+";";
    assert(!translate_native_cpp2(deep,t)&&t.error=="Cpp2 nesting budget exceeded");
}
