// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <iosfwd>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// A report requested by the Native driver observes the actual files and
// include candidate outcomes of one preprocessing execution. It never
// opens a source file to reconstruct an identity after compilation.
class NativeTuDependencyFacts {
public:
    std::string source,object;
    uint64_t object_bytes=0;
    bool strict=false;
    uint32_t edition=0;
    bool complete=true,volatile_time=false,resource_embed=false;
    uint64_t probe_attempts=0,input_bytes=0,path_bytes=0;
    void content(uint64_t device,uint64_t inode,std::string_view raw);
    void input(const std::string& path,uint64_t device,uint64_t inode,bool embedded=false);
    void probe(const std::string& path,bool opened);
    // Use only identities captured when the source manager opened a file.
    bool observed_identity(const std::string& path,uint64_t& device,uint64_t& inode,std::string& digest)const;
    bool cacheable()const {return complete&&!volatile_time&&(!resource_embed||embedded_count_)&&!inputs_.empty();}
    bool write(std::ostream&)const;
private:
    using Identity=std::pair<uint64_t,uint64_t>;
    struct Content {uint64_t bytes;std::string sha256;};
    struct Input {std::string path;Identity identity;bool embedded;};
    size_t embedded_count_=0;
    struct Probe {std::string path;bool opened;};
    std::map<Identity,Content> contents_;
    std::map<std::string,size_t> input_index_,probe_index_;
    std::vector<Input> inputs_;
    std::vector<Probe> probes_;
    bool add_path(const std::string& raw,std::string& absolute);
};
