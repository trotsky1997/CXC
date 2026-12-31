// SPDX-License-Identifier: Apache-2.0
#include "preprocess/source/tu_dependency_facts.h"
#include "support/content_sha256.h"
#include "support/file_bytes.h"
#include "support/path_identity.h"
#include <filesystem>
#include <ostream>

namespace {
constexpr uint64_t max_identities=4096,max_paths=4096,max_text=1024*1024,max_content=16*1024*1024,max_attempts=65536;
}
bool NativeTuDependencyFacts::valid_text(std::string_view s) {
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
void NativeTuDependencyFacts::quote(std::ostream& o,std::string_view s) {
    constexpr char hex[]="0123456789abcdef";
    o.put('"');for(unsigned char c:s) {
        if(c=='"'||c=='\\'){o.put('\\');o.put(char(c));}
        else if(c<32)o<<"\\u00"<<hex[c>>4]<<hex[c&15];
        else o.put(char(c));
    }
    o.put('"');
}
// Only skip a round trip through filesystem::path when both absolute()
// and lexically_normal().generic_string() would return these exact bytes.
// Keep platform-specific spellings and all ambiguous components on the
// original path, including dot-prefixed names and repeated separators.
bool NativeTuDependencyFacts::direct_absolute_path(const std::string& path)
{
#ifdef _WIN32
	(void)path;
	return false;
#else
	if (path.empty() || path.front() != '/' || path.size() > 4096)
		return false;
	const char* bytes = path.data();
	for (size_t i = 1; i < path.size(); ++i)
		if (!bytes[i] || (bytes[i - 1] == '/' && (bytes[i] == '/' || bytes[i] == '.')))
			return false;
	return true;
#endif
}

// Borrow simple absolute spellings only during the current lookup. Both
// fact tables still own their entries. Do not collapse symlink/.. in the
// fallback, which could describe an entirely different file.
const std::string& NativeTuDependencyFacts::absolute_path(const std::string& raw, std::string& storage)
{
	if (direct_absolute_path(raw))
		return raw;
	std::error_code error;
	storage = std::filesystem::absolute(raw, error).generic_string();
	if (error)
		complete = false;
	return storage;
}

void NativeTuDependencyFacts::content(uint64_t device,uint64_t inode,std::string_view raw) {
    if(!complete)return;
    const Identity key{device,inode};
    const auto previous=contents_.find(key);
    if(raw.size()>max_content||(previous==contents_.end()&&
       (contents_.size()>=max_identities||raw.size()>max_content-input_bytes))){complete=false;return;}
    uint8_t digest[32];
    cxc::content_identity::sha256_bytes(reinterpret_cast<const uint8_t*>(raw.data()),raw.size(),digest);
    constexpr char hex[]="0123456789abcdef";
    std::string text;text.reserve(64);
    for(auto byte:digest){text.push_back(hex[byte>>4]);text.push_back(hex[byte&15]);}
    if(previous!=contents_.end()) {
        // Two #embed reads (or a header alias and a resource) must see
        // the same bytes to share an observed physical identity.
        if(previous->second.bytes!=raw.size()||previous->second.sha256!=text)complete=false;
        return;
    }
    input_bytes+=raw.size();
    contents_.emplace(key,Content{raw.size(),std::move(text)});
}
void NativeTuDependencyFacts::input(const std::string& raw,uint64_t device,uint64_t inode,bool embedded) {
    if(!complete)return;
    std::string storage;
    const std::string& path=absolute_path(raw,storage);
    if(!complete)return;
    const Identity id{device,inode};
    if(!contents_.count(id)){complete=false;return;}
    if(auto found=input_index_.find(path);found!=input_index_.end()) {
        auto& prior=inputs_[found->second];
        if(prior.identity!=id)complete=false;
        if(embedded&&!prior.embedded){prior.embedded=true;++embedded_count_;}
        return;
    }
    if(!valid_text(path)||inputs_.size()>=max_paths||path.size()>max_text-path_bytes){complete=false;return;}
    path_bytes+=path.size();input_index_.emplace(path,inputs_.size());
    inputs_.push_back({path,id,embedded});
    if(embedded)++embedded_count_;
}
// open() has just observed the new primary through the regular reader.
// Verify the old primary was never itself used in the shared header.
bool NativeTuDependencyFacts::replace_primary_input(const std::string& previous, const std::string& next)
{
    if (!cacheable() || resource_embed || inputs_.size() < 2 ||
        inputs_.front().path != previous || inputs_.back().path != next ||
        probe_index_.count(previous) || probe_index_.count(next))
        return false;
    const Identity old = inputs_.front().identity;
    const Identity current = inputs_.back().identity;
    if (old == current) return false;
    for (size_t i = 1; i + 1 < inputs_.size(); ++i)
        if (inputs_[i].identity == old || inputs_[i].identity == current) return false;
    input_bytes -= contents_.at(old).bytes;
    contents_.erase(old);
    path_bytes -= previous.size();
    input_index_.erase(previous);
    input_index_.at(next) = 0;
    inputs_.front() = std::move(inputs_.back());
    inputs_.pop_back();
    return true;
}

namespace {
constexpr size_t max_delta = 2 * 1024 * 1024;
void append_word(std::string& bytes, uint64_t value)
{
    for (unsigned i = 0; i < 8; ++i) {
        bytes.push_back(static_cast<char>(value & 255));
        value >>= 8;
    }
}
}

// Bounded child-to-parent transport. Shared inputs are not repeated in
// the suffix, except that every row supplies its own primary.
bool NativeTuDependencyFacts::write_batch_delta(const std::string& path, PrefixCounts prefix) const
{
    if (!complete || inputs_.empty() || prefix.inputs > inputs_.size() || prefix.probes > probes_.size())
        return false;
    std::string data;
    auto spelling = [&](const std::string& name, bool opened) {
        append_word(data, name.size() * 2 + (opened ? 1 : 0));
        data += name;
    };
    for (size_t i = 0; i < inputs_.size(); ++i) {
        if (i && i < prefix.inputs) continue;
        const auto& item = inputs_[i];
        const auto& image = contents_.at(item.identity);
        spelling(item.path, true);
        append_word(data, item.identity.first);
        append_word(data, item.identity.second);
        append_word(data, image.bytes);
        data += image.sha256;
    }
    for (size_t i = prefix.probes; i < probes_.size(); ++i) {
        const auto& probe = probes_[i];
        if (!probe.opened) spelling(probe.path, false);
        else if (!input_index_.count(probe.path)) return false;
    }
    if (data.size() > max_delta - 32) return false;
    uint8_t digest[32];
    cxc::content_identity::sha256_bytes(reinterpret_cast<const uint8_t*>(data.data()), data.size(), digest);
    data.append(reinterpret_cast<const char*>(digest), 32);
    return cxc::support::file_bytes::write(path.c_str(),data.data(),data.size()) ==
           cxc::support::file_bytes::Status::ok;
}


bool NativeBatchInputs::insert(const std::string& path, const Observed& item)
{
    auto found = entries_.find(path);
    if (found != entries_.end()) {
        const auto& old = found->second;
        return old.device == item.device && old.inode == item.inode && old.size == item.size &&
               old.digest == item.digest;
    }
    if (entries_.size() >= 131072 || path.size() > 32 * 1024 * 1024 - path_bytes_) return false;
    entries_.emplace(path, item);
    path_bytes_ += path.size();
    if (item.digest.empty()) ++absent_;
    return true;
}

bool NativeBatchInputs::include_prefix(const NativeTuDependencyFacts& facts)
{
    if (!facts.cacheable()) return false;
    for (const auto& item : facts.inputs_) {
        const auto& image = facts.contents_.at(item.identity);
        if (!insert(item.path, {item.identity.first, item.identity.second, image.bytes, image.sha256}))
            return false;
    }
    for (const auto& probe : facts.probes_) {
        if (!probe.opened) {
            if (!insert(probe.path, {})) return false;
        } else if (!facts.input_index_.count(probe.path)) return false;
    }
    return true;
}

bool NativeBatchInputs::include_delta(const std::string& path, const std::string& source)
{
    using namespace cxc::support::file_bytes;
    std::vector<uint8_t> bytes;
    if (read(path.c_str(), bytes, max_delta) != Status::ok || bytes.size() <= 32) return false;
    const size_t end = bytes.size() - 32;
    uint8_t digest[32];
    cxc::content_identity::sha256_bytes(bytes.data(), end, digest);
    for (size_t i = 0; i < 32; ++i)
        if (digest[i] != bytes[end+i]) return false;
    size_t pos = 0;
    auto word = [&]() {
        uint64_t result = 0;
        for (unsigned j = 0; j < 8; ++j)
            result |= uint64_t(bytes[pos++]) << (8*j);
        return result;
    };
    bool primary = true;
    while (pos < end) {
        if (end - pos < 8) return false;
        const auto field = word();
        const bool present = (field & 1) != 0;
        const auto length = field >> 1;
        if (length == 0 || length > 4096 || length > end - pos || (primary && !present)) return false;
        std::string name(reinterpret_cast<const char*>(bytes.data()+pos), static_cast<size_t>(length));
        if (!NativeTuDependencyFacts::valid_text(name) || (primary && name != source)) return false;
        pos += length;
        Observed item;
        if (present) {
            if (end - pos < 24 + 64) return false;
            item.device = word();
            item.inode = word();
            item.size = word();
            if (item.size > max_content) return false;
            item.digest.assign(reinterpret_cast<const char*>(bytes.data()+pos), 64);
            pos += 64;
        }
        if (!insert(name, item)) return false;
        primary = false;
    }
    return !primary;
}


// The last input barrier runs after every worker in every group. Recheck
// both successful and missed spellings including aliases, with no reliance
// on timestamps or file sizes as content proofs.
bool NativeBatchInputs::current() const
{
    if (!present()) return false;
    using namespace cxc::support::file_bytes;
    std::vector<uint8_t> bytes;
    for (const auto& entry : entries_) {
        const auto& path = entry.first;
        const auto& recorded = entry.second;
        if (recorded.digest.empty()) {
            std::error_code error;
            const auto status = std::filesystem::status(path, error);
            if (status.type() != std::filesystem::file_type::not_found &&
                (error || std::filesystem::is_regular_file(status))) return false;
            continue;
        }
        path_identity::Key before, after;
        if (!path_identity::read(path, before) || before.first != recorded.device ||
            before.second != recorded.inode) return false;
        if (read(path.c_str(), bytes, recorded.size) != Status::ok || bytes.size() != recorded.size ||
            !path_identity::read(path, after) || before.first != after.first || before.second != after.second)
            return false;
        uint8_t digest[32];
        cxc::content_identity::sha256_bytes(bytes.data(), bytes.size(), digest);
        constexpr char hex[] = "0123456789abcdef";
        for (size_t j = 0; j < 32; ++j)
            if (recorded.digest[2*j] != hex[digest[j] >> 4] ||
                recorded.digest[2*j+1] != hex[digest[j] & 15]) return false;
    }
    return true;
}


bool NativeTuDependencyFacts::headers_covered_by(const NativeTuDependencyFacts& c) const {
    if(!cacheable()||!c.cacheable()||!strict||!c.strict||edition!=29||c.edition!=29||
       resource_embed||c.resource_embed||source==c.source||inputs_.size()<2||
       !input_index_.count(source)||!c.input_index_.count(c.source)||
       input_index_.count(c.source)||c.input_index_.count(source))return false;
    for(const auto& f:inputs_) {
        if(f.path==source)continue;
        const auto found=c.input_index_.find(f.path);
        if(found==c.input_index_.end()||c.inputs_[found->second].identity!=f.identity)return false;
        const auto a=contents_.find(f.identity),b=c.contents_.find(f.identity);
        if(a==contents_.end()||b==c.contents_.end()||a->second.bytes!=b->second.bytes||
           a->second.sha256.empty()||a->second.sha256!=b->second.sha256)return false;
    }
    return true;
}

bool NativeTuDependencyFacts::observed_identity(const std::string& path,uint64_t& device,uint64_t& inode,std::string& digest)const {
    std::error_code error;
    auto absolute=std::filesystem::absolute(path,error).generic_string();
    if(error || !complete)return false;
    const auto found=input_index_.find(absolute);
    if(found==input_index_.end())return false;
    const auto& id=inputs_[found->second].identity;
    const auto image=contents_.find(id);
    if(image==contents_.end())return false;
    digest=image->second.sha256;
    device=id.first;inode=id.second;
    return true;
}
void NativeTuDependencyFacts::probe(const std::string& raw,bool opened) {
    ++probe_attempts;
    if(probe_attempts>max_attempts){complete=false;return;}
    if(!complete)return;
    std::string storage;
    const std::string& path=absolute_path(raw,storage);
    if(!complete)return;
    if(auto found=probe_index_.find(path);found!=probe_index_.end()){
        if(probes_[found->second].opened!=opened)complete=false;
        return;
    }
    if(!valid_text(path)||probes_.size()>=max_paths||path.size()>max_text-path_bytes){complete=false;return;}
    path_bytes+=path.size();probe_index_.emplace(path,probes_.size());
    probes_.push_back({path,opened});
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
     <<",\"complete\":"<<(complete?"true":"false")<<",\"cacheable\":"<<(cacheable()?"true":"false");
    return write_inputs(o);
}
bool NativeTuDependencyFacts::write_analysis(std::ostream& o) const {
    if(strict||!complete||!valid_text(source)||inputs_.empty()||!object.empty()||object_bytes)return false;
    o<<"{\"schema\":\"cxc.native-analysis-inputs.v1\",\"complete\":true,\"cacheable\":false,"
       "\"target\":\"linux-x64\",\"cxxEdition\":"<<edition<<",\"source\":";
    quote(o,source);
    return write_inputs(o);
}
bool NativeTuDependencyFacts::write_inputs(std::ostream& o) const {
    o<<",\"volatileTime\":"<<(volatile_time?"true":"false")<<",\"resourceEmbed\":"<<(resource_embed?"true":"false")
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
    o<<']';
    if(resource_embed){
        // Index the normal, fully hashed input table. An embed with no
        // observed regular input cannot be promoted to a cache hit.
        o<<",\"resourceInputs\":[";first=true;
        for(size_t i=0;i<inputs_.size();++i)if(inputs_[i].embedded){
            if(!first)o<<',';
            first=false;o<<i;
        }
        o<<']';
    }
    o<<'}';
    return bool(o);
}
