// SPDX-License-Identifier: Apache-2.0
#include "preprocess/source/tu_dependency_facts.h"
#include "support/content_sha256.h"
#include <filesystem>
#include <ostream>

namespace {
constexpr uint64_t max_identities=4096,max_paths=4096,max_text=1024*1024,max_content=16*1024*1024,max_attempts=65536;
bool valid_text(std::string_view s) {
    if(s.empty()||s.size()>4096)return false;
    for(size_t i=0;i<s.size();) {
        unsigned char c=s[i++];
        if(c<32||c==127)return false;
        if(c<128)continue;
        unsigned n=c>=0xf0&&c<=0xf4?3:c>=0xe0&&c<=0xef?2:c>=0xc2&&c<=0xdf?1:0;
        if(!n||n>s.size()-i)return false;
        const auto first=static_cast<unsigned char>(s[i]);
        if((c==0xe0&&first<0xa0)||(c==0xed&&first>=0xa0)||(c==0xf0&&first<0x90)||(c==0xf4&&first>=0x90))return false;
        for(unsigned j=0;j<n;++j)if((static_cast<unsigned char>(s[i++])&0xc0)!=0x80)return false;
    }
    return true;
}
void quote(std::ostream& o,std::string_view s) {
    constexpr char hex[]="0123456789abcdef";
    o.put('"');for(unsigned char c:s) {
        if(c=='"'||c=='\\'){o.put('\\');o.put(char(c));}
        else if(c<32)o<<"\\u00"<<hex[c>>4]<<hex[c&15];
        else o.put(char(c));
    }
    o.put('"');
}
}
bool NativeTuDependencyFacts::add_path(const std::string& raw,std::string& path) {
    if(!complete)return false;
    std::error_code error;
    // Preserve actual traversal spelling, especially symlink/..; lexical
    // collapse would observe a potentially different include candidate.
    path=std::filesystem::absolute(raw,error).generic_string();
    if(error||!valid_text(path)){complete=false;return false;}
    return true;
}
void NativeTuDependencyFacts::content(uint64_t device,uint64_t inode,std::string_view raw) {
    if(!complete)return;
    const Identity key{device,inode};
    if(contents_.count(key))return;
    if(contents_.size()>=max_identities||raw.size()>max_content-input_bytes){complete=false;return;}
    uint8_t digest[32];
    cxc::content_identity::sha256_bytes(reinterpret_cast<const uint8_t*>(raw.data()),raw.size(),digest);
    constexpr char hex[]="0123456789abcdef";
    std::string text;text.reserve(64);
    for(auto byte:digest){text.push_back(hex[byte>>4]);text.push_back(hex[byte&15]);}
    input_bytes+=raw.size();
    contents_.emplace(key,Content{raw.size(),std::move(text)});
}
void NativeTuDependencyFacts::input(const std::string& raw,uint64_t device,uint64_t inode) {
    std::string path;
    if(!add_path(raw,path))return;
    const Identity id{device,inode};
    if(!contents_.count(id)){complete=false;return;}
    if(auto found=input_index_.find(path);found!=input_index_.end()) {
        if(inputs_[found->second].identity!=id)complete=false;
        return;
    }
    if(inputs_.size()>=max_paths||path.size()>max_text-path_bytes){complete=false;return;}
    path_bytes+=path.size();input_index_.emplace(path,inputs_.size());
    inputs_.push_back({std::move(path),id});
}
void NativeTuDependencyFacts::probe(const std::string& raw,bool opened) {
    ++probe_attempts;
    if(probe_attempts>max_attempts){complete=false;return;}
    std::string path;
    if(!add_path(raw,path))return;
    if(auto found=probe_index_.find(path);found!=probe_index_.end()){
        if(probes_[found->second].opened!=opened)complete=false;
        return;
    }
    if(probes_.size()>=max_paths||path.size()>max_text-path_bytes){complete=false;return;}
    path_bytes+=path.size();probe_index_.emplace(path,probes_.size());
    probes_.push_back({std::move(path),opened});
}
bool NativeTuDependencyFacts::write(std::ostream& o)const {
    if(!valid_text(source)||!valid_text(object)||!object_bytes)return false;
    // Only successful actual compile callers publish this evidence. An
    // incomplete/volatile report is observation, never a reuse permission.
    o<<"{\"schema\":\"cxc.native-tu-dependencies.v1\",\"scope\":\"native-tu-dependencies-v1\","
       "\"accepted\":true,\"target\":\"linux-x64\",\"cxxEdition\":"<<edition<<",\"source\":";
    quote(o,source);
    o<<",\"object\":";quote(o,object);
    o<<",\"objectBytes\":"<<object_bytes<<",\"safety\":\""<<(strict?"strict":"ordinary-native")<<"\""
     <<",\"complete\":"<<(complete?"true":"false")<<",\"cacheable\":"<<(cacheable()?"true":"false")
     <<",\"volatileTime\":"<<(volatile_time?"true":"false")<<",\"resourceEmbed\":"<<(resource_embed?"true":"false")
     <<",\"probeAttempts\":"<<probe_attempts<<",\"inputBytes\":"<<input_bytes<<",\"inputIdentities\":"<<contents_.size()
     <<",\"inputs\":[";
    bool first=true;
    for(const auto& i:inputs_) {
        if(!first)o<<',';
        first=false;
        const auto& c=contents_.at(i.identity);
        o<<"{\"path\":";quote(o,i.path);
        o<<",\"device\":"<<i.identity.first<<",\"inode\":"<<i.identity.second<<",\"bytes\":"<<c.bytes<<",\"sha256\":";
        quote(o,c.sha256);o<<'}';
    }
    o<<"],\"includeProbes\":[";first=true;
    for(const auto& p:probes_) {
        if(!first)o<<',';
        first=false;
        o<<"{\"path\":";quote(o,p.path);o<<",\"opened\":"<<(p.opened?"true":"false")<<'}';
    }
    o<<"]}";
    return bool(o);
}
