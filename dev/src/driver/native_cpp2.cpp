// SPDX-License-Identifier: Apache-2.0
#include "driver/native_cpp2.h"
#include <algorithm>
#include <cerrno>
#include <ostream>
#include <iterator>
#include <stdexcept>
#include <vector>
#if !__STDC_HOSTED__
#include "support/native_regular_input.h"
#elif !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace driver {
namespace {
struct Token {std::string_view text;uint32_t offset;};
struct Rejected {uint32_t offset;const char* message;};
bool alpha(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';}
bool digit(char c){return c>='0'&&c<='9';}
bool identifier(std::string_view t){
    if(t.empty()||!alpha(t.front())||t.front()=='_')return false;
    for(char c:t)if(!alpha(c)&&!digit(c))return false;
    // No C++ keyword or predefined-macro spelling can become a user name.
    constexpr std::string_view reserved[]={"alignas","alignof","and","and_eq","asm","auto","bitand","bitor","bool","break","case","catch","char","char8_t","char16_t","char32_t","class","compl","concept","const","consteval","constexpr","constinit","const_cast","continue","co_await","co_return","co_yield","decltype","default","delete","do","double","dynamic_cast","else","enum","explicit","export","extern","false","float","for","friend","goto","if","inline","int","long","mutable","namespace","new","noexcept","not","not_eq","nullptr","operator","or","or_eq","private","protected","public","register","reinterpret_cast","requires","return","short","signed","sizeof","static","static_assert","static_cast","struct","switch","template","this","thread_local","throw","true","try","typedef","typeid","typename","union","unsigned","using","virtual","void","volatile","wchar_t","while","xor","xor_eq","import","module","in","out","inout","move","forward","linux","unix"};
    return std::find(std::begin(reserved),std::end(reserved),t)==std::end(reserved);
}
void quote(std::ostream& out,std::string_view s){
    constexpr char hex[]="0123456789abcdef";out<<'"';
    for(unsigned char c:s){if(c=='"'||c=='\\')out<<'\\'<<char(c);else if(c<32)out<<"\\u00"<<hex[c>>4]<<hex[c&15];else out<<char(c);}
    out<<'"';
}
struct Parser {
    std::string_view src;
    NativeCpp2Translation& result;
    std::vector<Token> tokens;
    size_t i=0,depth=0;
    explicit Parser(std::string_view s,NativeCpp2Translation& r):src(s),result(r){}
    [[noreturn]] void fail(const char* message){throw Rejected{tokens[i].offset,message};}
    struct Depth {Parser& p;explicit Depth(Parser& p):p(p){if(++p.depth>NativeCpp2Translation::max_depth)p.fail("Cpp2 nesting budget exceeded");}~Depth(){--p.depth;}};
    void lex(){
        uint32_t at=0;
        while(at<src.size()){
            char c=src[at];
            if(c==' '||c=='\t'||c=='\r'||c=='\n'){++at;continue;}
            if(c=='/'&&at+1<src.size()&&src[at+1]=='/'){at+=2;while(at<src.size()&&src[at]!='\n')++at;continue;}
            if(c=='/'&&at+1<src.size()&&src[at+1]=='*'){
                const auto start=at;at+=2;while(at+1<src.size()&&!(src[at]=='*'&&src[at+1]=='/'))++at;
                if(at+1>=src.size())throw Rejected{start,"unterminated Cpp2 comment"};at+=2;continue;
            }
            uint32_t start=at++;
            if(alpha(c)){while(at<src.size()&&(alpha(src[at])||digit(src[at])))++at;}
            else if(digit(c)){
                while(at<src.size()&&digit(src[at]))++at;
                if(at<src.size()&&(src[at]=='u'||src[at]=='U'))++at;
                if((at<src.size()&&alpha(src[at]))||(c=='0'&&at>start+1&&digit(src[start+1])))
                    throw Rejected{start,"unsupported Cpp2 integer literal"};
            }else {
                constexpr std::string_view unsupported[]={"++","--","+=","-=","*=","/=","%=","&=","|=","^=","::"};
                if(at<src.size()&&std::find(std::begin(unsupported),std::end(unsupported),src.substr(start,2))!=std::end(unsupported))
                    throw Rejected{start,"unsupported Cpp2 compound token"};
                constexpr std::string_view pair[]={"->","==","!=","<=",">=","&&","||","<<",">>"};
                if(at<src.size()&&std::find(std::begin(pair),std::end(pair),src.substr(start,2))!=std::end(pair)){
                    ++at;
                    if((src.substr(start,2)=="<<"||src.substr(start,2)==">>")&&at<src.size()&&src[at]=='=')
                        throw Rejected{start,"unsupported Cpp2 compound token"};
                }
                else if(std::string_view(":(){}=;,!~+-*/%<>&|^").find(c)==std::string_view::npos)
                    throw Rejected{start,"unsupported Cpp2 source token"};
            }
            if(tokens.size()>=NativeCpp2Translation::max_tokens)throw Rejected{start,"Cpp2 token budget exceeded"};
            tokens.push_back({src.substr(start,at-start),start});++result.tokens;
        }
        tokens.push_back({{},uint32_t(src.size())});
    }
    Token take(){return tokens[i++];}
    Token require(std::string_view expected){if(tokens[i].text!=expected)fail("unexpected Cpp2 token");return take();}
    Token name(){if(!identifier(tokens[i].text))fail("expected supported Cpp2 identifier");return take();}
    bool is(std::string_view t)const{return tokens[i].text==t;}
    void space(){result.map.append(result.generated," ",UINT32_MAX,0,false);}
    void emit(Token t){result.map.append(result.generated,t.text,t.offset,uint32_t(t.text.size()),true);++result.exact_tokens;space();}
    void synth(std::string_view t,Token anchor){result.map.append(result.generated,t,anchor.offset,uint32_t(anchor.text.size()),false);++result.synthetic_tokens;space();}
    std::vector<Token> type(){
        if(is("unsigned")){auto a=take();return {a,require("int")};}
        if(is("int")||is("bool"))return {take()};
        fail("unsupported Cpp2 scalar type");
    }
    void emit_type(const std::vector<Token>& t){for(auto x:t)emit(x);}
    static int precedence(std::string_view t){
        if(t=="||")return 1;if(t=="&&")return 2;if(t=="|")return 3;if(t=="^")return 4;if(t=="&")return 5;
        if(t=="=="||t=="!=")return 6;if(t=="<"||t==">"||t=="<="||t==">=")return 7;
        if(t=="<<"||t==">>")return 8;if(t=="+"||t=="-")return 9;
        if(t=="*"||t=="/"||t=="%")return 10;return 0;
    }
    void primary(){
        Depth guard(*this);
        if(is("+")||is("-")||is("!")||is("~")){emit(take());primary();return;}
        if(is("(")){emit(take());expression();emit(require(")"));return;}
        auto t=tokens[i];
        if(t.text.empty())fail("expected Cpp2 scalar expression");
        if(digit(t.text.front())||is("true")||is("false")){emit(take());return;}
        emit(name());
        if(is("(")){
            emit(take());if(!is(")")){expression();while(is(",")){emit(take());expression();}}emit(require(")"));
        }
    }
    void expression(int min=1){
        Depth guard(*this);primary();
        while(precedence(tokens[i].text)>=min){int p=precedence(tokens[i].text);emit(take());expression(p+1);}
    }
    void block(){
        Depth guard(*this);emit(require("{"));
        while(!is("}")){if(tokens[i].text.empty())fail("unterminated Cpp2 block");statement();}
        emit(take());
    }
    void statement(){
        Depth guard(*this);++result.statements;
        if(is("return")){emit(take());expression();emit(require(";"));return;}
        if(is("if")){emit(take());emit(require("("));expression();emit(require(")"));block();if(is("else")){emit(take());block();}return;}
        if(is("{")){block();return;}
        auto n=name();
        if(is(":")){take();auto t=type();emit_type(t);emit(n);emit(require("="));expression();emit(require(";"));return;}
        emit(n);emit(require("="));expression();emit(require(";"));
    }
    void function(){
        auto n=name();require(":");auto opening=require("(");
        struct Parameter {Token name;std::vector<Token> type;Token comma;bool has_comma=false;};
        std::vector<Parameter> params;
        if(!is(")")){
            while(true){
                if(is("in"))take();auto p=name();require(":");auto t=type();
                params.push_back({p,std::move(t),{},false});++result.parameters;
                if(!is(","))break;params.back().comma=take();params.back().has_comma=true;
            }
        }
        auto closing=require(")");require("->");auto ret=type();auto eq=require("=");
        emit_type(ret);emit(n);emit(opening);
        for(const auto& p:params){synth("const",p.name);emit_type(p.type);emit(p.name);if(p.has_comma)emit(p.comma);}
        emit(closing);
        if(is("{"))block();
        else {synth("{",eq);synth("return",eq);++result.statements;expression();emit(require(";"));synth("}",eq);}
        result.map.append(result.generated,"\n",UINT32_MAX,0,false);
        ++result.functions;
    }
    void parse(){
        lex();
        if(tokens.front().text.empty())fail("empty Cpp2 translation unit");
        while(!tokens[i].text.empty()){
            if(result.functions>=NativeCpp2Translation::max_functions)fail("Cpp2 function budget exceeded");
            function();
        }
    }
};
}
bool translate_native_cpp2(std::string_view source,NativeCpp2Translation& r){
    r={};
    if(source.size()>NativeCpp2Translation::max_source_bytes){r.error="Cpp2 source byte budget exceeded";return false;}
    r.map.reset(source);
    try{Parser(source,r).parse();return true;}
    catch(const Rejected& e){r.error_offset=e.offset;r.error=e.message;return false;}
}
bool NativeCpp2Translation::write(std::ostream& out,std::string_view source,std::string_view object,uint64_t object_bytes,uint32_t edition,bool strict) const{
    if(!error.empty()||functions==0||generated.empty())return false;
    out<<"{\"schema\":\"cxc.native-cpp2.v1\",\"scope\":\"native-cpp2-scalar-v1\",\"accepted\":true,\"source\":";
    quote(out,source);out<<",\"object\":";quote(out,object);out<<",\"objectBytes\":"<<object_bytes<<",\"cxxEdition\":"<<edition<<",\"strict\":"<<(strict?"true":"false");
    out<<",\"sourceBytes\":"<<map.original().size()<<",\"generatedBytes\":"<<generated.size()<<",\"tokens\":"<<tokens
       <<",\"functions\":"<<functions<<",\"parameters\":"<<parameters<<",\"statements\":"<<statements
       <<",\"exactMappedTokens\":"<<exact_tokens<<",\"syntheticTokens\":"<<synthetic_tokens
       <<",\"mappedCopiedBytes\":"<<map.copied_bytes()<<",\"mappedAnchoredBytes\":"<<map.anchored_bytes()
       <<",\"unmappedBytes\":"<<map.unmapped_bytes()<<",\"mapSegments\":"<<map.segment_count()
       <<",\"mapPointQueries\":"<<map.point_queries()<<",\"mapPointReuses\":"<<map.point_reuses()
       <<",\"mapRangeQueries\":"<<map.range_queries()<<",\"mapLookupSteps\":"<<map.lookup_steps()<<"}";
    return bool(out);
}
bool read_native_cpp2_source(const std::string& path,std::string& raw,FileIdentity& identity,std::string& error){
#ifdef _WIN32
    (void)path;(void)raw;(void)identity;error="native Cpp2 currently requires Linux host";return false;
#else
#if __STDC_HOSTED__
    const int fd=::open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NONBLOCK);
    if(fd<0){error="cannot open Cpp2 source";return false;}
    struct Guard{int fd;~Guard(){::close(fd);}} guard{fd};
    struct stat st{};
    if(::fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<0){error="Cpp2 source must be a regular file";return false;}
    const uint64_t size=st.st_size,device=st.st_dev,inode=st.st_ino;
#else
    cxc::support::NativeRegularInput input(path);
    if(input.invalid_file()){error="Cpp2 source must be a regular file";return false;}
    if(!input.file()){error="cannot open Cpp2 source";return false;}
    const uint64_t size=input.info().size,device=input.info().device,inode=input.info().inode;
#endif
    if(size>NativeCpp2Translation::max_source_bytes){error="Cpp2 source byte budget exceeded";return false;}
    identity={device,inode};
    raw.clear();raw.reserve(size_t(size));char bytes[4096];
    for(;;){
#if __STDC_HOSTED__
        const auto n=::read(fd,bytes,sizeof bytes);
        if(n<0){if(errno==EINTR)continue;error="cannot read Cpp2 source";return false;}
#else
        const auto n=std::fread(bytes,1,sizeof bytes,input.file());
        if(std::ferror(input.file())){error="cannot read Cpp2 source";return false;}
#endif
        if(n==0)break;
        if(size_t(n)>NativeCpp2Translation::max_source_bytes-raw.size()){error="Cpp2 source byte budget exceeded";return false;}
        raw.append(bytes,size_t(n));
    }
    return true;
#endif
}
}
