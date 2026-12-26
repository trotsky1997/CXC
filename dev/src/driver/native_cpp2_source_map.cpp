// SPDX-License-Identifier: Apache-2.0
#include "driver/native_cpp2_source_map.h"
#include <stdexcept>

namespace driver {
void NativeCpp2SourceMap::reset(std::string_view original)
{
    if(original.size()>max_original_bytes)throw std::length_error("Cpp2 original source map byte limit exceeded");
    original_.assign(original);
    lines_.clear();segments_.clear();generated_bytes_=copied_bytes_=anchored_bytes_=unmapped_bytes_=0;
    point_queries_=point_reuses_=range_queries_=lookup_steps_=0;cached_=cached_valid_=false;
    uint32_t start=0;
    if(original_.size()>=3&&static_cast<unsigned char>(original_[0])==0xef&&
       static_cast<unsigned char>(original_[1])==0xbb&&static_cast<unsigned char>(original_[2])==0xbf)start=3;
    lines_.push_back(start);
    // One physical byte scan. CRLF is one line break; lone CR and LF
    // also delimit lines. Columns remain bytes, not display cells.
    for(uint32_t i=start;i<original_.size();++i){
        if(original_[i]=='\r'){
            if(i+1<original_.size()&&original_[i+1]=='\n')++i;
            lines_.push_back(i+1);
        }else if(original_[i]=='\n')lines_.push_back(i+1);
    }
}

void NativeCpp2SourceMap::append(std::string& generated,std::string_view text,
    uint32_t original_offset,uint32_t original_length,bool copied)
{
    if(generated.size()!=generated_bytes_||lines_.empty())
        throw std::invalid_argument("Cpp2 source map does not own this generated extent");
    if(text.size()>max_generated_bytes-generated_bytes_)
        throw std::length_error("Cpp2 generated source map byte limit exceeded");
    if(original_offset==UINT32_MAX){
        if(copied||original_length!=0)throw std::invalid_argument("Cpp2 absent origin cannot be copied");
    }else{
        if(original_offset>original_.size()||original_length>original_.size()-original_offset)
            throw std::invalid_argument("Cpp2 source map origin exceeds original extent");
        if(copied&&(original_length!=text.size()||
           std::string_view(original_).substr(original_offset,original_length)!=text))
            throw std::invalid_argument("Cpp2 copied source map span differs from original");
    }
    if(text.empty())return;
    const uint32_t bytes=static_cast<uint32_t>(text.size());
    const uint32_t end=generated_bytes_+bytes;
    bool merge=false;
    if(!segments_.empty()){
        const auto& last=segments_.back();
        merge=last.copied==copied&&last.end==generated_bytes_&&
            (copied ? last.original+last.length==original_offset :
                last.original==original_offset&&last.length==original_length);
    }
    if(!merge&&segments_.size()==max_segments)
        throw std::length_error("Cpp2 source map segment limit exceeded");
    generated.append(text);
    if(merge){
        auto& last=segments_.back();last.end=end;if(copied)last.length+=bytes;
    }else segments_.push_back({generated_bytes_,end,original_offset,original_length,copied});
    generated_bytes_=end;cached_=false;
    if(copied)copied_bytes_+=bytes;
    else if(original_offset!=UINT32_MAX)anchored_bytes_+=bytes;
    else unmapped_bytes_+=bytes;
}

const NativeCpp2SourceMap::Segment* NativeCpp2SourceMap::segment(uint32_t offset) const
{
    size_t first=0,last=segments_.size();
    while(first<last){
        ++lookup_steps_;
        const size_t at=first+(last-first)/2;
        const auto& span=segments_[at];
        if(offset<span.begin)last=at;
        else if(offset>=span.end)first=at+1;
        else return &span;
    }
    return nullptr;
}

bool NativeCpp2SourceMap::original_point(uint32_t offset,bool exact,NativeCpp2MappedPoint& out) const
{
    if(lines_.empty()||offset<lines_.front()||offset>original_.size())return false;
    size_t first=0,last=lines_.size();
    while(first<last){
        ++lookup_steps_;
        const size_t at=first+(last-first)/2;
        if(lines_[at]<=offset)first=at+1;else last=at;
    }
    out={offset,static_cast<uint32_t>(first),offset-lines_[first-1]+1,exact};
    return true;
}

bool NativeCpp2SourceMap::point(uint32_t offset,NativeCpp2MappedPoint& out) const
{
    ++point_queries_;
    if(cached_&&cached_offset_==offset){
        ++point_reuses_;if(cached_valid_)out=cached_point_;return cached_valid_;
    }
    cached_=true;cached_offset_=offset;cached_valid_=false;
    NativeCpp2MappedPoint result;
    if(offset==generated_bytes_) // real end of each retained source image, not a token range
        cached_valid_=original_point(static_cast<uint32_t>(original_.size()),false,result);
    else if(const auto* span=segment(offset);span&&span->original!=UINT32_MAX)
        cached_valid_=original_point(span->original+(span->copied?offset-span->begin:0),
                                     span->copied,result);
    if(cached_valid_){cached_point_=result;out=result;}
    return cached_valid_;
}

bool NativeCpp2SourceMap::copied_range(uint32_t begin,uint32_t end,
    uint32_t& original_begin,uint32_t& original_end) const
{
    ++range_queries_;
    if(begin>=end||end>generated_bytes_)return false;
    const auto* span=segment(begin);
    if(!span||!span->copied||end>span->end)return false;
    original_begin=span->original+begin-span->begin;
    original_end=original_begin+end-begin;
    return true;
}
}
