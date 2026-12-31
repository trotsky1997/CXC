// SPDX-License-Identifier: Apache-2.0
#include "driver/native_strict_module_program.h"
#include <cassert>
#include <fstream>
#include <iostream>
int main(int argc,char** argv) {
    using namespace driver;namespace fs=std::filesystem;
    assert(argc==2);fs::path root(argv[1]);assert(root.is_absolute()&&fs::is_directory(root));
    auto a=root/"a.cppm",b=root/"b.cppm",c=root/"c.cppm",main=root/"main.cpp",manifest=root/"chain.tsv";
    std::ofstream(a)<<"export module a;\n";std::ofstream(b)<<"export module b;\n";
    std::ofstream(c)<<"export module c;\n";std::ofstream(main)<<"import c;\n";
    const std::string head="cxc-native-strict-module-program/1\n";
    const auto row=[&](const char* name,const fs::path& file,const std::string& deps={}) {
        return "provider\t"+std::string(name)+"\t"+file.string()+(deps.empty()?"":"\t"+deps)+"\n";
    };
    const auto consumer="importer\t"+main.string()+"\tc\n";
    const std::vector<std::string> out{(root/"out.obj").string(),(root/"safety.jsonl").string(),(root/"ownership.json").string()};
    int checks=0;
    auto test=[&](const std::string& body,bool ok,const std::string& expected={}) {
        std::ofstream(manifest)<<head<<body;
        NativeStrictModuleProgram p;std::string error;
        assert(read_strict_module_program(manifest.string(),out,p,error)==ok);
        if(ok) {
            assert(p.units.size()==4&&p.providers==3);
            assert(p.units[0].module=="a"&&p.units[1].module=="b"&&p.units[2].module=="c");
        }else assert(error.find(expected)!=std::string::npos&&p.units.empty());
        ++checks;
    };
    test(row("c",c,"a,b")+row("b",b,"a")+row("a",a)+consumer,true);
    test(row("c",c,"a,b")+row("b",b,"a")+row("a",a,"c")+consumer,false,"cycle");
    test(row("c",c,"b")+row("b",b,"b")+row("a",a)+consumer,false,"unused");
    test(row("c",c,"b")+row("b",b,"missing")+row("a",a)+consumer,false,"unknown");
    test(row("c",c,"a,a")+row("b",b,"a")+row("a",a)+consumer,false,"duplicate");
    test(row("c",c,"b")+row("b",b)+row("a",a)+consumer,false,"unused");
    test(row("c",c,"a,b")+row("b",a,"a")+row("a",a)+consumer,false,"distinct");
    test(row("c",c,"a,b")+row("b",b,"a")+row("a",a)+consumer+"importer\t"+main.string()+"\tc\n",false,"distinct");
    std::cout<<"NATIVE_STRICT_MODULE_CHAIN_UNIT checks="<<checks<<"\n";
}
