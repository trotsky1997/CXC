// SPDX-License-Identifier: Apache-2.0
#include "support/content_sha256.h"
#include "preprocess/source/tu_dependency_facts.h"
#include <algorithm>
#include <cstring>
#include <limits>

namespace syntax {
namespace {
std::string module_digest(const std::string& bytes) {
    uint8_t raw[32];
    cxc::content_identity::sha256_bytes(reinterpret_cast<const uint8_t*>(bytes.data()),bytes.size(),raw);
    constexpr char digits[]="0123456789abcdef";
    std::string result;
    for(auto b:raw){result+=digits[b>>4];result+=digits[b&15];}
    return result;
}
void module_field(std::string& digest,uint32_t value) {
    for(unsigned i=0;i<4;++i)digest+=char(value>>(8*i));
}
void module_field(std::string& digest,const std::string& value) {
    module_field(digest,static_cast<uint32_t>(value.size()));digest+=value;
}
}

// Load each independently preprocessed unit through the native parser.
// Separate macro tables persist for the entire compilation. Interned C++
// identifiers are shared only after preprocessing, when their identity is
// required by the common namespace, declaration and canonical type tables.
bool SyntaxUnit::parse_ordinary_graph(OrdinaryModuleGraph& graph,const PreprocessorOptions& options,
                                      NativeTuDependencyFacts* facts,void* context,
                                      Preprocessor::DiagnosticObserver observer) {
    using Group=OrdinaryModuleGraph;
    if(graph.units.empty()||graph.units.size()>Group::max_units)
        throw ParseError(0,"ordinary module graph exceeds the supported unit count");
    graph.local=&preprocessor_;
    module_graph_=&graph;
    parser_.set_source_positions(graph);
    std::vector<Decl*> joined;
    std::vector<ParseToken> prelude;
    const Preprocessor* owner=&preprocessor_;
    try {
        while(!tokens_.peek().is_end()&&tokens_.location()>=builtin_begin()&&tokens_.location()<builtin_end()) {
            prelude.push_back(tokens_.peek());
            tokens_.advance();
        }
        uint64_t ordinal=prelude.size();
        for(size_t idx=0;idx<graph.units.size();++idx) {
            auto& module=graph.units[idx];
            const bool local=idx+1==graph.units.size();
            SyntaxUnit* origin=this;
            if(!local) {
                graph.imported.push_back(std::make_unique<SyntaxUnit>(options,module.source,false,facts));
                origin=graph.imported.back().get();
                if(context&&observer)origin->observe_diagnostics(context,observer);
            }
            auto& stream=origin->tokens_;
            const auto& positions=origin->preprocessor_;
            owner=&positions;
            const uint32_t base=local?0:static_cast<uint32_t>(idx+1)*Group::stride;
            std::vector<ParseToken> run;
            if(!idx)run=prelude;
            std::map<std::string,std::string> files;
            std::string whole,last;
            const Group::Header* shared=nullptr;
            std::map<std::string,std::vector<ParseToken>> suffixes;
            auto physical=[&](const std::string& path) {
                Group::Identity id{};
                std::string image;
                if(!facts||!facts->observed_identity(path,id.first,id.second,image))
                    throw ParseError(0,"unobserved file identity in ordinary module");
                return std::make_pair(id,image);
            };
            // Anchor the interface to both its raw source images (including
            // macro-only headers) and to the resulting preprocessed tokens.
            module_field(whole,physical(module.source).second);
            for(;;) {
                auto tok=stream.peek();
                if(tok.is_end())break;
                const auto absolute=stream.absolute_position();
                stream.advance();
                if(!local&&tok.location>=origin->builtin_begin()&&tok.location<origin->builtin_end())continue;
                if(stream.pack_at(absolute)||stream.visibility_at(absolute).specified)
                    throw ParseError(tok.location+base,"ordinary module does not support layout or visibility pragmas");
                if(tok.location>=Group::stride||++graph.tokens>8000000 ||
                   (graph.bytes+=tok.spelling.length)>64*1024*1024)
                    throw ParseError(0,"ordinary module source or token budget exceeded");
                const auto file=positions.file_of(tok.location);
                if(file.empty()||file.size()>4096)throw ParseError(tok.location+base,"unknown ordinary module origin");
                if(file!=last) {
                    module_field(whole,file);
                    last=file;
                    shared=nullptr;
                    if(file!=module.source) {
                        const auto prior=graph.headers.find(physical(file).first);
                        if(prior!=graph.headers.end())shared=&prior->second;
                    }
                }
                auto& signature=files[file];
                // Only the digest uses this coordinate. Parser, diagnostics
                // and typed export locations retain their original offsets.
                module_field(whole,positions.module_digest_location(tok.location));
                module_field(whole,static_cast<uint32_t>(signature.size()));
                signature+=char(tok.kind);
                signature+=char(tok.flags);
                module_field(signature,tok.spelling.length);
                signature.append(tok.spelling.text,tok.spelling.length);
                if(shared&&signature.size()<=shared->bytes)continue;
                if(!local && tok.is_identifier())
                    tok.identifier=identifiers().intern(tok.identifier->spelling,tok.identifier->length);
                tok.location+=base;
                if(shared)suffixes[file].push_back(tok);
                run.push_back(tok);
            }
            for(const auto& h:origin->dependency_headers(true)) {
                module.headers.insert(h);
                module_field(whole,h);
                module_field(whole,physical(h).second);
            }
            for(const auto& [path,tokens]:files) {
                const auto digest=module_digest(tokens);
                module_field(whole,path);module_field(whole,digest);
                if(path==module.source)continue;
                if(!module.headers.count(path))throw ParseError(0,"untracked source name in ordinary module");
                auto prior=graph.headers.emplace(physical(path).first,Group::Header{path,digest,tokens.size()});
                if(!prior.second && prior.first->second.digest!=digest) {
                    // A header may conditionally append a convenience
                    // namespace of using-declarations in non-module use.
                    // The shared definitions must still be byte-identical
                    // tokens. Admit only a separately parsed using group
                    // after that prefix, then analyze it in the real TU.
                    const auto& original=prior.first->second;
                    const auto ext=suffixes.find(path);
                    if(tokens.size()<=original.bytes||module_digest(tokens.substr(0,original.bytes))!=original.digest||
                       ext==suffixes.end()||ext->second.empty())
                        throw ParseError(0,("different declaration tokens for one shared module header: "+path).c_str());
                    const auto& extra=ext->second;
                    const auto* body=arena_.copy_array(extra.data(),extra.size());
                    tokens_.push_run({body,static_cast<uint32_t>(extra.size()),ordinal});
                    ordinal+=extra.size();
                    const auto* parsed=parser_.parse_translation_unit();
                    tokens_.pop_run();
                    if(!parsed||parsed->declarations.size==0)
                        throw ParseError(extra.front().location,"unsupported shared header suffix");
                    for(const auto* declaration:parsed->declarations)
                        if(!ordinary_using_group(*declaration))
                            throw ParseError(declaration->location,"non-using declaration differs in a shared module header");
                }
                // A spelling such as dir/../common.hpp and the direct
                // spelling may name exactly one observed regular file.
                module.headers.insert(prior.first->second.path);
            }
            const auto digest=module_digest(whole);
            if(!local&&digest!=module.digest)throw ParseError(0,"ordinary module source differs from its typed interface");
            module.digest=digest;
            // Replay exactly one complete provider, never a concatenated
            // source buffer. The parser keeps delayed member body runs.
            auto* saved=arena_.copy_array(run.data(),run.size());
            module.parser_tokens={saved,static_cast<uint32_t>(run.size()),ordinal};
            tokens_.push_run(module.parser_tokens);
            ordinal+=run.size();
            OrdinaryModuleSyntax current;
            if(!parse_ordinary_module(module.document,module.name,current))return false;
            tokens_.pop_run();
            if(!idx)joined=current.prelude;
            module.begin=static_cast<uint32_t>(joined.size());
            module.purview=module.begin;
            for(const auto& e:module.document.declarations) {
                if(e.fragment==WrittenModuleFragment::Global)++module.purview;
                joined.push_back(const_cast<Decl*>(e.declaration));
            }
            module.end=static_cast<uint32_t>(joined.size());
        }
        tree_=arena_.allocate_array<TranslationUnit>(1);
        tree_->declarations={arena_.copy_array(joined.data(),joined.size()),static_cast<uint32_t>(joined.size())};
        return true;
    } catch(const ParseError& e) {
        if(context&&observer)observer(context,graph,e.location(),"parse","error",e.what());
        error_=describe(e.location(),e.what());
    } catch(const PreprocessError& e) {
        if(context&&observer)observer(context,*owner,e.location(),"preprocess","error",e.what());
        error_=owner->describe(e);
    } catch(const SourceError& e) {
        if(context&&observer)observer(context,*owner,owner->source_error_location(e),"lex","error",e.what());
        error_=owner->describe(e);
    }
    return false;
}
}
