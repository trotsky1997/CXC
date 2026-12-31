#include "gpu_compile/native_identifier_run_lookup.hpp"

using namespace cxc::gpu_compile;

// Direct test input to the documented lookup interface, not a classifier
// or production IdentifierRuns generator.
static IdentifierRuns one(std::size_t count,std::size_t begin,std::size_t end) {
    IdentifierRuns runs;
    runs.byte_count=count;
    runs.runs.push_back(IdentifierRun{begin,end});
    return runs;
}
static bool match(const NativeIdentifierRunLookup& lookup,std::size_t offset,
                  const char* spelling,std::size_t count) {
    std::string_view view;
    if (!lookup.find(offset,view) || view.size()!=count ||
        view.data()!=lookup.source().data()+offset) return false;
    for (std::size_t i=0;i<count;++i) if (view[i]!=spelling[i]) return false;
    return true;
}
static bool rejected(const std::string& source,std::size_t begin,std::size_t end,
                     std::size_t count,std::size_t query) {
    NativeIdentifierRunLookup lookup(source,one(count,begin,end));
    // Non-empty valid live input view must be cleared on refusal.
    std::string_view candidate("prior",5);
    return !lookup.find(query,candidate) && candidate.empty();
}
int main() {
    {
        std::string source("alpha beta_2 _gamma");
        IdentifierRuns rows;
        rows.byte_count=source.size();
        rows.runs.push_back(IdentifierRun{0,5});
        rows.runs.push_back(IdentifierRun{6,12});
        rows.runs.push_back(IdentifierRun{13,19});
        NativeIdentifierRunLookup lookup(source,rows);
        if (!match(lookup,0,"alpha",5) || !match(lookup,6,"beta_2",6) ||
            !match(lookup,13,"_gamma",6)) return 1;
        if (lookup.source().size()!=19 || lookup.source().data()==source.data()) return 2;
        source[0]='X';
        rows.runs[0].end=1;
        rows.runs.clear();
        rows.byte_count=0;
        if (!match(lookup,0,"alpha",5) || !match(lookup,13,"_gamma",6)) return 3;
        // Prior result points inside live owner. No use after owner destruction.
        std::string_view view;
        if (!lookup.find(0,view) || view.data()!=lookup.source().data() ||
            lookup.find(1,view) || !view.empty()) return 4;
        if (!lookup.find(13,view) || lookup.find(19,view) || !view.empty()) return 5;
    }
    {
        const std::string slash_left("\\name"),slash_right("name\\");
        const std::string quoted("\"name\""),apostrophe("name'");
        const std::string number_left("1name"),number_right("name9");
        const std::string dot_left(".name"),dot_right("name.");
        if (!rejected(slash_left,1,5,5,1) || !rejected(slash_right,0,4,5,0) ||
            !rejected(quoted,1,5,6,1) || !rejected(apostrophe,0,4,5,0)) return 6;
        if (!rejected(number_left,1,5,5,1) || !rejected(number_right,0,4,5,0) ||
            !rejected(dot_left,1,5,5,1) || !rejected(dot_right,0,4,5,0)) return 7;
        const std::string left("xname"),right("namex"),initial_digit("1abc");
        if (!rejected(left,1,5,5,1) || !rejected(right,0,4,5,0) ||
            !rejected(initial_digit,0,4,4,0)) return 8;
    }
    {
        const char left[]={char(0xc3),'n','a','m','e'};
        const char right[]={'n','a','m','e',char(0x80)};
        const char inside[]={'n',char(0xff),'m','e'};
        if (!rejected(std::string(left,5),1,5,5,1) ||
            !rejected(std::string(right,5),0,4,5,0) ||
            !rejected(std::string(inside,4),0,4,4,0)) return 9;
        const std::string lf("x\\\ny"),crlf("x\\\r\ny");
        if (!rejected(lf,0,1,4,0) || !rejected(crlf,0,1,5,0)) return 10;
        const char with_nul[]={'a','\0','b'};
        const std::string source(with_nul,3);
        IdentifierRuns rows;rows.byte_count=3;
        rows.runs.push_back(IdentifierRun{0,1});rows.runs.push_back(IdentifierRun{2,3});
        NativeIdentifierRunLookup lookup(source,rows);
        if (!match(lookup,0,"a",1) || !match(lookup,2,"b",1) ||
            lookup.source().size()!=3 || lookup.source()[1]!='\0') return 11;
    }
    {
        const std::string source("name");
        if (!rejected(source,0,0,4,0) || !rejected(source,1,0,4,1) ||
            !rejected(source,0,5,5,0) || !rejected(source,0,4,3,0) ||
            !rejected(source,4,7,7,4)) return 12;
        const std::string punct("na-me");
        if (!rejected(punct,0,5,5,0)) return 13;
        NativeIdentifierRunLookup empty(std::string{},IdentifierRuns{});
        std::string_view view("prior",5);
        if (empty.find(0,view) || !view.empty()) return 14;
        // A larger byte_count cannot authorize an out-of-source query.
        NativeIdentifierRunLookup oversized(source,one(20,0,4));
        if (!match(oversized,0,"name",4) || oversized.find(5,view) || !view.empty()) return 15;
    }
    {
        std::string source(256,' ');
        IdentifierRuns rows;rows.byte_count=source.size();
        for (std::size_t i=0;i<256;i+=4) {
            source[i]='a';source[i+1]='b';source[i+2]='2';
            rows.runs.push_back(IdentifierRun{i,i+3});
        }
        NativeIdentifierRunLookup lookup(source,rows);
        std::string_view view;
        // Reverse query order exercises actual lookup rather than cached scan.
        for (std::size_t i=64;i>0;--i) {
            const std::size_t at=4*(i-1);
            if (!match(lookup,at,"ab2",3)) return 16;
            if (!lookup.find(at,view) || lookup.find(at+1,view) || !view.empty()) return 17;
        }
    }
    return 42;
}
