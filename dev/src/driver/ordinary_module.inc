// SPDX-License-Identifier: Apache-2.0
#include "support/content_sha256.h"
#include <fstream>
#include <map>
#include <set>
#include <string_view>

namespace driver {
namespace {
using Interface=sema::OrdinaryModuleInterface;
constexpr char ordinary_magic[]="CXOBMI01";
constexpr uint32_t digest_length=32;
bool ordinary_text(const std::string& text) {
    return !text.empty() && text.size()<=16384 &&
        std::none_of(text.begin(),text.end(),[](unsigned char c){return c<32||c==127;});
}
bool encode_ordinary(const OrdinaryModuleAction& action,std::vector<uint8_t>& image) {
    Writer w;
    for(uint32_t i=0;i<8;++i)w.byte(ordinary_magic[i]);
    w.word(linux_x64_sysv);w.word(action.edition);w.word(action.exceptions?1:0);
    w.word(static_cast<uint32_t>(action.units.size()));
    for(const auto& u:action.units) {
        if(!native_module_name(u.module)||!ordinary_text(u.source)||u.digest.size()!=64||u.exports.empty()||
           u.exports.size()>16384||u.imports.size()>kNativeModuleImportLimit)return false;
        w.string(u.module);w.string(u.source);w.string(u.digest);
        w.word(static_cast<uint32_t>(u.imports.size()));
        for(const auto& dep:u.imports){w.string(dep.name);w.byte(dep.reexport?1:0);}
        w.word(static_cast<uint32_t>(u.exports.size()));
        for(const auto& e:u.exports) {
            if(!ordinary_text(e.name)||!ordinary_text(e.kind)||!ordinary_text(e.type)||!ordinary_text(e.file)||
               !e.line||!e.column)return false;
            w.string(e.name);w.string(e.kind);w.string(e.type);w.string(e.file);
            w.word(e.line);w.word(e.column);
            if(!w.good)return false;
        }
    }
    uint8_t digest[digest_length];
    cxc::content_identity::sha256_bytes(w.v.data(),w.v.size(),digest);
    for(auto b:digest)w.byte(b);
    if(!w.good)return false;
    image=std::move(w.v);
    return true;
}
bool decode_ordinary(const std::vector<uint8_t>& bytes,uint32_t language,bool exceptions,
                     std::vector<Interface>& units) {
    if(bytes.size()<24+digest_length||bytes.size()>kNativeModuleBmiByteLimit)return false;
    const size_t body=bytes.size()-digest_length;
    uint8_t digest[digest_length];
    cxc::content_identity::sha256_bytes(bytes.data(),body,digest);
    if(!std::equal(digest,digest+digest_length,bytes.begin()+body))return false;
    Reader r{bytes};
    for(unsigned i=0;i<8;++i)if(r.byte()!=ordinary_magic[i])return false;
    if(r.word()!=linux_x64_sysv||r.word()!=language||r.word()!=unsigned(exceptions))return false;
    auto count=r.word();
    if(!count||count>syntax::OrdinaryModuleGraph::max_units)return false;
    std::map<std::string,size_t> prior;
    std::set<std::string> needed;
    auto field=[&](){
        const auto n=r.word();
        if(!r.good||r.pos>body||n>16384||n>body-r.pos){r.good=false;return std::string();}
        std::string value(reinterpret_cast<const char*>(bytes.data()+r.pos),n);r.pos+=n;
        if(!ordinary_text(value))r.good=false;
        return value;
    };
    for(unsigned i=0;i<count;++i) {
        Interface unit;
        unit.module=r.string();unit.source=field();unit.digest=r.string();
        if(!native_module_name(unit.module)||!r.good||unit.digest.size()!=64||prior.count(unit.module))return false;
        auto inputs=r.word();
        if(inputs>kNativeModuleImportLimit)return false;
        std::set<std::string> seen;
        for(unsigned n=0;n<inputs;++n) {
            auto name=r.string();auto exported=r.byte();
            if(exported>1||!prior.count(name)||!seen.insert(name).second)return false;
            needed.insert(name);
            unit.imports.push_back({std::move(name),exported!=0});
        }
        auto records=r.word();
        if(!r.good||!records||records>16384)return false;
        for(unsigned n=0;n<records;++n) {
            sema::OrdinaryModuleExport e{field(),field(),field(),field(),r.word(),r.word()};
            if(!r.good||!e.line||!e.column)return false;
            unit.exports.push_back(std::move(e));
        }
        prior.emplace(unit.module,i);
        units.push_back(std::move(unit));
    }
    return r.good&&r.pos==body&&needed.size()+1==prior.size();
}
void ordinary_quote(std::ostream& o,const std::string& text) {
    constexpr char hex[]="0123456789abcdef";
    o.put('"');
    for(unsigned char c:text) {
        if(c=='"'||c=='\\'){o.put('\\');o.put(char(c));}
        else if(c<32)o<<"\\u00"<<hex[c>>4]<<hex[c&15];
        else o.put(char(c));
    }
    o.put('"');
}
}

bool OrdinaryModuleAction::load(const std::vector<NativeModuleImportMapping>& mappings,
        syntax::OrdinaryModuleGraph& graph,const std::string& module,const std::string& source,
        NativeTuDependencyFacts* facts,std::string& error) {
    std::map<std::string,size_t> seen;
    uint64_t total=0;
    for(const auto& mapping:mappings) {
        std::vector<uint8_t> bytes;
        if(!read_module_image(mapping.path,bytes,error,kNativeModuleImportBytes-total,facts))return false;
        std::vector<Interface> chain;
        if(!decode_ordinary(bytes,edition,exceptions,chain)||chain.back().module!=mapping.name) {
            error="invalid ordinary module BMI, target, dialect or requested identity";return false;
        }
        total+=bytes.size();
        selected.push_back({mapping.name,mapping.path,bytes.size(),chain.back().exports.size()});
        for(auto& dep:chain) {
            auto entry=seen.emplace(dep.module,units.size());
            if(!entry.second) {
                if(units[entry.first->second]!=dep){error="ordinary module graph contains conflicting interfaces";return false;}
                continue;
            }
            if(dep.module==module||dep.source==source||units.size()+1>=syntax::OrdinaryModuleGraph::max_units) {
                error="ordinary module cycle, duplicate source or oversized graph";return false;
            }
            graph.units.push_back({dep.module,dep.source,dep.digest});
            units.push_back(std::move(dep));
        }
    }
    graph.units.push_back({module,source,{}});
    return true;
}

bool OrdinaryModuleAction::check(const std::vector<Interface>& actual,std::string& error) {
    if(actual.size()!=units.size()+1){error="incomplete ordinary module analysis";return false;}
    for(size_t i=0;i<units.size();++i)if(actual[i]!=units[i]) {
        error="ordinary module exported binding or reachable interface differs: "+units[i].module;return false;
    }
    const auto& local=actual.back();
    if(local.imports.size()!=selected.size()){
        error="ordinary source imports and explicit BMI mappings differ";return false;
    }
    for(const auto& edge:local.imports)
        if(std::none_of(selected.begin(),selected.end(),[&](const auto& x){return x.name==edge.name;})){
            error="missing direct ordinary BMI mapping for "+edge.name;return false;
        }
    units.push_back(local);return true;
}
bool OrdinaryModuleAction::publish(const std::string& stage,const std::string& bmi,const std::string& facts,
        const std::string& object,uint64_t object_bytes,std::string& error) {
    if(units.empty()||!object_bytes){error="ordinary module lacks a typed source or actual object";return false;}
    const auto& unit=units.back();
    const bool provider=!unit.module.empty();
    std::vector<uint8_t> image;
    if(provider) {
        if(!encode_ordinary(*this,image)){error="ordinary typed BMI exceeds its encoding contract";return false;}
        std::ofstream out(stage,std::ios::binary);
        out.write(reinterpret_cast<const char*>(image.data()),image.size());out.close();
        if(!out){error="cannot stage ordinary module BMI";return false;}
        std::vector<uint8_t> observed;
        std::vector<Interface> decoded;
        if(!read_module_image(stage,observed,error,kNativeModuleBmiByteLimit,nullptr) ||
           image!=observed||!decode_ordinary(observed,edition,exceptions,decoded)||decoded!=units){
            error="ordinary module BMI failed physical and semantic read-back";return false;
        }
    }
    std::ofstream o(facts,std::ios::binary);
    auto quote=[&](const std::string& s){ordinary_quote(o,s);};
    o<<R"({"schema":"cxc.native-ordinary-module.v1","scope":"native-ordinary-module-v1","kind":)";
    quote(provider?"provider":"importer");
    o<<R"(,"accepted":true,"validatedBmi":true,"target":"linux-x64","cxxEdition":)"<<edition;
    o<<R"(,"source":)";quote(unit.source);
    o<<R"(,"object":)";quote(object);
    o<<R"(,"objectBytes":)"<<object_bytes<<R"(,"module":)";quote(unit.module);
    o<<R"(,"bmi":)";quote(bmi);
    o<<R"(,"bmiBytes":)"<<image.size()<<R"(,"exportedNames":)"<<unit.exports.size()<<R"(,"exports":[)";
    bool first=true;
    for(const auto& e:unit.exports) {
        if(!first)o<<',';
        first=false;
        o<<R"({"name":)";quote(e.name);o<<R"(,"kind":)";quote(e.kind);
        o<<R"(,"type":)";quote(e.type);o<<R"(,"file":)";quote(e.file);
        o<<R"(,"line":)"<<e.line<<R"(,"column":)"<<e.column<<'}';
    }
    o<<R"(],"imports":[)";first=true;
    for(const auto& e:unit.imports) {
        const auto m=std::find_if(selected.begin(),selected.end(),[&](const auto& x){return x.name==e.name;});
        if(m==selected.end()){error="ordinary module lost a selected BMI";return false;}
        if(!first)o<<',';
        first=false;
        o<<R"({"name":)";quote(m->name);o<<R"(,"bmi":)";quote(m->path);
        o<<R"(,"bmiBytes":)"<<m->bytes<<R"(,"reexport":)"<<(e.reexport?"true":"false");
        o<<R"(,"exportedNames":)"<<m->exports<<'}';
    }
    o<<"]}\n";o.close();
    if(!o){error="cannot stage ordinary module facts";return false;}
    return true;
}
}
