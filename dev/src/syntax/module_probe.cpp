// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_probe.h"
#include "lex/identifier_table.h"
#include <cstring>
#include <utility>

namespace syntax {
namespace {
constexpr std::size_t kModuleNameBytes=4096;
constexpr std::size_t kModuleAttributeBytes=65536;
constexpr uint32_t kModuleNameTokens=256;
constexpr uint32_t kModuleAttributeTokens=8192;
void append_bounded(std::string& out,const char* data,std::size_t length,uint32_t location) {
    if(length>kModuleNameBytes-out.size())
        throw ParseError(location,"module name spelling budget exceeded");
    out.append(data,length);
}
bool word(const ParseToken& token,const char* text) {
    const auto size=std::strlen(text);
    return token.is_identifier() && token.identifier->length==size &&
        std::memcmp(token.identifier->spelling,text,size)==0;
}
// A module/import declaration permits an attribute-specifier-seq.
// Scan balanced token groups without interpreting attribute semantics: that
// belongs to the actual compilation, not the dependency discovery pass.
bool skip_attributes(ParseTokenStream& tokens,uint32_t& next, NativeModuleIntent& result) {
    std::size_t bytes=0;
    while(tokens.peek(next).is(TokenKind::OP_LSQUARE) &&
          tokens.peek(next+1).is(TokenKind::OP_LSQUARE)) {
        if(bytes>kModuleAttributeBytes-2 || next>kModuleAttributeTokens-2)
            throw ParseError(tokens.peek(next).location,"module attribute spelling budget exceeded");
        bytes+=2;
        std::vector<std::string> spellings{"[","["};
        std::vector<TokenKind> close{TokenKind::OP_RSQUARE,TokenKind::OP_RSQUARE};
        next+=2;
        while(!close.empty()) {
            const auto token=tokens.peek(next++);
            if(token.is_end())return false;
            if(next>kModuleAttributeTokens || token.spelling.length>kModuleAttributeBytes-bytes)
                throw ParseError(token.location,"module attribute spelling budget exceeded");
            bytes+=token.spelling.length;
            spellings.emplace_back(token.spelling.text,token.spelling.length);
            if(token.is(close.back())) {close.pop_back();continue;}
            if(token.is(TokenKind::OP_LSQUARE))close.push_back(TokenKind::OP_RSQUARE);
            else if(token.is(TokenKind::OP_LPAREN))close.push_back(TokenKind::OP_RPAREN);
            else if(token.is(TokenKind::OP_LBRACE))close.push_back(TokenKind::OP_RBRACE);
            else if(token.is(TokenKind::OP_RSQUARE)||token.is(TokenKind::OP_RPAREN)||
                    token.is(TokenKind::OP_RBRACE)||(close.size()<=2&&token.is(TokenKind::OP_SEMICOLON)))return false;
        }
        result.attributes.push_back(std::move(spellings));
    }
    return true;
}
bool append_name(ParseTokenStream& tokens,uint32_t& next,std::string& name) {
    auto token=tokens.peek(next);
    if(!token.is_identifier())return false;
    append_bounded(name,token.identifier->spelling,token.identifier->length,token.location);++next;
    while(tokens.peek(next).is(TokenKind::OP_DOT)) {
        append_bounded(name,".",1,tokens.peek(next).location);++next;token=tokens.peek(next);
        if(!token.is_identifier())return false;
        if(next>=kModuleNameTokens)throw ParseError(token.location,"module name token budget exceeded");
        append_bounded(name,token.identifier->spelling,token.identifier->length,token.location);++next;
    }
    return true;
}
}
bool native_module_introducer(const ParseToken& token) {
    return token.is(TokenKind::KW_EXPORT) || word(token,"module") || word(token,"import");
}
std::optional<NativeModuleIntent> inspect_native_module_intent(ParseTokenStream& tokens) {
    uint32_t next=0;
    NativeModuleIntent result;
    result.location=tokens.peek().location;
    if(tokens.peek().is(TokenKind::KW_EXPORT)) {result.exported=true;++next;}
    const auto first=tokens.peek(next);
    const bool module=word(first,"module"),import=word(first,"import");
    if(!module && !import) {
        if(result.exported) {
            result.kind=tokens.peek(next).is(TokenKind::OP_LBRACE)?"export-block":"export-declaration";
            result.recognized_tokens = next + (result.kind=="export-block" ? 1 : 0);
            return result;
        }
        return std::nullopt;
    }
    ++next;
    if(module && tokens.peek(next).is(TokenKind::OP_SEMICOLON)) {
        result.kind="global-module-fragment";
        result.recognized_tokens = next + 1;
        result.complete_introducer = true;
        return result;
    }
    if(import && (tokens.peek(next).flags&kStringLiteral)!=0) {
        const auto token=tokens.peek(next++);
        if(token.spelling.length<=2 || token.spelling.text[0]!='"' ||
           token.spelling.text[token.spelling.length-1]!='"')return std::nullopt;
        for(uint32_t n=1;n+1<token.spelling.length;++n)
            if(token.spelling.text[n]=='"')return std::nullopt;
        append_bounded(result.name,token.spelling.text,token.spelling.length,token.location);
        result.kind="header-unit-import";
    } else if(import && tokens.peek(next).is(TokenKind::OP_LT)) {
        result.name='<';++next;
        for(;!tokens.peek(next).is_end() && !tokens.peek(next).is(TokenKind::OP_GT);++next) {
            const auto token=tokens.peek(next);
            if(token.is(TokenKind::OP_SEMICOLON))return std::nullopt;
            if(next>=kModuleNameTokens)throw ParseError(token.location,"module name token budget exceeded");
            append_bounded(result.name,token.spelling.text,token.spelling.length,token.location);
        }
        if(!tokens.peek(next).is(TokenKind::OP_GT)||result.name.size()==1)return std::nullopt;
        append_bounded(result.name,">",1,tokens.peek(next).location);++next;result.kind="header-unit-import";
    } else if(tokens.peek(next).is(TokenKind::OP_COLON)) {
        ++next;result.name=':';
        if(module && tokens.peek(next).is(TokenKind::KW_PRIVATE)) {
            ++next;result.name+= "private";result.kind="private-module-fragment";
        } else {
            if(!append_name(tokens,next,result.name))return std::nullopt;
            result.kind=import?"partition-import":"module-partition";
        }
    } else {
        if(!append_name(tokens,next,result.name))return std::nullopt;
        if(tokens.peek(next).is(TokenKind::OP_COLON)) {
            append_bounded(result.name,":",1,tokens.peek(next).location);++next;
            if(!append_name(tokens,next,result.name))return std::nullopt;
            result.kind=module?"module-partition":"module-import";
        } else if(module) result.kind=result.exported?"module-interface":"module-implementation";
        else result.kind=result.name=="std" || result.name=="std.compat"?"standard-library-import":"module-import";
    }
    if(result.kind=="private-module-fragment" && !tokens.peek(next).is(TokenKind::OP_SEMICOLON))return std::nullopt;
    if(!skip_attributes(tokens,next,result)||!tokens.peek(next).is(TokenKind::OP_SEMICOLON))return std::nullopt;
    result.written_name=result.name;
    result.recognized_tokens = next + 1;
    result.complete_introducer = true;
    return result;
}
void reject_native_module_declaration(ParseTokenStream& tokens) {
    if (auto intent = inspect_native_module_intent(tokens))
        throw UnsupportedNativeModule(std::move(*intent));
}
}
