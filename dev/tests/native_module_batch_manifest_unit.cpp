// SPDX-License-Identifier: Apache-2.0
#include "driver/native_module_batch.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstdlib>
namespace fs=std::filesystem;
int main() {
    using namespace driver;
    char pattern[]="/tmp/cxc-batch-manifest-XXXXXX";
    const char* created=mkdtemp(pattern);assert(created);
    const fs::path root=fs::canonical(created);
    struct Cleanup {fs::path dir;~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}} cleanup{root};
    auto path=[&](const char* name){return (root/name).string();};
    auto write=[&](const char* name,const std::string& text){std::ofstream f(path(name),std::ios::binary);f<<text;assert(f);};
    write("a.cppm","export module alpha;");
    write("b.cppm","export module beta;");
    write("main.cpp","import alpha; import beta; int main(){return 0;}");
    write("other.cpp","import alpha;");
    const std::string header="cxc-native-module-batch/1\n";
    auto provider=[&](const char* module,const char* src,const char* object,const char* bmi,const char* facts,const char* safety){
        return "provider\t"+std::string(module)+"\t"+path(src)+"\t"+path(object)+"\t"+path(bmi)+"\t"+path(facts)+"\t"+path(safety)+"\n";
    };
    auto importer=[&](const char* src,const char* object,const char* facts,const char* names){
        return "importer\t"+path(src)+"\t"+path(object)+"\t"+path(facts)+"\t"+names+"\n";
    };
    const auto a=provider("alpha","a.cppm","a.o","a.bmi","a.json","a.safe"),
        b=provider("beta","b.cppm","b.o","b.bmi","b.json","b.safe"),
        m=importer("main.cpp","main.o","main.json","alpha,beta"),
        other=importer("other.cpp","other.o","other.json","alpha");
    NativeModuleBatch batch;std::string error;
    auto parse=[&](const std::string& text){write("batch.tsv",text);return read_native_module_batch(path("batch.tsv"),path("batch.json"),batch,error);};
    assert(parse(header+m+b+other+a));
    assert(batch.providers==2&&batch.units.size()==4);
    assert(batch.units[0].module=="beta"&&batch.units[1].module=="alpha"&&
           batch.units[2].source==path("main.cpp")&&batch.units[3].source==path("other.cpp"));
    assert(batch.manifest_bytes==(header+m+b+other+a).size()&&batch.path_checks==18);
    assert(!fs::exists(path("a.o"))&&!fs::exists(path("batch.json")));
    assert(!parse(header+a+m)&&error.find("unknown")!=std::string::npos);
    assert(!parse(header+a+b+other)&&error.find("unused")!=std::string::npos);
    assert(!parse(header+a+importer("main.cpp","main.o","main.json","alpha,alpha"))&&error.find("duplicate")!=std::string::npos);
    assert(!parse(header+a+a+m)&&error.find("duplicate")!=std::string::npos);
    assert(!parse(header+a+b+importer("main.cpp","a.o","main.json","alpha,beta"))&&error.find("distinct")!=std::string::npos);
    fs::create_hard_link(path("a.cppm"),path("alias.o"));
    assert(!parse(header+provider("alpha","a.cppm","alias.o","a.bmi","a.json","a.safe")+other));
    fs::create_symlink(path("a.cppm"),path("linked.cppm"));
    assert(!parse(header+provider("alpha","linked.cppm","a.o","a.bmi","a.json","a.safe")+other));
    assert(!parse("bad\n"+a+other));
    assert(!parse(header+a+other+"broken\n"));
    assert(!parse(std::string(kNativeModuleBatchManifestLimit+1,'x'))&&error.find("byte budget")!=std::string::npos);
    std::string many=header;
    for(unsigned i=0;i<33;++i)many+=a;
    assert(!parse(many)&&error.find("unit budget")!=std::string::npos);
    std::cout<<"CX_S25_NATIVE_MODULE_BATCH_MANIFEST_UNIT_PASS 12\n";
}
