// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <iosfwd>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class Preprocessor;
class SourceFile;
namespace cxc::support { struct HeaderPhases; }
class NativeIncludeTrace;

// A report requested by the Native driver observes the actual files and
// include candidate outcomes of one preprocessing execution. It never
// opens a source file to reconstruct an identity after compilation.
class NativeTuDependencyFacts {
public:
    std::string source,object;
    uint64_t object_bytes=0;
    bool strict=false;
    uint32_t edition=0;
    // Optional, non-owning sink. The ordinary dependency writer never reads it.
    NativeIncludeTrace* include_trace=nullptr;
    cxc::support::HeaderPhases* phases=nullptr;
    bool complete=true,volatile_time=false,resource_embed=false;
    uint64_t probe_attempts=0,input_bytes=0,path_bytes=0;
    void content(uint64_t device,uint64_t inode,std::string_view raw);
    void input(const std::string& path,uint64_t device,uint64_t inode,bool embedded=false);
    void probe(const std::string& path,bool opened);
    static bool valid_text(std::string_view);
    static bool direct_absolute_path(const std::string& path);
    // Use only identities captured when the source manager opened a file.
    bool observed_identity(const std::string& path,uint64_t& device,uint64_t& inode,std::string& digest)const;
    // Every header in this action must be the identical observed input
    // of the consumer. Never reopen a path to reconstruct this proof.
    bool headers_covered_by(const NativeTuDependencyFacts& consumer) const;
    bool cacheable()const {return complete&&!volatile_time&&(!resource_embed||embedded_count_)&&!inputs_.empty();}
    struct PrefixCounts { size_t inputs, probes; };
    PrefixCounts counts() const { return {inputs_.size(), probes_.size()}; }
    bool write_batch_delta(const std::string&, PrefixCounts) const;
    bool write(std::ostream&)const;
    bool write_analysis(std::ostream&) const;
private:
    friend class SourceFiles;
    friend class NativeBatchInputs;
    bool replace_primary_input(const std::string& previous, const std::string& next);
    bool write_inputs(std::ostream&) const;
    friend class NativeIncludeTrace;
    static void quote(std::ostream&,std::string_view);
    using Identity=std::pair<uint64_t,uint64_t>;
    struct Content {uint64_t bytes;std::string sha256;};
    struct Input {std::string path;Identity identity;bool embedded;};
    size_t embedded_count_=0;
    struct Probe {std::string path;bool opened;};
    std::map<Identity,Content> contents_;
    std::map<std::string,size_t> input_index_,probe_index_;
    std::vector<Input> inputs_;
    std::vector<Probe> probes_;
    const std::string& absolute_path(const std::string& raw, std::string& storage);
};

// The parent owns one union across all groups in the current invocation.
// No entry can be imported from another invocation or grant a cache hit.
class NativeBatchInputs {
public:
    bool include_prefix(const NativeTuDependencyFacts&);
    bool include_delta(const std::string& path, const std::string& source);
    bool current() const;
    size_t present() const { return entries_.size() - absent_; }
    size_t absent() const { return absent_; }
private:
    struct Observed {
        uint64_t device = 0, inode = 0, size = 0;
        std::string digest; // empty for an observed miss
    };
    bool insert(const std::string&, const Observed&);
    std::map<std::string,Observed> entries_;
    size_t absent_ = 0, path_bytes_ = 0;
};

// A separate observation of one driver action. Imported modules have separate
// preprocessing cursors; frame numbers are meaningful only within a cursor.
class NativeIncludeTrace
{
public:
    bool write(std::ostream&, const NativeTuDependencyFacts&, bool accepted) const;

private:
    friend class Preprocessor;
    uint32_t units_ = 0, ended_ = 0, count_ = 0;
    std::string events_;
    const char* failure_ = nullptr;
    bool truncated_ = false;
    bool text(const std::string&);
    void append(const std::string&);
    void prefix(std::ostream&, const Preprocessor&, const char*) const;
    void image(std::ostream&, const Preprocessor&, const SourceFile&);
    void frame(Preprocessor&, const char*);
    void request(const Preprocessor&, uint32_t, const char*, const std::string&, bool, bool, int);
    void candidate(Preprocessor&, const std::string&, const char*, int32_t, bool, bool, const SourceFile*);
    void result(const Preprocessor&, const char*, const std::string&, const SourceFile*, bool = false);
    void resource(const Preprocessor&, const char*, const std::string&, uint64_t, uint64_t, uint64_t);
};
