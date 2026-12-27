#include "gpu_compile/native_identifier_run_lookup.hpp"

using namespace cxc::gpu_compile;

static bool run_is(const IdentifierRuns& result,std::size_t n,std::size_t begin,std::size_t end) {
    return n<result.runs.size() && result.runs[n].begin==begin && result.runs[n].end==end;
}
static bool lookup_is(const NativeIdentifierRunLookup& lookup,std::size_t offset,
                      const char* expected,std::size_t size) {
    std::string_view view;
    if (!lookup.find(offset,view) || view.size()!=size ||
        view.data()!=lookup.source().data()+offset) return false;
    for (std::size_t i=0;i<size;++i) if (view[i]!=expected[i]) return false;
    return true;
}
int main() {
    using B=IdentifierByte;
    {
        // Documented caller classification flags, not a replacement lexer.
        // Orphan continuation, three bounded continuations and a fourth
        // excluded continuation, then a later ASCII candidate.
        std::vector<IdentifierByte> classes{B::utf8_continuation,B::other,
            B::ascii_part,B::utf8_lead,B::utf8_continuation,B::utf8_continuation,
            B::utf8_continuation,B::utf8_continuation,B::other,B::utf8_continuation,
            B::ascii_part,B::other};
        const auto runs=identifier_runs_cpu(classes);
        if (runs.byte_count!=12 || runs.runs.size()!=2 ||
            !run_is(runs,0,2,7) || !run_is(runs,1,10,11)) return 1;
        classes.clear();
        if (runs.byte_count!=12 || !run_is(runs,0,2,7) || !run_is(runs,1,10,11)) return 2;
        const auto empty=identifier_runs_cpu(std::vector<IdentifierByte>{});
        const auto orphan=identifier_runs_cpu(std::vector<IdentifierByte>{B::utf8_continuation,B::utf8_continuation,B::other});
        if (empty.byte_count!=0 || !empty.runs.empty() ||
            orphan.byte_count!=3 || !orphan.runs.empty()) return 3;
        const auto one=identifier_runs_cpu(std::vector<IdentifierByte>{B::ascii_part});
        if (one.byte_count!=1 || one.runs.size()!=1 || !run_is(one,0,0,1)) return 4;
    }
    {
        const char bytes[]={'a','l','p','h','a',' ',char(0xc3),char(0xa9),' ','b','e','t','a','_','2'};
        const std::string source(bytes,sizeof(bytes));
        std::vector<IdentifierByte> classes{B::ascii_part,B::ascii_part,B::ascii_part,B::ascii_part,
            B::ascii_part,B::other,B::utf8_lead,B::utf8_continuation,B::other,
            B::ascii_part,B::ascii_part,B::ascii_part,B::ascii_part,B::ascii_part,B::ascii_part};
        const auto result=identifier_runs(classes,Device::cpu);
        if (!result || result.used!=Device::cpu || result.value.byte_count!=15 ||
            result.value.runs.size()!=3 || !run_is(result.value,0,0,5) ||
            !run_is(result.value,1,6,8) || !run_is(result.value,2,9,15)) return 5;
        const auto direct=identifier_runs_cpu(classes);
        if (direct.byte_count!=15 || direct.runs.size()!=3) return 6;
        for (std::size_t i=0;i<3;++i)
            if (!run_is(direct,i,result.value.runs[i].begin,result.value.runs[i].end)) return 7;
        NativeIdentifierRunLookup lookup(source,result.value);
        classes[0]=B::other;
        if (!lookup_is(lookup,0,"alpha",5) || !lookup_is(lookup,9,"beta_2",6) ||
            lookup.source().size()!=source.size()) return 8;
        std::string_view candidate;
        if (!lookup.find(0,candidate) || lookup.find(6,candidate) || !candidate.empty()) return 9;
        if (!lookup.find(9,candidate) || lookup.find(7,candidate) || !candidate.empty()) return 10;
    }
    {
        std::string source(256,' ');
        std::vector<IdentifierByte> classes(256,B::other);
        for (std::size_t i=0;i<256;i+=4) {
            source[i]='a';source[i+1]='b';source[i+2]='2';
            classes[i]=B::ascii_part;classes[i+1]=B::ascii_part;classes[i+2]=B::ascii_part;
        }
        const auto made=identifier_runs_cpu(classes);
        if (made.byte_count!=256 || made.runs.size()!=64) return 11;
        NativeIdentifierRunLookup lookup(source,made);
        classes.clear();
        for (std::size_t i=64;i>0;--i) {
            const std::size_t at=4*(i-1);
            if (!run_is(made,i-1,at,at+3) || !lookup_is(lookup,at,"ab2",3)) return 12;
        }
    }
    return 42;
}
