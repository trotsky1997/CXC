#pragma once
#include "lexical_state_columns.hpp"
#if defined(__CUDACC__)
#define CX_LEX_HD __host__ __device__
#else
#define CX_LEX_HD
#endif
namespace cxc { namespace gpu_compile { namespace lexical_detail {
enum Mode : std::uint8_t { normal,line,block_open,block,block_star,string_lit,string_escape,
    char_lit,char_escape,string_cr,char_cr,line_cr,mode_count };
struct Step {Mode next;LexicalState color;};
CX_LEX_HD inline Step step(const char* source,std::size_t n,std::size_t i,Mode mode){
    const char c=source[i];
    const bool nl=c=='\r'||c=='\n';
    const bool escape_break=(i&&source[i-1]=='\\')||(i>1&&c=='\n'&&source[i-1]=='\r'&&source[i-2]=='\\');
    using S=LexicalState;
    switch(mode){
    case line_cr:
        if(c=='\n')return {line,S::escaped_newline};
        mode=line;break;
    case string_cr:
        if(c=='\n')return {string_lit,S::escaped_newline};
        mode=string_lit;break;
    case char_cr:
        if(c=='\n')return {char_lit,S::escaped_newline};
        mode=char_lit;break;
    default:break;
    }
    if(mode==line){
        if(nl){
            if(escape_break)return {c=='\r'?line_cr:line,S::escaped_newline};
            return {normal,S::normal};
        }
        return {line,S::line_comment};
    }
    if(mode==block_open)return {block,S::block_comment};
    if(mode==block||mode==block_star)
        return {mode==block_star&&c=='/'?normal:c=='*'?block_star:block,S::block_comment};
    if(mode==string_escape||mode==char_escape){
        const bool string=mode==string_escape;
        return {c=='\r'?(string?string_cr:char_cr):(string?string_lit:char_lit),
                nl?S::escaped_newline:string?S::string_literal:S::character_literal};
    }
    if(mode==string_lit||mode==char_lit){
        const bool string=mode==string_lit;
        return {c=='\\'?(string?string_escape:char_escape):
                c==(string?'"':'\'')?normal:mode,string?S::string_literal:S::character_literal};
    }
    if(c=='/'&&i+1<n){
        if(source[i+1]=='/')return {line,S::line_comment};
        if(source[i+1]=='*')return {block_open,S::block_comment};
    }
    if(c=='"')return {string_lit,S::string_literal};
    if(c=='\'')return {char_lit,S::character_literal};
    return {normal,nl&&escape_break?S::escaped_newline:S::normal};
}
inline void note_unsupported(const std::string& source,LexicalStateColumns& out){
    bool line_has_code=false;
    for(std::size_t i=0;i<source.size();++i){
        const auto c=source[i];const auto state=out.states[i];
        if((c=='\n'||c=='\r')&&state!=LexicalState::escaped_newline)line_has_code=false;
        if(state!=LexicalState::normal)continue;
        if(c=='R'&&i+1<source.size()&&source[i+1]=='"')
            out.unsupported.push_back({LexicalUnsupportedKind::raw_string_literal,i});
        if(c=='#'&&!line_has_code)
            out.unsupported.push_back({LexicalUnsupportedKind::preprocessor_directive,i});
        if(c!=' '&&c!='\t'&&c!='\n'&&c!='\r')line_has_code=true;
    }
}
} } }
#undef CX_LEX_HD
