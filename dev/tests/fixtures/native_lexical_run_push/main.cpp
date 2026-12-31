// Actual production PhysicalLexRun and lexical hint owner fields.
// This checks the aggregate append boundary; not a whole lexical stage.
#include "gpu_compile/native_lexical_hints.hpp"
#include <utility>
using namespace cxc::gpu_compile;
int main() {
    NativeLexicalHints h;
    if(!h.identifiers.empty()||!h.horizontal_whitespace.empty()||!h.comments.empty()||
       !h.decimal_digits.empty()||!h.simple_quoted.empty())return 1;
    h.identifiers.push_back(PhysicalLexRun{std::uint32_t(2),std::uint32_t(7)});
    h.horizontal_whitespace.push_back(PhysicalLexRun{std::uint32_t(7),std::uint32_t(9)});
    h.comments.push_back(PhysicalLexRun{std::uint32_t(9),std::uint32_t(17)});
    if(h.identifiers.size()!=1||h.horizontal_whitespace.size()!=1||h.comments.size()!=1||
       h.identifiers[0].first!=2||h.identifiers[0].second!=7||
       h.horizontal_whitespace[0].first!=7||h.horizontal_whitespace[0].second!=9||
       h.comments[0].first!=9||h.comments[0].second!=17)return 2;
    for(std::uint32_t i=0;i<64;++i) {
        const auto base=20+10*i;
        h.identifiers.push_back(PhysicalLexRun{base,base+3});
        h.horizontal_whitespace.push_back(PhysicalLexRun{base+3,base+4});
        h.comments.push_back(PhysicalLexRun{base+4,base+9});
    }
    if(h.identifiers.size()!=65||h.horizontal_whitespace.size()!=65||h.comments.size()!=65)return 3;
    for(std::uint32_t i=0;i<64;++i) {
        const auto base=20+10*i;
        if(h.identifiers[i+1].first!=base||h.identifiers[i+1].second!=base+3||
           h.horizontal_whitespace[i+1].first!=base+3||h.horizontal_whitespace[i+1].second!=base+4||
           h.comments[i+1].first!=base+4||h.comments[i+1].second!=base+9)return 4;
    }
    h.comments.push_back(PhysicalLexRun{UINT32_MAX-1,UINT32_MAX});
    const auto* id=h.identifiers.data();const auto* ws=h.horizontal_whitespace.data();const auto* comm=h.comments.data();
    NativeLexicalHints moved(std::move(h));
    if(moved.identifiers.data()!=id||moved.horizontal_whitespace.data()!=ws||moved.comments.data()!=comm||
       moved.comments.size()!=66||moved.comments.back().first!=UINT32_MAX-1||
       moved.comments.back().second!=UINT32_MAX)return 5;
    if(!h.identifiers.empty()||!h.horizontal_whitespace.empty()||!h.comments.empty()||
       !moved.decimal_digits.empty()||!moved.simple_quoted.empty()||
       moved.identifiers[0].first!=2||moved.horizontal_whitespace[0].first!=7||moved.comments[0].first!=9)return 6;
    return 42;
}
