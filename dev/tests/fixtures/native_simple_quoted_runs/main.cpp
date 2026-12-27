#include "gpu_compile/simple_quoted_runs.hpp"

using namespace cxc::gpu_compile;

static bool match(const SimpleQuotedRuns& result, std::size_t i,
                  std::uint32_t begin, std::uint32_t end) {
    return i < result.runs.size() && result.runs[i].first == begin &&
           result.runs[i].second == end;
}
static bool no_simple(const char* bytes, std::size_t size) {
    const std::string source(bytes,size);
    const auto states=lexical_state_columns_cpu(source,2);
    if (!states || states.value.states.size()!=size) return false;
    const auto result=simple_quoted_runs_cpu(source,states.value);
    return result && result.used==Device::cpu && result.value.runs.empty();
}
int main() {
    namespace detail=simple_quoted_detail;
    {
        const char bytes[]={'u','8','"','a','b','"','_','x',' ','\'','q','\'',' ','"','"'};
        const std::string source(bytes,sizeof(bytes));
        const auto states=lexical_state_columns_cpu(source,1);
        if (!states || states.used!=Device::cpu || states.value.states.size()!=15 ||
            states.value.states[2]!=LexicalState::string_literal ||
            states.value.states[9]!=LexicalState::character_literal) return 1;
        const auto result=simple_quoted_runs_cpu(source,states.value);
        if (!result || result.used!=Device::cpu || result.value.runs.size()!=3 ||
            !match(result.value,0,2,6) || !match(result.value,1,9,12) ||
            !match(result.value,2,13,15)) return 2;
        const auto routed=simple_quoted_runs(source,states.value,Device::cpu);
        if (!routed || routed.used!=Device::cpu || routed.value.runs.size()!=3 ||
            !match(routed.value,0,2,6) || !match(routed.value,1,9,12) ||
            !match(routed.value,2,13,15)) return 3;
    }
    {
        const std::string adjacent("\"a\"\"b\"");
        const auto states=lexical_state_columns_cpu(adjacent,2);
        const auto result=simple_quoted_runs_cpu(adjacent,states.value);
        if (!states || !result || result.value.runs.size()!=2 ||
            !match(result.value,0,0,3) || !match(result.value,1,3,6)) return 4;
        const char bytes[]={'/','*','"','x','"','*','/',' ','"','y','"',' ',
                            '/','/','\'','z','\'','\n','\'','q','\''};
        const std::string comment(bytes,sizeof(bytes));
        const auto comment_states=lexical_state_columns_cpu(comment,3);
        const auto scanned=simple_quoted_runs_cpu(comment,comment_states.value);
        if (!comment_states || !scanned || scanned.value.runs.size()!=2 ||
            !match(scanned.value,0,8,11) || !match(scanned.value,1,18,21)) return 5;
    }
    {
        const char escaped[]={'"','a','\\','b','"'};
        const char question[]={'"','?','"'};
        const char nul[]={'"','\0','"'};
        const char high[]={'"',char(0xff),'"'};
        const char ctrl[]={'"','\t','"'};
        const char unterminated[]={'"','a'};
        if (!no_simple(escaped,sizeof(escaped)) || !no_simple(question,sizeof(question)) ||
            !no_simple(nul,sizeof(nul)) || !no_simple(high,sizeof(high)) ||
            !no_simple(ctrl,sizeof(ctrl)) || !no_simple(unterminated,sizeof(unterminated))) return 6;
        const char raw[]={'"','a','"',' ','R','"','(','x',')','"',' ','"','b','"'};
        const std::string source(raw,sizeof(raw));
        const auto states=lexical_state_columns_cpu(source,3);
        if (!states || states.value.unsupported.size()!=1 ||
            states.value.unsupported[0].kind!=LexicalUnsupportedKind::raw_string_literal ||
            states.value.unsupported[0].offset!=4) return 7;
        const auto result=simple_quoted_runs_cpu(source,states.value);
        if (!result || result.value.runs.size()!=1 || !match(result.value,0,0,3)) return 8;
    }
    {
        const std::string empty;
        const auto states=lexical_state_columns_cpu(empty,1);
        const auto good=simple_quoted_runs_cpu(empty,states.value);
        if (!states || !good || !good.value.runs.empty()) return 9;
        const auto mismatch=simple_quoted_runs_cpu(std::string("\"a\""),states.value);
        const auto zero=lexical_state_columns_cpu(std::string("\"a\""),0);
        if (mismatch || mismatch.error!="lexical state count does not match source size" ||
            zero || zero.error!="lexical state block size must be positive") return 10;
    }
    {
        const std::vector<std::uint32_t> ends{2,0,4,0};
        SimpleQuotedRuns collected;
        if (!detail::collect_runs(ends,collected) || collected.runs.size()!=2 ||
            !match(collected,0,0,2) || !match(collected,1,2,4)) return 11;
        const std::vector<std::uint32_t> bad[]={{2,3,0,0},{5,0,0,0},{1,0,0,0},{0,1,0,0}};
        for (std::size_t i=0;i<4;++i) {
            if (!detail::collect_runs(ends,collected) ||
                detail::collect_runs(bad[i],collected) || !collected.runs.empty()) return 12;
        }
        if (!detail::collect_runs(ends,collected) ||
            !detail::collect_runs(std::vector<std::uint32_t>{},collected) ||
            !collected.runs.empty()) return 13;
    }
    {
        std::string source(256,' ');
        for (std::size_t i=0;i<256;i+=4) {source[i]='"';source[i+1]='x';source[i+2]='"';}
        const auto states=lexical_state_columns_cpu(source,7);
        const auto result=simple_quoted_runs_cpu(source,states.value);
        if (!states || !result || result.value.runs.size()!=64) return 14;
        std::vector<std::uint32_t> ends(256,0);
        std::size_t raw_limit=0;std::string error;
        if (!detail::validate_input(source,states.value,raw_limit,error) || raw_limit!=256 || !error.empty()) return 15;
        for (std::size_t i=0;i<256;++i)
            ends[i]=detail::candidate_end(source.data(),states.value.states.data(),source.size(),raw_limit,i);
        SimpleQuotedRuns collected;
        if (!detail::collect_runs(ends,collected) || collected.runs.size()!=64) return 16;
        for (std::uint32_t i=0;i<64;++i)
            if (!match(result.value,i,4*i,4*i+3) || !match(collected,i,4*i,4*i+3)) return 17;
    }
    return 42;
}
