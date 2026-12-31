// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "syntax/module_intent_document.h"
#include "syntax/syntax_unit.h"
#include <memory>
#include <map>
#include <set>

namespace syntax {
// This ABI transports global C++ declarations. A declaration attached
// to a named module would instead need the module's linkage and mangling.
inline bool ordinary_using_group(const syntax::Decl& d) {
    if(d.kind==syntax::DeclKind::UsingDeclaration)return true;
    if(d.kind!=syntax::DeclKind::Namespace)return false;
    const auto& group=static_cast<const syntax::NamespaceDecl&>(d);
    if(!group.name||group.is_inline||group.attributes)return false;
    for(const auto* item:group.declarations)if(!ordinary_using_group(*item))return false;
    return true;
}

// An ordinary interface is source-backed. Retain all preprocessor owners
// through semantic analysis, template instantiation and lowering. Each unit
// has a distinct source location range even when its primary path is equal
// to a header reachable through another unit.
struct OrdinaryModuleSource {
    std::string name,source,digest;
    std::set<std::string> headers;
    ModuleIntentDocument document;
    uint32_t begin=0,purview=0,end=0;
    // Borrow the immutable run already retained by the parser arena.
    TokenRun parser_tokens{};
};
class OrdinaryModuleGraph final : public SourcePositions {
public:
    static constexpr uint32_t stride=1u<<26;
    static constexpr uint32_t max_units=32;
    std::vector<OrdinaryModuleSource> units;
    const Preprocessor& owner(uint32_t at) const {
        return at<stride || at==UINT32_MAX ? *local : imported.at(at/stride-1)->preprocessor_;
    }
    static uint32_t offset(uint32_t at){return at==UINT32_MAX?at:at%stride;}
    std::string describe(uint32_t at,const char* detail)const{return owner(at).describe(offset(at),detail);}
    std::string file_of(uint32_t at)const override{return owner(at).file_of(offset(at));}
    uint64_t line_of(uint32_t at)const override{return owner(at).line_of(offset(at));}
    uint64_t column_of(uint32_t at)const override{return owner(at).column_of(offset(at));}
    bool written_identifier_range(uint32_t at,const std::string& value,WrittenIdentifierRange& range)const override{
        return owner(at).written_identifier_range(offset(at),value,range);
    }
    bool in_system_header(uint32_t at)const override{return owner(at).in_system_header(offset(at));}
    bool has_diagnostic_location(uint32_t at)const override{return owner(at).has_diagnostic_location(offset(at));}
    bool diagnostic_token_end(uint32_t at,uint32_t& end)const override {
        if(!owner(at).diagnostic_token_end(offset(at),end) || end>=stride)return false;
        end+=at-offset(at);return true;
    }
    bool allow_cxx_extension(uint32_t at,uint8_t edition,const char* message,bool suppress)const override {
        return owner(at).allow_cxx_extension(offset(at),edition,message,suppress);
    }
    bool allow_c_extension(uint32_t at,CEdition edition,const char* message)const override {
        return owner(at).allow_c_extension(offset(at),edition,message);
    }
    bool allow_gnu_c_extension(uint32_t at,const char* message)const override {
        return owner(at).allow_gnu_c_extension(offset(at),message);
    }
    void diagnose_c23_literal_ucn(uint32_t at)const override{owner(at).diagnose_c23_literal_ucn(offset(at));}
    void diagnose_c23_binary_literal(const PPToken& token)const override{local->diagnose_c23_binary_literal(token);}
    void diagnose_c90_hex_float(uint32_t at)const override{owner(at).diagnose_c90_hex_float(offset(at));}
private:
    friend class SyntaxUnit;
    const Preprocessor* local=nullptr;
    std::vector<std::unique_ptr<SyntaxUnit>> imported;
    struct Header {std::string path,digest;size_t bytes;};
    using Identity=std::pair<uint64_t,uint64_t>;
    std::map<Identity,Header> headers;
    uint64_t tokens=0,bytes=0;
};
}
