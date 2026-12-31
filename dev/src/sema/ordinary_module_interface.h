// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sema/ordinary_module_events.h"
#include "sema/semantic_graph.h"
#include "sema/lookup.h"
#include "syntax/ordinary_module_graph.h"
#include <map>
#include <set>
#include <memory>
#include <ostream>

namespace sema {
struct OrdinaryModuleExport {
    std::string name,kind,type,file;
    uint32_t line=0,column=0;
    bool operator==(const OrdinaryModuleExport&)const=default;
};
struct OrdinaryModuleEdge {
    std::string name;
    bool reexport=false;
    bool operator==(const OrdinaryModuleEdge&)const=default;
};
struct OrdinaryModuleInterface {
    std::string module,source,digest;
    std::vector<OrdinaryModuleEdge> imports;
    std::vector<OrdinaryModuleExport> exports;
    bool operator==(const OrdinaryModuleInterface&)const=default;
};

struct OrdinaryPrivateProof {
    std::string reason,literal;
    size_t unit=0;
    uint32_t literal_location=0;
    uint64_t device=0,inode=0,after_return=0,offset=0;
};

// Bindings live only during this semantic action. No pointer, entity
// ordinal or allocator identity is serialized into the public interface.
class OrdinaryModuleAnalysis final : public OrdinaryModuleEvents, public NameLookup::DefinitionView {
public:
    explicit OrdinaryModuleAnalysis(const syntax::OrdinaryModuleGraph&);
    ~OrdinaryModuleAnalysis();
    void observe_queries(SemanticGraph&);
    const FunctionEntity* prove_private(const std::string&,const SemanticGraph&,OrdinaryPrivateProof&)const;
    void write_queries(std::ostream&,const syntax::TranslationUnit&,uint32_t edition,bool exceptions);
    void boundary(uint32_t,SemanticGraph&)override;
    void bind(Scope&,Binding&)override;
    void introduce(Scope&,Binding&,uint32_t)override;
    std::vector<OrdinaryModuleInterface> interfaces;
private:
    struct Queries;
    std::unique_ptr<Queries> queries;
    struct Entry {
        Scope* scope;
        Binding* binding;
        size_t origin;
        std::string file;
    };
    struct Exposed { Scope* scope;Binding* binding;OrdinaryModuleExport record; };
    const syntax::OrdinaryModuleGraph& sources;
    std::set<const Entity*> predeclared;
    std::vector<Entry> declarations;
    std::map<std::string,std::vector<Exposed>> exports;
    std::vector<Exposed> pending;
    std::map<Scope*,std::set<const Entity*>> published;
    std::map<Scope*,std::map<const Identifier*,NameEntry>> hidden;
    size_t index=0;
    bool started=false,exporting=false;
    struct DefinitionPoint {uint32_t ordinal;std::map<uint64_t,NameEntry> names;};
    std::vector<DefinitionPoint> points;
    void remember(SemanticGraph&);
    const NameEntry* at(uint32_t,uint64_t,const NameEntry*)const override;
    void publish(Scope&,Binding&,uint32_t);
    void expose(const Exposed&);
    void visibility(SemanticGraph&,bool);
    void finish();
};
}
