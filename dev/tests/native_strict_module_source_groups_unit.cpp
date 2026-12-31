// SPDX-License-Identifier: Apache-2.0
#include "driver/native_strict_module_program.h"
#include <cassert>
#include <fstream>
#include <iostream>
int main(int argc,char** argv) {
    using namespace driver;namespace fs=std::filesystem;
    assert(argc==2);fs::path root(argv[1]);assert(root.is_absolute()&&fs::is_directory(root));
    auto support=root/"helper.cpp",provider=root/"module.cppm",main=root/"main.cpp",manifest=root/"group.tsv";
    std::ofstream(support)<<"extern \"C\" int helper(int n){return n;}\n";
    std::ofstream(provider)<<"export module sample;\n";std::ofstream(main)<<"import sample;\n";
    const std::string head="cxc-native-strict-module-program/2\n";
    const auto sp="support\tpkg\t"+support.string()+"\n";
    const auto pr="provider\tpkg\tsample\t"+provider.string()+"\t-\n";
    const auto im="importer\tapp\t"+main.string()+"\tsample\n";
    const std::vector<std::string> outputs{(root/"out.obj").string(),(root/"safety.jsonl").string(),(root/"ownership.json").string()};
    unsigned checks=0;
    auto test=[&](const std::string& text,bool ok,const std::string& reason={}) {
        std::ofstream(manifest)<<head<<text;NativeStrictModuleProgram p;std::string error;
        assert(read_strict_module_program(manifest.string(),outputs,p,error)==ok);
        if(ok)assert(p.source_groups&&p.support_units==1&&p.providers==1&&p.units.size()==3&&
            p.units[0].support&&p.units[0].package=="pkg"&&p.units[1].provider&&p.units[1].package=="pkg"&&p.units[2].package=="app");
        else assert(error.find(reason)!=std::string::npos&&p.units.empty());
        ++checks;
    };
    test(pr+im+sp,true);
    test(pr+im,false,"require actual support");
    test("support\tother\t"+support.string()+"\n"+pr+im,false,"no selected provider package");
    test(sp+pr+"importer\tpkg\t"+main.string()+"\tsample\n",false,"identities overlap");
    test("support\t../pkg\t"+support.string()+"\n"+pr+im,false,"package identity");
    test(sp+sp+pr+im,false,"distinct");
    test("support\tpkg\t"+provider.string()+"\n"+im+pr,false,"ordinary C++ source");
    test(sp+"provider\tpkg\tsample\t"+provider.string()+"\tunknown\n"+im,false,"unknown");
    std::cout<<"NATIVE_STRICT_MODULE_SOURCE_GROUPS_UNIT checks="<<checks<<"\n";
}
