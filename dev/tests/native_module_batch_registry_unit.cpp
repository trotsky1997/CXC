// SPDX-License-Identifier: Apache-2.0
#include "driver/native_module_batch_registry.h"
#include "driver/native_module_import.h"
#include "syntax/module_intent_document.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
using namespace driver;
unsigned passed=0;
void check(bool valid,const char* name) {
    if(!valid)throw std::runtime_error(name);
    ++passed;
    std::cout<<name<<" PASS\n";
}
struct Decoded {NativeModuleBmi bmi;NativeModuleBmiWork work;std::vector<uint8_t> image;};
Decoded make(const std::string& module,const std::string& symbol,uint32_t edition=26) {
    // A controlled signature document for the actual encoder/decoder
    // and registry unit. Actual source semantic proof is exercised by
    // the independent batch CLI fixture, not claimed by these records.
    NativeModuleBmi written;written.module=module;written.edition=edition;
    written.typed_declarations=2;written.private_functions=1;
    written.exports.push_back({symbol,symbol,module+".cppm",4,23,1,{1},true});
    Decoded result;std::string error;
    if(!encode_native_module_bmi(written,result.image,result.work,error)||
       !decode_native_module_bmi(result.image,result.bmi,result.work,error)||written!=result.bmi)
        throw std::runtime_error(error);
    return result;
}
syntax::ModuleIntentDocument imports(std::initializer_list<std::pair<const char*,uint32_t>> list) {
    syntax::ModuleIntentDocument result;
    for(const auto& [name,location]:list) {
        syntax::NativeModuleIntent entry;entry.name=name;entry.location=location;
        result.imports.push_back(std::move(entry));
    }
    return result;
}
void write(const std::filesystem::path& file,const std::vector<uint8_t>& image) {
    std::ofstream out(file,std::ios::binary);
    if(!out.write(reinterpret_cast<const char*>(image.data()),image.size()))
        throw std::runtime_error("cannot write controlled BMI unit file");
}
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    try {
        const auto dir=std::filesystem::path(argv[1]);
        auto a=make("scope.alpha","alpha_value"), b=make("scope.beta","beta_value");
        const auto a_path=(dir/"alpha.bmi").string(), b_path=(dir/"beta.bmi").string();
        write(a_path,a.image);write(b_path,b.image);
        // Feed the production reader's actual decoded documents to the
        // registry. The retained pointers survive later provider insertions.
        NativeModuleBatchRegistry registry;
        std::string error;NativeModuleBmi decoded;NativeModuleBmiWork read;
        if(!read_native_module_bmi(a_path,decoded,read,error))throw std::runtime_error(error);
        check(registry.add("scope.alpha",a_path,std::move(decoded),read,error),"first real readback");
        const auto* first=registry.find("scope.alpha",a_path,26,error);
        check(first && first->bmi==a.bmi && registry.reads()==1,"exact first retained identity");
        if(!read_native_module_bmi(b_path,decoded,read,error))throw std::runtime_error(error);
        check(registry.add("scope.beta",b_path,std::move(decoded),read,error),"second real readback");
        const auto* second=registry.find("scope.beta",b_path,26,error);
        check(second && registry.find("scope.alpha",a_path,26,error)==first &&
              registry.records()==2 && registry.bytes()==a.work.bytes+b.work.bytes,
              "stable retained record addresses and real read counts");
        auto denied=[&](const std::string& name,const std::string& path,Decoded invalid,const char* title) {
            check(!registry.add(name,path,std::move(invalid.bmi),invalid.work,error)&&!error.empty()&&
                  registry.reads()==2&&registry.records()==2,title);
        };
        denied("scope.fake","fake.bmi",a,"mismatched module identity");
        denied("scope.alpha","different.bmi",a,"duplicate module identity");
        denied("scope.gamma",a_path,make("scope.gamma","gamma_value"),"duplicate BMI path");
        denied("scope.gamma","gamma.bmi",make("scope.gamma","gamma_value",23),"mismatched batch edition");
        denied("scope.gamma","gamma.bmi",make("scope.gamma","alpha_value"),"duplicate global C symbol");
        auto wrong_work=make("scope.gamma","gamma_value");wrong_work.work.records=0;
        denied("scope.gamma","gamma.bmi",std::move(wrong_work),"inconsistent physical record extent");
        wrong_work=make("scope.gamma","gamma_value");wrong_work.work.bytes=kNativeModuleBmiByteLimit+1ull;
        denied("scope.gamma","gamma.bmi",std::move(wrong_work),"physical byte budget");
        check(!registry.find("scope.alpha",b_path,26,error),"exact path identity");
        check(!registry.find("scope.unselected",a_path,26,error),"unknown retained identity");
        check(!registry.find("scope.alpha",a_path,29,error),"exact retained edition");
        const std::vector<NativeModuleImportMapping> maps{{"scope.alpha",a_path},{"scope.beta",b_path}};
        const auto doc=imports({{"scope.beta",17},{"scope.alpha",29},{"scope.beta",48}});
        NativeModuleImportPlan plan;uint32_t location=UINT32_MAX;
        check(load_native_module_imports(doc,maps,26,plan,location,error,&registry),"borrow actual selected BMI records");
        check(plan.requests==3&&plan.reuses==1&&plan.batch_reuses==2&&plan.physical_reads==0&&
              plan.physical_bytes==0&&plan.physical_records==0&&plan.records==2&&plan.bytes==registry.bytes(),
              "logical bindings versus physical work");
        check(plan.specs.size()==2&&plan.specs[0].record==&second->bmi.exports[0]&&
              plan.specs[0].location==17&&plan.specs[1].record==&first->bmi.exports[0]&&
              plan.specs[1].location==29&&plan.modules[0].bmi.exports.empty(),"exact shared record pointer and import position");
        NativeModuleImportPlan other;
        check(load_native_module_imports(imports({{"scope.alpha",77}}),{{"scope.alpha",a_path}},26,
              other,location,error,&registry)&&other.specs.size()==1&&other.specs[0].record==plan.specs[1].record&&
              other.specs[0].location==77&&other.batch_reuses==1,"separate consumer closure, same immutable record");
        check(load_native_module_imports(doc,maps,26,other,location,error)&&other.physical_reads==2&&
              other.physical_records==2&&other.physical_bytes==registry.bytes()&&other.batch_reuses==0&&
              other.modules[0].shared==nullptr,"actual standalone decode retains physical counters");
        auto reject=[&](const syntax::ModuleIntentDocument& d,const std::vector<NativeModuleImportMapping>& m,
                       uint32_t edition,uint32_t expected_location,const char* title) {
            NativeModuleImportPlan bad;
            check(!load_native_module_imports(d,m,edition,bad,location,error,&registry)&&!error.empty()&&
                  bad.specs.empty()&&bad.modules.empty()&&bad.batch_reuses==0&&location==expected_location,title);
        };
        reject(imports({{"scope.alpha",17}}),maps,26,17,"unused provider mapping");
        reject(imports({{"scope.unselected",23}}),{{"scope.unselected",a_path}},26,23,"unknown selected provider");
        reject(imports({{"scope.alpha",21}}),{{"scope.alpha",b_path}},26,21,"wrong provider artifact mapping");
        reject(imports({{"scope.alpha",33}}),{{"scope.alpha",a_path}},29,33,"wrong consumer edition");
        reject(imports({{"scope.alpha",4}}),{{"scope.alpha",a_path},{"scope.alpha",a_path}},26,4,"duplicate mapping identity");
        // Even without files available after registration, these in-memory
        // records are retained; batch lookup cannot reopen or fall back.
        std::filesystem::remove(a_path);
        check(load_native_module_imports(imports({{"scope.alpha",9}}),{{"scope.alpha",a_path}},26,
              other,location,error,&registry)&&other.physical_reads==0&&other.specs[0].record==&first->bmi.exports[0],
              "batch reuse does not reopen BMI");
        check(!load_native_module_imports(imports({{"scope.alpha",9}}),{{"scope.alpha",a_path}},26,
              other,location,error),"standalone missing BMI still refused");
        std::ostringstream receipt;write_native_module_import_facts(receipt,plan,"source.cpp","out.o",100);
        check(receipt.str().find("\"bmiRecordsRead\":0")!=std::string::npos&&
              receipt.str().find("\"bmiRecordsBound\":2")!=std::string::npos&&
              receipt.str().find("\"batchBmiReuses\":2")!=std::string::npos,"actual serialized work separation");
        std::cout<<"NATIVE_MODULE_BATCH_REGISTRY_UNIT_PASS cases="<<passed<<'\n';
    } catch(const std::exception& e){std::cerr<<e.what()<<" FAILED\n";return 1;}
}
