// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace driver {
struct NativeCpp2MappedPoint {
    uint32_t offset=0,line=0,column=0;
    bool exact=false; // false: generated punctuation/source-token anchor or actual EOF
};

// Map the actual in-memory generated text to the original owned .cpp2
// bytes. A copied span is byte-identical; synthesized text has only an
// explicit written-token anchor (or no origin). No user-supplied sidecar.
class NativeCpp2SourceMap {
public:
    static constexpr uint32_t max_original_bytes=1024u*1024u;
    static constexpr uint32_t max_generated_bytes=4u*1024u*1024u;
    static constexpr uint32_t max_segments=1024u*1024u;
    void reset(std::string_view original);
    void append(std::string& generated,std::string_view text,
                uint32_t original_offset,uint32_t original_length,bool copied=true);
    [[nodiscard]] bool point(uint32_t generated_offset,NativeCpp2MappedPoint&) const;
    [[nodiscard]] bool copied_range(uint32_t generated_begin,uint32_t generated_end,
                                   uint32_t& original_begin,uint32_t& original_end) const;
    const std::string& original() const{return original_;}
    uint32_t generated_bytes() const{return generated_bytes_;}
    uint32_t segment_count() const{return static_cast<uint32_t>(segments_.size());}
    uint32_t copied_bytes() const{return copied_bytes_;}
    uint32_t anchored_bytes() const{return anchored_bytes_;}
    uint32_t unmapped_bytes() const{return unmapped_bytes_;}
    uint64_t point_queries() const{return point_queries_;}
    uint64_t point_reuses() const{return point_reuses_;}
    uint64_t range_queries() const{return range_queries_;}
    uint64_t lookup_steps() const{return lookup_steps_;}
private:
    struct Segment {
        uint32_t begin,end,original,length;
        bool copied;
    };
    std::string original_;
    std::vector<uint32_t> lines_;
    std::vector<Segment> segments_;
    uint32_t generated_bytes_=0,copied_bytes_=0,anchored_bytes_=0,unmapped_bytes_=0;
    mutable uint64_t point_queries_=0,point_reuses_=0,range_queries_=0,lookup_steps_=0;
    mutable bool cached_=false,cached_valid_=false;
    mutable uint32_t cached_offset_=0;
    mutable NativeCpp2MappedPoint cached_point_;
    const Segment* segment(uint32_t offset) const;
    bool original_point(uint32_t offset,bool exact,NativeCpp2MappedPoint&) const;
};
}
