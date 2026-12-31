// SPDX-License-Identifier: Apache-2.0
#include "driver/native_strict_module_program.h"
#include <cassert>
#include <fstream>
#include <iostream>
int main(int argc,char** argv) {
    using namespace driver;
    namespace fs=std::filesystem;
    assert(argc==2);
    fs::path root(argv[1]);assert(root.is_absolute()&&fs::is_directory(root));
    auto provider=root/"provider.cppm",importer=root/"main.cpp",manifest=root/"group.tsv";
    auto object=root/"out.obj",safety=root/"safety.jsonl",facts=root/"ownership.json";
    std::ofstream(provider)<<"export module sample;\n";
    std::ofstream(importer)<<"import sample;\n";
    auto valid="cxc-native-strict-module-program/1\nprovider\tsample\t"+provider.string()+"\nimporter\t"+importer.string()+"\tsample\n";
    std::vector<std::string> outputs{object.string(),safety.string(),facts.string()};
    int checks=0;
    auto test=[&](const std::string& text,const std::vector<std::string>& out,bool ok) {
        std::ofstream(manifest)<<text;
        NativeStrictModuleProgram result;std::string error;
        bool parsed=read_strict_module_program(manifest.string(),out,result,error);
        assert(parsed==ok);
        if(ok)assert(result.units.size()==2&&result.providers==1&&result.units[0].provider&&result.units[1].imports[0]=="sample");
        else assert(!error.empty());
        ++checks;
    };
    test(valid,outputs,true);
    test("invalid\n",outputs,false);
    test(valid+"provider\tsample\t"+provider.string()+"\n",outputs,false);
    test(valid.substr(0,valid.size()-7)+"missing\n",outputs,false);
    test(valid.substr(0,valid.size()-7)+"sample,sample\n",outputs,false);
    auto aliases=outputs;aliases[0]=provider.string();test(valid,aliases,false);
    aliases=outputs;aliases[2]=aliases[1];test(valid,aliases,false);
    test(valid+"importer\t"+importer.string()+"\tsample\n",outputs,false);
    std::cout<<"NATIVE_STRICT_MODULE_PROGRAM_UNIT checks="<<checks<<"\n";
}
