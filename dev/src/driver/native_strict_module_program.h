// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_module_batch_registry.h"
#include "driver/native_module_import.h"
#include "support/path_identity.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string_view>
namespace driver {
struct NativeStrictModuleUnit {
    bool provider=false;
    std::string source,module;
    std::vector<std::string> imports;
    uint64_t records=0,bytes=0,bindings=0,calls=0,reuses=0;
};
struct NativeStrictModuleProgram {
    std::vector<NativeStrictModuleUnit> units;
    std::map<std::string,std::string> sources_by_module;
    NativeModuleBatchRegistry registry;
    uint64_t manifest_bytes=0,providers=0,bindings=0,calls=0,reuses=0;
    NativeStrictModuleUnit* unit(const std::string& source) {
        for(auto& u:units)if(u.source==source)return &u;
        return nullptr;
    }
};
inline std::vector<std::string> strict_module_fields(std::string_view text,char sep) {
    std::vector<std::string> result;
    for(size_t at=0;;) {
        auto end=text.find(sep,at);
        result.emplace_back(text.substr(at,end==std::string_view::npos?end:end-at));
        if(end==std::string_view::npos)return result;
        at=end+1;
    }
}
inline bool read_strict_module_program(const std::string& manifest,
    const std::vector<std::string>& outputs,NativeStrictModuleProgram& result,std::string& error) {
    namespace fs=std::filesystem;
    auto fail=[&](std::string reason){error=std::move(reason);return false;};
    if(!result.units.empty()||outputs.size()!=3)return fail("invalid Strict module program request state");
    std::set<std::string> paths;
    std::set<path_identity::Key> identities;
    auto safe_path=[&](const std::string& name,bool input) {
        if(name.empty()||name.size()>4096)return false;
        for(unsigned char ch:name)if(ch<32||ch>=127)return false; // exact portable ASCII profile
        fs::path p(name);std::error_code ec;
        if(!p.is_absolute()||p.lexically_normal()!=p||p.filename().empty())return false;
        if(fs::canonical(p.parent_path(),ec)!=p.parent_path()||ec)return false;
        const auto type=fs::symlink_status(p,ec);
        const bool missing=ec==std::errc::no_such_file_or_directory||(!ec&&type.type()==fs::file_type::not_found);
        if(input&&missing)return false;
        if(!missing&&(ec||!fs::is_regular_file(type)))return false;
        if(!paths.insert(name).second)return false;
        if(!missing) {
            path_identity::Key key;
            if(!path_identity::read(name,key)||!identities.insert(key).second)return false;
        }
        return true;
    };
    if(!safe_path(manifest,true))return fail("Strict module program manifest must be a regular absolute file");
    for(const auto& out:outputs)if(!safe_path(out,false))return fail("Strict module program outputs must be distinct regular absolute files");
    std::ifstream stream(manifest,std::ios::binary);
    std::string text(256*1024+1,'\0');
    stream.read(text.data(),static_cast<std::streamsize>(text.size()));
    auto bytes=static_cast<size_t>(stream.gcount());
    if(stream.bad()||!stream.eof()||bytes>256*1024)return fail("Strict module program manifest byte budget exceeded or unreadable");
    text.resize(bytes);
    auto lines=strict_module_fields(text,'\n');
    if(!lines.empty()&&lines.back().empty())lines.pop_back();
    if(lines.size()<3||lines.size()>33||lines.front()!="cxc-native-strict-module-program/1")
        return fail("invalid Strict module program header or unit budget (2-32)");
    std::vector<NativeStrictModuleUnit> providers,importers;
    std::map<std::string,std::string> modules;
    std::set<std::string> used;
    for(size_t i=1;i<lines.size();++i) {
        auto fields=strict_module_fields(lines[i],'\t');
        if(fields.size()!=3)return fail("invalid Strict module program row");
        NativeStrictModuleUnit u;
        if(fields[0]=="provider") {
            u.provider=true;u.module=fields[1];u.source=fields[2];
            if(!native_module_name(u.module)||!modules.emplace(u.module,u.source).second)
                return fail("invalid or duplicate Strict module program provider");
        } else if(fields[0]=="importer") {
            u.source=fields[1];u.imports=strict_module_fields(fields[2],',');
            std::set<std::string> local;
            for(const auto& name:u.imports)
                if(!native_module_name(name)||!local.insert(name).second)
                    return fail("invalid or duplicate Strict module program import");
            if(local.empty()||local.size()>32)return fail("Strict module program import budget exceeded");
            used.insert(local.begin(),local.end());
        } else return fail("invalid Strict module program unit role");
        const auto ext=fs::path(u.source).extension();
        if((ext!=".cpp"&&ext!=".cc"&&ext!=".cxx"&&ext!=".cppm"&&ext!=".ixx"&&ext!=".mpp")||
           !safe_path(u.source,true))
            return fail("Strict module program sources must be distinct regular absolute C++ files");
        if(u.provider)providers.push_back(std::move(u));else importers.push_back(std::move(u));
    }
    if(providers.empty()||importers.empty())return fail("Strict module program requires providers and importers");
    for(const auto& name:used)if(!modules.count(name))return fail("unknown Strict module program provider "+name);
    for(const auto& [name,_]:modules)if(!used.count(name))return fail("unused Strict module program provider "+name);
    result.manifest_bytes=bytes;result.providers=providers.size();result.sources_by_module=std::move(modules);
    for(auto& u:providers)result.units.push_back(std::move(u));
    for(auto& u:importers)result.units.push_back(std::move(u));
    return true;
}
}
