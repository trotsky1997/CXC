// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>

struct Identifier;
namespace syntax { struct Decl; }
namespace sema {
struct Scope;
struct Binding;
struct SemanticGraph;
enum class LookupFilter : uint8_t;
struct LookupResult;

// The observer borrows the result at the return boundary. It cannot
// perform a second lookup or influence the definition-point cutoff.
struct OrdinaryLookupObserver
{
	virtual void lookup(bool qualified, const Scope*, const Identifier*, LookupFilter,
		uint32_t limit, const LookupResult&) = 0;

protected:
	~OrdinaryLookupObserver() = default;
};

// Owned by the ordinary module action and borrowed only while this
// analysis is live. An introduction can reuse an existing binding, so it
// cannot be inferred from an increase in the declaration count.
struct OrdinaryModuleEvents {
    const syntax::Decl* active=nullptr;
    uint32_t last_closed_ordinal=0;
    struct Frame {
        OrdinaryModuleEvents* sink;
        const syntax::Decl* saved;
        Frame(OrdinaryModuleEvents* events,const syntax::Decl& current)
            : sink(events),saved(events?events->active:nullptr) {
            if(sink)sink->active=&current;
        }
        ~Frame(){if(sink)sink->active=saved;}
    };
    virtual void boundary(uint32_t,SemanticGraph&)=0;
    virtual void bind(Scope&,Binding&)=0;
    virtual void introduce(Scope&,Binding&,uint32_t)=0;
protected:
    ~OrdinaryModuleEvents()=default;
};
}
