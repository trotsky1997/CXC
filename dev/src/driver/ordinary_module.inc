// SPDX-License-Identifier: Apache-2.0
#include "support/content_sha256.h"
#include "support/file_bytes.h"
#include <sstream>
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

namespace {
std::string private_digest(const uint8_t* data,size_t length) {
    uint8_t hash[32];
    cxc::content_identity::sha256_bytes(data,length,hash);
    std::string out;
    constexpr char hex[]="0123456789abcdef";
    for(const auto b:hash){out+=hex[b>>4];out+=hex[b&15];}
    return out;
}
std::string private_digest(const std::string& data) {
    return private_digest(reinterpret_cast<const uint8_t*>(data.data()),data.size());
}

void private_word(std::string& data,uint64_t x) {
    for(unsigned i=0;i<8;++i)data+=static_cast<char>(x>>(8*i));
}

bool private_tokens(const syntax::TokenRun& run,OrdinaryPrivateSnapshot& state) {
    std::string data;
    bool masked=false;
    const auto& p=state.proof;
    for(uint32_t i=0;i<run.size;++i) {
        const auto& t=run.tokens[i];
        if(data.size()+t.spelling.length+32>(32u<<20))return false;
        data+=static_cast<char>(t.kind);
        data+=static_cast<char>(t.flags);
        if(t.kind==syntax::ParseTokenKind::Simple)private_word(data,static_cast<uint32_t>(t.simple));
        private_word(data,t.location);
        private_word(data,t.spelling.length);
        if(t.location!=p.literal_location) {
            data.append(t.spelling.text,t.spelling.length);
        } else {
            if(masked||t.kind!=syntax::ParseTokenKind::Literal||t.flags||
               p.literal.size()!=t.spelling.length||p.literal.compare(0,p.literal.size(),t.spelling.text,t.spelling.length))
                return false;
            masked=true;
            for(size_t j=0;j<p.literal.size();++j)data+='\0';
        }
    }
    state.tokens=private_digest(data);
    return masked;
}

// Validate the whole physical source against the original read. The edited
// bytes must be in that very image, directly after a physically written
// return keyword. Neither #line nor a macro expansion grants such a match.
bool private_image(OrdinaryPrivateSnapshot& state) {
    const auto& p=state.proof;
    std::vector<uint8_t> bytes;
    using namespace cxc::support::file_bytes;
    if(read(state.source.c_str(),bytes,4u<<20)!=Status::ok||bytes.empty()||
       p.offset+p.literal.size()>bytes.size()||private_digest(bytes.data(),bytes.size())!=state.raw)return false;
    for(size_t i=p.after_return;i<p.offset;++i)if(bytes[i]!=' '&&bytes[i]!='\t')return false;
    for(size_t j=0;j<p.literal.size();++j) {
        auto& b=bytes[p.offset+j];
        if(b!=static_cast<uint8_t>(p.literal[j]))return false;
        b=0;
    }
    state.masked=private_digest(bytes.data(),bytes.size());
    return true;
}

// All associated input paths must be accounted for. A regenerated selected
// BMI may change its inode. Its complete decoded graph is checked instead.
// A changed source accessible as a header or through a second name fails.
bool private_closure(const OrdinaryModuleAction& action,const syntax::OrdinaryModuleGraph& graph,
                     const NativeTuDependencyFacts& facts,OrdinaryPrivateSnapshot& state) {
    const auto& p=state.proof;
    if(!facts.cacheable()||facts.resource_embed||p.unit>=action.units.size())return false;
    state.source=graph.units[p.unit].source;
    std::set<std::string> paths;
    for(const auto& source:graph.units) {
        if(source.source==state.source && &source!=&graph.units[p.unit])return false;
        paths.insert(source.source);
        for(const auto& h:source.headers) {
            if(h==state.source)return false;
            paths.insert(h);
        }
    }
    std::string data;
    for(const auto& path:paths) {
        uint64_t device=0,inode=0;
        std::string hash;
        if(!facts.observed_identity(path,device,inode,hash))return false;
        private_word(data,path.size());data+=path;
        private_word(data,device);private_word(data,inode);
        if(path==state.source) {
            if(device!=p.device||inode!=p.inode)return false;
            state.raw=hash;
        } else {
            if(device==p.device&&inode==p.inode)return false;
            data+=hash;
        }
    }
    for(const auto& item:action.selected) {
        uint64_t device=0,inode=0;
        std::string digest;
        if(!paths.insert(item.path).second||!facts.observed_identity(item.path,device,inode,digest)||
           (device==p.device&&inode==p.inode))return false;
    }
    if(paths.size()!=facts.counts().inputs||state.raw.empty()||!private_image(state)||
       !private_tokens(graph.units[p.unit].parser_tokens,state))return false;
    private_word(data,facts.probe_attempts);
    state.inputs=private_digest(data);
    std::ostringstream report;
    if(!facts.write_analysis(report))return false;
    const auto observations=report.str();
    const auto boundary=observations.find("],\"includeProbes\":[");
    if(boundary==std::string::npos)return false;
    state.probes=private_digest(observations.substr(boundary));
    state.interfaces=action.units;
    // Only the checked unit's digest contains the changed spelling.
    // Preserve the interface, all imports, reexports and every other digest.
    state.interfaces[p.unit].digest.clear();
    return true;
}
}

