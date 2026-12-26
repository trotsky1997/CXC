// SPDX-License-Identifier: Apache-2.0
#include "driver/native_module_batch.h"
#include "driver/native_module_bmi.h"
#include "support/path_identity.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <ostream>
#include <set>
#include <string_view>
namespace driver {
namespace {
namespace fs=std::filesystem;
bool path_text(std::string_view s) {
    if(s.empty()||s.size()>4096)return false;
    for(size_t i=0;i<s.size();) {
        unsigned char c=s[i++];
        if(c<32||c==127)return false;
        if(c<128)continue;
        unsigned n=c>=0xf0&&c<=0xf4?3:c>=0xe0&&c<=0xef?2:c>=0xc2&&c<=0xdf?1:0;
        if(!n||n>s.size()-i)return false;
        const unsigned char first=s[i];
        if((c==0xe0&&first<0xa0)||(c==0xed&&first>=0xa0)||(c==0xf0&&first<0x90)||(c==0xf4&&first>=0x90))return false;
        for(unsigned j=0;j<n;++j)if((static_cast<unsigned char>(s[i++])&0xc0)!=0x80)return false;
    }
    return true;
}
std::vector<std::string> split(std::string_view text,char separator) {
    std::vector<std::string> fields;
    for(size_t begin=0;;) {
        const auto end=text.find(separator,begin);
        fields.emplace_back(text.substr(begin,end==std::string_view::npos?end:end-begin));
        if(end==std::string_view::npos)break;
        begin=end+1;
    }
    return fields;
}
void quote(std::ostream& o,const std::string& s) {
    o.put('"');
    for(unsigned char c:s) {
        if(c=='"'||c=='\\')o.put('\\');
        o.put(char(c));
    }
    o.put('"');
}
}
bool read_native_module_batch(const std::string& manifest,const std::string& facts,
    NativeModuleBatch& out,std::string& error) {
    out={};error.clear();
    auto fail=[&](std::string e){out={};error=std::move(e);return false;};
    std::set<std::string> paths;
    std::set<path_identity::Key> identities;
    auto path=[&](const std::string& name,bool input) {
        ++out.path_checks;
        if(!path_text(name))return false;
        std::error_code ec;
        fs::path p(name);
        if(!p.is_absolute()||p.lexically_normal()!=p||p.filename().empty())return false;
        auto parent=fs::canonical(p.parent_path(),ec);
        if(ec||parent!=p.parent_path())return false;
        auto type=fs::symlink_status(p,ec);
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
    if(!path(manifest,true)||!path(facts,false))
        return fail("native module batch manifest and facts paths must be distinct ordinary absolute files");
    std::ifstream stream(manifest,std::ios::binary);
    if(!stream)return fail("cannot read native module batch manifest");
    std::string text(kNativeModuleBatchManifestLimit+1,'\0');
    stream.read(text.data(),static_cast<std::streamsize>(text.size()));
    const auto n=static_cast<size_t>(stream.gcount());
    if(stream.bad()||!stream.eof()||n>kNativeModuleBatchManifestLimit)
        return fail("native module batch manifest byte budget exceeded or unreadable");
    text.resize(n);out.manifest_bytes=n;
    auto lines=split(text,'\n');
    if(!lines.empty()&&lines.back().empty())lines.pop_back();
    if(lines.empty()||lines.front()!="cxc-native-module-batch/1"||
       lines.size()<3||lines.size()>kNativeModuleBatchUnitLimit+1)
        return fail("invalid native module batch manifest header or unit budget (2-32)");
    std::vector<NativeModuleBatchUnit> providers,importers;
    std::set<std::string> names,used;
    for(size_t line=1;line<lines.size();++line) {
        auto f=split(lines[line],'\t');
        NativeModuleBatchUnit u;
        if(f.size()==7&&f[0]=="provider") {
            u.provider=true;u.module=f[1];u.source=f[2];u.object=f[3];u.bmi=f[4];u.facts=f[5];u.safety=f[6];
            if(!native_module_name(u.module)||!names.insert(u.module).second)
                return fail("invalid or duplicate native module batch provider name");
            if(!path(u.source,true)||!path(u.object,false)||!path(u.bmi,false)||!path(u.facts,false)||!path(u.safety,false))
                return fail("native module batch input/output paths must be distinct ordinary absolute files");
            providers.push_back(std::move(u));
        } else if(f.size()==5&&f[0]=="importer") {
            u.source=f[1];u.object=f[2];u.facts=f[3];u.imports=split(f[4],',');
            if(u.imports.empty()||u.imports.size()>kNativeModuleBatchUnitLimit)
                return fail("native module batch importer mapping budget exceeded");
            std::set<std::string> unique;
            for(const auto& name:u.imports) {
                if(!native_module_name(name)||!unique.insert(name).second)
                    return fail("invalid or duplicate native module batch importer mapping");
                used.insert(name);
            }
            if(!path(u.source,true)||!path(u.object,false)||!path(u.facts,false))
                return fail("native module batch input/output paths must be distinct ordinary absolute files");
            importers.push_back(std::move(u));
        } else return fail("invalid native module batch row "+std::to_string(line+1));
    }
    if(providers.empty()||importers.empty())return fail("native module batch requires providers and importers");
    for(const auto& name:used)if(!names.count(name))return fail("unknown native module batch provider "+name);
    for(const auto& name:names)if(!used.count(name))return fail("unused native module batch provider "+name);
    out.providers=providers.size();
    for(auto& u:providers)out.units.push_back(std::move(u));
    for(auto& u:importers)out.units.push_back(std::move(u));
    return true;
}
void write_native_module_batch_facts(std::ostream& o,const NativeModuleBatch& b,
    uint32_t edition,uint64_t actual_reads,uint64_t actual_records,uint64_t actual_bytes,uint64_t elapsed_ns) {
    uint64_t objects=0,bmi_writes=0,bmi_records=0,bmi_bytes=0,bmi_reuses=0,
        requests=0,module_reuses=0,bindings=0,calls=0;
    for(const auto& u:b.units) {
        objects+=u.object_bytes;
        if(u.provider){++bmi_writes;bmi_records+=u.exports;bmi_bytes+=u.bmi_bytes;}
        else {bmi_reuses+=u.bmi_reuses;requests+=u.import_requests;module_reuses+=u.module_reuses;
            bindings+=u.typed_bindings;calls+=u.imported_calls;}
    }
    o<<"{\"schema\":\"cxc.native-module-batch.v1\",\"scope\":\"native-module-batch-v1\",\"accepted\":true,"
        "\"target\":\"linux-x64\",\"safety\":\"ordinary-native\",\"bodySafety\":\"unproved\","
        "\"validatedObjects\":true,\"validatedBmis\":true,\"cxxEdition\":"<<edition
        <<",\"providerUnits\":"<<b.providers<<",\"importerUnits\":"<<b.units.size()-b.providers
        <<",\"unitsCompiled\":"<<b.units.size()<<",\"manifestBytes\":"<<b.manifest_bytes<<",\"pathChecks\":"<<b.path_checks
        <<",\"bmiWrites\":"<<bmi_writes<<",\"bmiWriteRecords\":"<<bmi_records<<",\"bmiBytesWritten\":"<<bmi_bytes
        <<",\"bmiReads\":"<<actual_reads<<",\"bmiReadRecords\":"<<actual_records<<",\"bmiBytesRead\":"<<actual_bytes
        <<",\"bmiReuses\":"<<bmi_reuses<<",\"importRequests\":"<<requests<<",\"moduleReuses\":"<<module_reuses
        <<",\"typedBindings\":"<<bindings<<",\"importedCalls\":"<<calls<<",\"objectBytes\":"<<objects
        <<",\"elapsedNs\":"<<elapsed_ns<<",\"units\":[";
    bool first=true;
    for(const auto& u:b.units) {
        if(!first)o<<',';first=false;
        o<<"{\"kind\":\""<<(u.provider?"provider":"importer")<<"\",\"source\":";quote(o,u.source);
        o<<",\"object\":";quote(o,u.object);o<<",\"facts\":";quote(o,u.facts);
        o<<",\"objectBytes\":"<<u.object_bytes<<",\"elapsedNs\":"<<u.elapsed_ns;
        if(u.provider) {
            o<<",\"module\":";quote(o,u.module);o<<",\"bmi\":";quote(o,u.bmi);
            o<<",\"safetyReport\":";quote(o,u.safety);
            o<<",\"bmiBytes\":"<<u.bmi_bytes<<",\"exportedFunctions\":"<<u.exports;
        } else {
            o<<",\"imports\":[";bool sep=false;
            for(const auto& name:u.imports){if(sep)o<<',';sep=true;quote(o,name);}
            o<<"],\"importRequests\":"<<u.import_requests<<",\"bmiReuses\":"<<u.bmi_reuses
                <<",\"typedBindings\":"<<u.typed_bindings<<",\"importedCalls\":"<<u.imported_calls;
        }
        o<<",\"dependencyFacts\":";
        if(!u.dependency_facts.write(o)){o.setstate(std::ios::failbit);return;}
        o<<'}';
    }
    o<<"]}\n";
}
}
