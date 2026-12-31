#include "native_lexical_hints.hpp"
#include "native_identifier_run_lookup.hpp"
#include "lexical_comment_boundaries.hpp"
#include "line_splice_columns.hpp"
#include "horizontal_whitespace_runs.hpp"
#include "physical_decimal_runs.hpp"
#include "simple_quoted_runs.hpp"
#include <algorithm>
#include <limits>

namespace cxc { namespace gpu_compile {
Outcome<NativeLexicalHints> native_lexical_hints(const std::string& source,
    const std::vector<ByteClass>& classes,Device requested,bool line_comments) {
    Outcome<NativeLexicalHints> out;
    if(source.size()!=classes.size() || source.size()>UINT32_MAX) {
        out.error="invalid physical lexical hint image";return out;
    }
    std::vector<IdentifierByte> identifiers(classes.size(),IdentifierByte::other);
    for(std::size_t i=0;i<classes.size();++i)
        if(classes[i]==ByteClass::identifier || classes[i]==ByteClass::digit)
            identifiers[i]=IdentifierByte::ascii_part;
    auto runs=identifier_runs(identifiers,requested);
    if(!runs) {out.error=runs.error;return out;}
    auto splices=line_splice_columns(source,requested);
    if(!splices){out.error=splices.error;return out;}
    const auto candidates=runs.value.runs;
    NativeIdentifierRunLookup lookup(source,std::move(runs.value));
    for(const auto& run:candidates) {
        if(run.begin>=run.end||run.end>splices.value.flags.size()||
           !(splices.value.flags[run.begin]&token_begin)||!(splices.value.flags[run.end-1]&token_end))continue;
        std::string_view spelling;
        if(lookup.find(run.begin,spelling))
            out.value.identifiers.push_back(PhysicalLexRun{std::uint32_t(run.begin),std::uint32_t(run.end)});
    }
    auto whitespace=horizontal_whitespace_runs(source,requested);
    if(!whitespace){out.error=whitespace.error;return out;}
    std::size_t start=0;
    for(std::size_t i=0;i<whitespace.value.flags.size();++i) {
        const auto flags=whitespace.value.flags[i];
        if(flags&horizontal_run_begin)start=i;
        if(flags&horizontal_run_end)out.value.horizontal_whitespace.push_back(PhysicalLexRun{
            static_cast<std::uint32_t>(start),static_cast<std::uint32_t>(i+1)});
    }
    auto digits=physical_decimal_runs(source,requested);
    if(!digits){out.error=digits.error;return out;}
    out.value.decimal_digits=std::move(digits.value.runs);
    auto states=lexical_state_columns(source,requested);
    if(!states) {out.error=states.error;return out;}
    auto quoted=simple_quoted_runs(source,states.value,requested);
    if(!quoted){out.error=quoted.error;return out;}
    out.value.simple_quoted=std::move(quoted.value.runs);
    // A raw literal can change the approximate state of subsequent bytes.
    std::size_t limit=source.size();
    for(const auto& unsupported:states.value.unsupported)
        if(unsupported.kind==LexicalUnsupportedKind::raw_string_literal)
            limit=std::min(limit,unsupported.offset);
    std::vector<CommentQuery> queries;
    for(std::size_t i=0;i+1<limit;++i) {
        if(source[i]!='/' || (source[i+1]!='*' && (source[i+1]!='/' || !line_comments))) continue;
        const auto kind=source[i+1]=='*'?CommentKind::block:CommentKind::line;
        const auto expected=kind==CommentKind::block?LexicalState::block_comment:LexicalState::line_comment;
        if(states.value.states[i+1]==expected && (!i || states.value.states[i-1]!=expected))
            queries.push_back({i,kind});
    }
    auto boundaries=comment_boundaries(source,states.value,queries,requested);
    if(!boundaries) {out.error=boundaries.error;return out;}
    for(std::size_t i=0;i<queries.size();++i) {
        const auto& boundary=boundaries.value.boundaries[i];
        if(boundary.status!=CommentEndStatus::complete && boundary.status!=CommentEndStatus::line_eof) continue;
        const auto begin=queries[i].begin;
        if(boundary.end<=begin || boundary.end>limit) continue;
        // The native phase-1/2 reader must still see splices, trigraphs,
        // non-ASCII bytes, CR handling and any invalid control bytes itself.
        bool simple=true;
        for(auto j=begin;j<boundary.end;++j) {
            const auto ch=static_cast<unsigned char>(source[j]);
            if(ch=='?' || ch=='\\' || ch=='\r' || (ch<32 && ch!='\t' && ch!='\n') || ch>=127) {
                simple=false;break;
            }
        }
        if(simple) out.value.comments.push_back(PhysicalLexRun{std::uint32_t(begin),std::uint32_t(boundary.end)});
    }
    out.used=(runs.used==Device::gpu || states.used==Device::gpu || boundaries.used==Device::gpu || splices.used==Device::gpu || whitespace.used==Device::gpu || digits.used==Device::gpu || quoted.used==Device::gpu)
        ?Device::gpu:Device::cpu;
    return out;
}
} }