void OrdinaryModuleRecheck::reject(const std::string& why) {
    active().eligible=false;reused=false;reason=why;
}

const sema::FunctionEntity* OrdinaryModuleRecheck::test(const OrdinaryModuleAction& action,
        const syntax::OrdinaryModuleGraph& graph,const sema::OrdinaryModuleAnalysis& analysis,
        const sema::SemanticGraph& semantics,NativeTuDependencyFacts& facts,bool clean) {
    auto& state=active();
    const auto* f=analysis.prove_private(name,semantics,state.proof);
    if(!f){reject(state.proof.reason);return nullptr;}
    if(!clean){reject("diagnostics");return nullptr;}
    if(!private_closure(action,graph,facts,state)){reject("incomplete-closure");return nullptr;}
    state.eligible=true;
    reason="baseline";
    if(!second)return f;
    const auto& a=baseline;
    const auto& b=update;
    if(!a.eligible||a.object.empty())reason="unproved-baseline";
    else if(a.proof.unit!=b.proof.unit||a.source!=b.source||a.proof.offset!=b.proof.offset||
            a.proof.literal_location!=b.proof.literal_location||a.proof.literal.size()!=b.proof.literal.size())
        reason="different-site";
    else if(a.raw==b.raw||a.proof.literal==b.proof.literal)reason="no-literal-edit";
    else if(a.masked!=b.masked)reason="other-source-change";
    else if(a.inputs!=b.inputs||a.probes!=b.probes)reason="input-change";
    else if(a.tokens!=b.tokens||a.interfaces!=b.interfaces)reason="module-change";
    else {
        NativeBatchInputs barrier;
        if(!barrier.include_prefix(facts)||!barrier.current())reject("input-barrier");
        else {reason="isolated-private-literal";reused=true;}
    }
    return f;
}

bool OrdinaryModuleRecheck::stage(const std::string& file,const std::string& path,
                                  const std::vector<uint8_t>& bytes,const NativeTuDependencyFacts& facts) {
    auto& state=active();
    state.object=private_digest(bytes.data(),bytes.size());
    if(reused&&state.object!=baseline.object)return false;
    if(state.eligible&&!reused) {
        NativeBatchInputs barrier;
        if(!barrier.include_prefix(facts)||!barrier.current())reject("input-barrier");
    }
    std::ofstream out(file,std::ios::binary);
    auto field=[&](const char* key,const std::string& value) {
        out<<",\""<<key<<"\":";ordinary_quote(out,value);
    };
    out<<R"({"schema":"cxc.native-ordinary-recheck.v1","target":"linux-x64","reusable":false,"round":)"
       <<(second?2:1)<<R"(,"semanticRechecked":true,"objectReused":)"<<(reused?"true":"false")
       <<R"(,"lowered":)"<<(reused?"false":"true")<<R"(,"generated":)"<<(reused?"false":"true")
       <<R"(,"eligible":)"<<(state.eligible?"true":"false")<<R"(,"objectBytes":)"<<bytes.size();
    field("name",name);field("reason",reason);field("object",path);field("objectSha256",state.object);
    field("baselineObjectSha256",baseline.object);
    if(state.eligible) {
        const auto& p=state.proof;
        out<<R"(,"unit":)"<<(p.unit+1)<<R"(,"offset":)"<<p.offset;
        field("source",state.source);field("sourceSha256",state.raw);field("literal",p.literal);
        field("maskedSourceSha256",state.masked);field("maskedParserSha256",state.tokens);
        field("inputsSha256",state.inputs);field("includeProbesSha256",state.probes);
    }
    out<<"}\n";out.close();return bool(out);
}
}
