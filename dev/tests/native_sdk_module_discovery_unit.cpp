// SPDX-License-Identifier: Apache-2.0
#include "driver/native_sdk_discovery.h"
#include "driver/native_sdk_module_validation.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace fs=std::filesystem;
using namespace driver;
using Bytes=std::vector<uint8_t>;
Bytes image(const fs::path& path) {
    std::ifstream file(path,std::ios::binary);
    if(!file)throw std::runtime_error("fixture read");
    return Bytes(std::istreambuf_iterator<char>(file),{});
}
void write(const fs::path& path,const Bytes& bytes) {
    std::ofstream file(path,std::ios::binary|std::ios::trunc);
    if(!file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size()))
        throw std::runtime_error("fixture write");
}
void text(const fs::path& p,const std::string& s){write(p,Bytes(s.begin(),s.end()));}
std::string read_text(const fs::path& p) {
    const auto bytes=image(p);return std::string(bytes.begin(),bytes.end());
}
std::string replace(std::string value,const std::string& from,const std::string& to) {
    const auto pos=value.find(from);if(pos==std::string::npos)throw std::runtime_error("fixture replace");
    value.replace(pos,from.size(),to);return value;
}
}
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    try {
        const auto base=fs::canonical(argv[1]), installed=fs::canonical(argv[2]);
        const auto root=base/"selected-sdk";
        const auto manifest=root/"share/cxc/sdk.json", bin=root/"bin/cxc",
            headers=root/"sysroot/usr/include", archive=root/"sysroot/usr/lib/libcxrt-minimal.a",
            module_dir=root/"sysroot/usr/lib/cxc/modules";
        fs::create_directories(manifest.parent_path());fs::create_directories(bin.parent_path());
        fs::create_directories(headers);fs::create_directories(module_dir);
        const auto source_module=installed/"sysroot/usr/lib/cxc/modules";
        const auto bmi_path=module_dir/"cx.sdk.bmi",obj_path=module_dir/"cx.sdk.obj";
        const auto bmi=image(source_module/"cx.sdk.bmi"),obj=image(source_module/"cx.sdk.obj");
        const auto modular_manifest=read_text(installed/"share/cxc/sdk.json");
        fs::create_hard_link(fs::read_symlink("/proc/self/exe"),bin);
        for(const char* name:kNativeSdkHeaderNames)
            fs::copy_file(installed/"sysroot/usr/include"/name,headers/name);
        fs::copy_file(installed/"sysroot/usr/lib/libcxrt-minimal.a",archive);
        text(manifest,modular_manifest);write(bmi_path,bmi);write(obj_path,obj);
        unsigned passed=0;
        auto check=[&](bool yes,const char* name) {
            if(!yes)throw std::runtime_error(name);++passed;std::cout<<name<<" PASS\n";
        };
        auto discover=[&](bool select=false,bool consume=false) {
            return discover_native_sdk(root.string(),"0.1.0",consume,select);
        };
        auto reject=[&](bool select,const char* needle,const char* name) {
            const auto result=discover(select);
            if(result.error.find(needle)==std::string::npos)std::cerr<<result.error<<'\n';
            check(!result.accepted()&&result.root.empty()&&result.module_bmi.empty()&&
                  result.module_object.empty()&&result.module_exports.empty()&&
                  result.error.find(needle)!=std::string::npos,name);
        };
        const auto core=discover();
        check(core.accepted()&&core.profile=="native-modular"&&core.modules_installed&&!core.modules_selected&&
              core.module_bmi_bytes==0&&core.module_object_bytes==0&&core.module_records==0,"core only modular profile deferred");
        const auto selected=discover(true);
        check(selected.accepted()&&selected.modules_selected&&selected.module_bmi==bmi_path.string()&&
              selected.module_object==obj_path.string()&&selected.module_bmi_bytes==bmi.size()&&
              selected.module_object_bytes==obj.size()&&selected.module_records==2&&selected.module_exports.size()==2,
              "selected genuine installed BMI/object");
        check(selected.path_probes==core.path_probes+6,"exact independent selected path probes");
        const auto consumed=discover(false,true);
        check(consumed.accepted()&&consumed.header_inputs.size()==kNativeSdkHeaderCount&&
              consumed.archive_image.size()==consumed.archive_bytes&&!consumed.modules_selected,
              "core consume unchanged and optional deferred");
        fs::remove(bmi_path);
        const auto missing=discover();
        check(missing.accepted()&&missing.path_probes==core.path_probes&&missing.module_bmi_bytes==0,
              "missing optional BMI not probed in core selection");
        reject(true,"module BMI is missing","selected missing BMI refused");
        fs::create_symlink(source_module/"cx.sdk.bmi",bmi_path);
        reject(true,"module BMI is missing","selected BMI symlink refused");
        fs::remove(bmi_path);write(bmi_path,bmi);
        fs::remove(obj_path);
        reject(true,"module object is missing","selected missing object refused");
        fs::create_directory(obj_path);
        reject(true,"module object is missing","selected object directory refused");
        fs::remove(obj_path);write(obj_path,obj);
        fs::rename(module_dir,base/"outside-modules");
        fs::create_directory_symlink(base/"outside-modules",module_dir);
        check(discover().accepted()&&discover().path_probes==core.path_probes,"optional ancestor never probed in core selection");
        reject(true,"module directory","selected module ancestor symlink refused");
        fs::remove(module_dir);fs::rename(base/"outside-modules",module_dir);
        text(manifest,replace(modular_manifest,"native-modular","native-minimal"));
        reject(false,"unexpected module components","minimal descriptor cannot declare modular material");
        text(manifest,replace(modular_manifest,"native-module-bmi","native-module-object"));
        reject(false,"component kind mismatch","wrong selected component kind");
        text(manifest,replace(modular_manifest,"x86_64-pc-linux-gnu","aarch64-pc-linux-gnu"));
        reject(false,"triple mismatch","wrong SDK target");
        text(manifest,modular_manifest);
        auto bad_bmi=bmi;bad_bmi.resize(7);write(bmi_path,bad_bmi);
        reject(true,"BMI byte extent","selected truncated BMI refused");
        check(discover().accepted()&&discover().path_probes==core.path_probes,"core ignores unselected malformed BMI");
        write(bmi_path,bmi);
        auto bad_object=obj;bad_object.resize(20);write(obj_path,bad_object);
        reject(true,"native SDK module:","selected truncated object refused");
        write(obj_path,obj);
        // Direct controlled typed variants: genuine originally installed
        // records are decoded and re-encoded with deliberately wrong
        // metadata; these variants are never linked or executed.
        NativeModuleBmi decoded;NativeModuleBmiWork work;std::string error;
        check(decode_native_module_bmi(bmi,decoded,work,error),"actual installed decoder");
        std::vector<NativeModuleBmiRecord> records;uint64_t count=0;
        check(validate_native_sdk_module(bmi,obj,records,count,error)&&records==decoded.exports&&count==2,
              "actual installed typed/physical validator");
        auto malformed=[&](NativeModuleBmi variant,const char* reason,const char* name) {
            Bytes bytes;NativeModuleBmiWork written;
            if(!encode_native_module_bmi(variant,bytes,written,error))throw std::runtime_error(error);
            check(!validate_native_sdk_module(bytes,obj,records,count,error)&&records.empty()&&count==0&&
                  error.find(reason)!=std::string::npos,name);
        };
        auto wrong=decoded;wrong.module="cx.other";malformed(wrong,"identity","genuine wrong module name refused");
        wrong=decoded;wrong.edition=26;malformed(wrong,"edition","genuine wrong module edition refused");
        wrong=decoded;wrong.exports[0].parameters={3,1};malformed(wrong,"typed signature","genuine wrong typed parameter refused");
        wrong=decoded;wrong.exports[0].is_noexcept=false;malformed(wrong,"typed signature","genuine wrong noexcept refused");
        bad_object=obj;bad_object[16]=2;bad_object[17]=0;
        check(!validate_native_sdk_module(bmi,bad_object,records,count,error)&&records.empty()&&count==0,
              "wrong actual object kind refused before any use");
        check(discover(true).accepted(),"restored exact module accepted");
        std::cout<<"NATIVE_SDK_MODULE_DISCOVERY_UNIT_PASS cases="<<passed<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<" FAILED\n";return 1;}
}
