// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_module_batch_registry.h"
#include "driver/native_module_import.h"
#include "support/path_identity.h"
#include "support/file_bytes.h"
#include <filesystem>
#include <map>
#include <set>
#include <string>
namespace driver {
struct NativeStrictModuleUnit {
    bool provider=false,support=false;
    std::string source,module,package;
    std::vector<std::string> imports;
    uint64_t records=0,bytes=0,bindings=0,calls=0,reuses=0;
    uint64_t support_bindings=0,support_calls=0,support_functions=0;
};
struct NativeStrictModuleProgram {
    std::vector<NativeStrictModuleUnit> units;
    std::map<std::string,std::string> sources_by_module;
    NativeModuleBatchRegistry registry;
    uint64_t manifest_bytes=0,providers=0,bindings=0,calls=0,reuses=0;
    uint64_t provider_import_edges=0,provider_import_calls=0;
    bool source_groups=false;
    uint64_t support_units=0,support_bindings=0,support_calls=0;
    std::set<size_t> used_support_units;
    NativeStrictModuleUnit* unit(const std::string& source) {
        for(auto& u:units)if(u.source==source)return &u;
        return nullptr;
    }
};
inline std::vector<std::string> strict_module_fields(const std::string& text,char sep) {
    std::vector<std::string> result;
    for(size_t at=0;;) {
        auto end=text.find(sep,at);
        result.push_back(text.substr(at,end==std::string::npos?end:end-at));
        if(end==std::string::npos)return result;
        at=end+1;
    }
}
inline bool read_strict_module_program(const std::string& manifest,
    const std::vector<std::string>& outputs,NativeStrictModuleProgram& result,std::string& error) {
    namespace fs=std::filesystem;
    auto fail=[&](std::string reason){error=std::move(reason);return false;};
    if(!result.units.empty()||outputs.size()!=3)return fail("invalid Strict module program request state");
    std::set<std::string> paths;
    struct IdentityLess {
        bool operator()(const path_identity::Key& a,const path_identity::Key& b) const {
            return a.first<b.first||(a.first==b.first&&a.second<b.second);
        }
    };
    std::set<path_identity::Key,IdentityLess> identities;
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
    cxc::support::file_bytes::Owner stream(manifest.c_str(),"rb");
    if(!stream)return fail("Strict module program manifest byte budget exceeded or unreadable");
    std::string text(256*1024+1,'\0');
    const auto bytes=std::fread(text.data(),1,text.size(),stream.get());
    if(bytes==text.size()||std::ferror(stream.get())||!std::feof(stream.get())||!stream.close())
        return fail("Strict module program manifest byte budget exceeded or unreadable");
    text.resize(bytes);
    auto lines=strict_module_fields(text,'\n');
    if(!lines.empty()&&lines.back().empty())lines.pop_back();
    if(lines.size()<3||lines.size()>33||(lines.front()!="cxc-native-strict-module-program/1"&&
       lines.front()!="cxc-native-strict-module-program/2"))
        return fail("invalid Strict module program header or unit budget (2-32)");
    const bool groups=lines.front()=="cxc-native-strict-module-program/2";
    auto package_name=[](const std::string& name) {
        if(name.empty()||name.size()>128)return false;
        for(unsigned char c:name)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))return false;
        return name!="."&&name!="..";
    };
    std::vector<NativeStrictModuleUnit> providers,importers,supports;
    std::map<std::string,std::string> modules;
    std::set<std::string> used,provider_packages,importer_packages;
    for(size_t i=1;i<lines.size();++i) {
        auto fields=strict_module_fields(lines[i],'\t');
        NativeStrictModuleUnit u;
        if(groups) {
            if(fields.size()==3&&fields[0]=="support") {
                u.support=true;u.package=fields[1];u.source=fields[2];
            } else if(fields.size()==5&&fields[0]=="provider") {
                u.provider=true;u.package=fields[1];u.module=fields[2];u.source=fields[3];
                if(fields[4]!="-")u.imports=strict_module_fields(fields[4],',');
                provider_packages.insert(u.package);
            } else if(fields.size()==4&&fields[0]=="importer") {
                u.package=fields[1];u.source=fields[2];u.imports=strict_module_fields(fields[3],',');
                importer_packages.insert(u.package);
            } else return fail("invalid Strict module source group row");
            if(!package_name(u.package))return fail("invalid Strict module source group package identity");
        } else {
            if(fields.size()<3||fields.size()>4)return fail("invalid Strict module program row");
            if(fields[0]=="provider") {
                u.provider=true;u.module=fields[1];u.source=fields[2];
                if(fields.size()==4)u.imports=strict_module_fields(fields[3],',');
            } else if(fields[0]=="importer"&&fields.size()==3) {
                u.source=fields[1];u.imports=strict_module_fields(fields[2],',');
            } else return fail("invalid Strict module program unit role");
        }
        if(u.provider&&(!native_module_name(u.module)||!modules.emplace(u.module,u.source).second))
            return fail("invalid or duplicate Strict module program provider");
        std::set<std::string> local;
        for(const auto& name:u.imports)
            if(!native_module_name(name)||!local.insert(name).second)
                return fail("invalid or duplicate Strict module program import");
        if(local.size()>32||(!u.provider&&!u.support&&local.empty()))return fail("Strict module program import budget exceeded");
        used.insert(local.begin(),local.end());
        const auto ext=fs::path(u.source).extension();
        if((ext!=".cpp"&&ext!=".cc"&&ext!=".cxx"&&ext!=".cppm"&&ext!=".ixx"&&ext!=".mpp")||
           !safe_path(u.source,true))
            return fail("Strict module program sources must be distinct regular absolute C++ files");
        if(u.support) {
            if(ext!=".cpp"&&ext!=".cc"&&ext!=".cxx")return fail("Strict module support requires an ordinary C++ source");
            supports.push_back(std::move(u));
        } else if(u.provider)providers.push_back(std::move(u));else importers.push_back(std::move(u));
    }
    if(providers.empty()||importers.empty())return fail("Strict module program requires providers and importers");
    if(groups) {
        if(supports.empty())return fail("Strict module source groups require actual support sources");
        for(const auto& u:supports)if(!provider_packages.count(u.package))
            return fail("Strict module support has no selected provider package "+u.package);
        for(const auto& name:importer_packages)if(provider_packages.count(name))
            return fail("Strict module source group importer and provider package identities overlap");
    }
    for(const auto& name:used)if(!modules.count(name))return fail("unknown Strict module program provider "+name);
    for(const auto& [name,_]:modules)if(!used.count(name))return fail("unused Strict module program provider "+name);
    // Real selected provider graph. Ordering inputs by their actual
    // explicit dependencies permits only prior source summaries at binding.
    std::map<std::string,size_t> indices;
    for(size_t i=0;i<providers.size();++i)indices.emplace(providers[i].module,i);
    std::vector<size_t> needs(providers.size());
    std::vector<std::vector<size_t>> dependents(providers.size());
    for(size_t i=0;i<providers.size();++i)
        for(const auto& name:providers[i].imports) {
            ++needs[i];dependents.at(indices.at(name)).push_back(i);
        }
    // Each provider becomes ready once. Its FIFO position is its final index.
    std::vector<size_t> order;
    order.reserve(providers.size());
    for(size_t i=0;i<needs.size();++i)if(!needs[i])order.push_back(i);
    for(size_t cursor=0;cursor<order.size();++cursor) {
        const auto i=order[cursor];
        for(const auto next:dependents[i])if(--needs[next]==0)order.push_back(next);
    }
    if(order.size()!=providers.size())return fail("cycle in selected Strict module provider graph");
    result.manifest_bytes=bytes;result.providers=providers.size();result.sources_by_module=std::move(modules);
    result.source_groups=groups;result.support_units=supports.size();
    for(auto& u:supports)result.units.push_back(std::move(u));
    for(const auto i:order)result.units.push_back(std::move(providers[i]));
    for(auto& u:importers)result.units.push_back(std::move(u));
    return true;
}
}
