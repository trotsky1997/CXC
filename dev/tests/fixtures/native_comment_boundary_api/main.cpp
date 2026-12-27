#include "gpu_compile/lexical_comment_boundaries.hpp"

using namespace cxc::gpu_compile;

static bool match(const CommentBoundaries& result,std::size_t i,
                  std::size_t end,CommentEndStatus status) {
    return i<result.boundaries.size() && result.boundaries[i].end==end &&
           result.boundaries[i].status==status;
}
static bool single(const char* bytes,std::size_t size,std::size_t at,CommentKind kind,
                   std::size_t end,CommentEndStatus status) {
    const std::string source(bytes,size);
    const auto columns=lexical_state_columns_cpu(source,2);
    std::vector<CommentQuery> queries;
    queries.push_back(CommentQuery{at,kind});
    const auto result=comment_boundaries_cpu(source,columns.value,queries);
    return columns && result && result.used==Device::cpu &&
           result.value.boundaries.size()==1 && match(result.value,0,end,status);
}
int main() {
    using K=CommentKind;using S=CommentEndStatus;
    {
        const std::string source("//a\r\n/*b*/ //c");
        const auto columns=lexical_state_columns_cpu(source,3);
        if (!columns || columns.value.states.size()!=14) return 1;
        std::vector<CommentQuery> queries;
        queries.push_back(CommentQuery{11,K::line});queries.push_back(CommentQuery{5,K::block});
        queries.push_back(CommentQuery{0,K::line});queries.push_back(CommentQuery{5,K::block});
        queries.push_back(CommentQuery{1,K::line});queries.push_back(CommentQuery{0,K::block});
        queries.push_back(CommentQuery{14,K::line});
        const auto direct=comment_boundaries_cpu(source,columns.value,queries);
        if (!direct || direct.used!=Device::cpu || direct.value.boundaries.size()!=7 ||
            !match(direct.value,0,14,S::line_eof) || !match(direct.value,1,10,S::complete) ||
            !match(direct.value,2,3,S::complete) || !match(direct.value,3,10,S::complete) ||
            !match(direct.value,4,1,S::invalid_start) || !match(direct.value,5,0,S::invalid_start) ||
            !match(direct.value,6,14,S::invalid_start)) return 2;
        const auto routed=comment_boundaries(source,columns.value,queries,Device::cpu);
        if (!routed || routed.used!=Device::cpu || routed.value.boundaries.size()!=7) return 3;
        for (std::size_t i=0;i<7;++i)
            if (!match(routed.value,i,direct.value.boundaries[i].end,direct.value.boundaries[i].status)) return 4;
    }
    {
        if (!single("/*x",3,0,K::block,3,S::unterminated_block)) return 5;
        if (!single("//x\r",4,0,K::line,3,S::unsupported)) return 6;
        const char splice[]={'/','/','x','\\','\n','m','\n'};
        const char trigraph[]={'/','/','?','?','/','x','\n'};
        if (!single(splice,sizeof(splice),0,K::line,3,S::unsupported) ||
            !single(trigraph,sizeof(trigraph),0,K::line,2,S::unsupported)) return 7;
        const char quoted[]={'"','/','/','x','"'};
        if (!single(quoted,sizeof(quoted),1,K::line,1,S::unsupported)) return 8;
        const char raw[]={'R','"','(','x',')','"',' ','/','/','x'};
        const std::string source(raw,sizeof(raw));
        const auto columns=lexical_state_columns_cpu(source,2);
        std::vector<CommentQuery> queries;queries.push_back(CommentQuery{7,K::line});
        const auto result=comment_boundaries_cpu(source,columns.value,queries);
        if (!columns || columns.value.unsupported.size()!=1 ||
            columns.value.unsupported[0].kind!=LexicalUnsupportedKind::raw_string_literal ||
            columns.value.unsupported[0].offset!=0 || !result ||
            result.value.unsupported.size()!=1 || result.value.unsupported[0].offset!=0 ||
            !match(result.value,0,7,S::unsupported)) return 9;
    }
    {
        const std::string empty;
        const auto columns=lexical_state_columns_cpu(empty,1);
        const auto result=comment_boundaries_cpu(empty,columns.value,std::vector<CommentQuery>{});
        if (!columns || !result || !result.value.boundaries.empty() ||
            !result.value.unsupported.empty()) return 10;
        const std::string source("//x");
        std::vector<CommentQuery> queries;queries.push_back(CommentQuery{0,K::line});
        const auto mismatch=comment_boundaries_cpu(source,columns.value,queries);
        if (mismatch || mismatch.error!="lexical state count must match source byte count" ||
            !mismatch.value.boundaries.empty()) return 11;
        auto actual=lexical_state_columns_cpu(source,1);
        if (!actual) return 12;
        // Explicit invalid caller metadata tests the documented input guard;
        // valid paths always use actual CPU state production.
        actual.value.unsupported.push_back(LexicalUnsupportedCase{LexicalUnsupportedKind::raw_string_literal,4});
        const auto invalid=comment_boundaries_cpu(source,actual.value,queries);
        if (invalid || invalid.error!="unsupported offset exceeds source size" ||
            !invalid.value.boundaries.empty()) return 13;
    }
    {
        std::string source(256,' ');
        for (std::size_t i=0;i<256;i+=4) {
            source[i]='/';source[i+1]='/';source[i+2]='x';source[i+3]='\n';
        }
        const auto columns=lexical_state_columns_cpu(source,7);
        std::vector<CommentQuery> queries;
        for (std::size_t i=64;i>0;--i) queries.push_back(CommentQuery{4*(i-1),K::line});
        queries.push_back(CommentQuery{0,K::line});
        const auto result=comment_boundaries_cpu(source,columns.value,queries);
        if (!columns || !result || result.value.boundaries.size()!=65) return 14;
        for (std::size_t i=0;i<64;++i)
            if (!match(result.value,i,4*(63-i)+3,S::complete)) return 15;
        if (!match(result.value,64,3,S::complete)) return 16;
    }
    return 42;
}
