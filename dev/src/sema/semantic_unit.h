#pragma once

#include <cstdint>
#include <vector>

#include "ir_symbol_model.h"
#include "sema/lookup.h"
#include "sema/semantic_graph.h"
#include "sema/type_table.h"
#include "support/memory/arena.h"
#include "support/pointer_map.h"
#include "support/telemetry.h"

namespace syntax { struct Decl; struct ClassSpecifier; struct DeductionGuideDecl; }

namespace sema {

struct CoroutineFacts;
struct RuntimeTypeEvaluation;

// Sparse witnessed successful concrete scalar call evaluations, not
// a promise that a runtime expression can be replaced by this value.
struct ConstantCallProof
{
	const FunctionEntity* function;
	const Type* type;
	uint64_t bits;
	bool stable;
};

// Sparse actual dependent-base observation for a written one-argument OR
// template-id. No semantic changes; conflicting site identity is unusable.
struct LogicalOrBaseObservations
{
    const Type* find(const void* site) const
    {
        if(!site)return nullptr;
        const auto i=sites.find(site);
        return i==PointerMap::kMissing?nullptr:types[i];
    }
    void remember(const void* site,const Type* type)
    {
        if(!site||!type)return;
        const auto i=sites.find(site);
        if(i!=PointerMap::kMissing) {
            if(types[i]!=type)types[i]=nullptr;
            return;
        }
        if(types.size()>=PointerMap::kMissing)return;
        sites.set(site,static_cast<uint32_t>(types.size()));types.push_back(type);
    }
private:
    PointerMap sites;
    std::vector<const Type*> types;
};

// Exact actual concrete class IsSame fold and successful namespace
// static_assert observation; no forced type/body evaluation.
struct ClassIdentityAssertionObservation {
    const Type* first=nullptr;
    const Type* second=nullptr;
    const Type* result=nullptr;
    uint64_t bits=0;
    const syntax::Decl* assertion=nullptr;
    const Scope* scope=nullptr;
};
struct ClassIdentityAssertionObservations {
    const ClassIdentityAssertionObservation* find(const void* site)const {
        if(!site)return nullptr;
        const auto i=sites.find(site);
        return i==PointerMap::kMissing||!rows[i].first?nullptr:&rows[i];
    }
    void remember_fold(const void* site,const Type* first,const Type* second,const Type* result,uint64_t bits) {
        if(!site||!first||!second||!result||!first->canonical||!second->canonical||!result->canonical||bits>1)return;
        first=first->canonical;second=second->canonical;result=result->canonical;
        const auto i=sites.find(site);
        if(i!=PointerMap::kMissing) {
            auto& old=rows[i];if(old.first!=first||old.second!=second||old.result!=result||old.bits!=bits)old={};
            return;
        }
        if(rows.size()>=PointerMap::kMissing)return;
        sites.set(site,static_cast<uint32_t>(rows.size()));
        rows.push_back({first,second,result,bits});
    }
    void remember_assertion(const void* site,const syntax::Decl* assertion,const Scope* scope,const Type* result,uint64_t bits) {
        const auto i=sites.find(site);
        if(i==PointerMap::kMissing)return;
        auto& old=rows[i];
        if(!old.first)return;
        if(!assertion||!scope||!result||old.result!=result->canonical||old.bits!=bits||
           (old.assertion&&(old.assertion!=assertion||old.scope!=scope))) {old={};return;}
        old.assertion=assertion;old.scope=scope;
    }
private:
    PointerMap sites;
    std::vector<ClassIdentityAssertionObservation> rows;
};

// Exact actual trivial-copy fold and selected base observations only.
// A reused site with differing semantic identity is permanently unusable.
struct TrivialCopyFold {
    const Type* operand=nullptr;
    const Type* result=nullptr;
    uint64_t bits=0;
};
struct TrivialCopyBase {
    const syntax::Expr* expression=nullptr;
    const Type* type=nullptr;
};
struct TrivialCopyObservations {
    const TrivialCopyFold* find_fold(const void* site) const {
        if(!site)return nullptr;
        const auto i=fold_sites.find(site);
        return i==PointerMap::kMissing||!folds[i].operand?nullptr:&folds[i];
    }
    const TrivialCopyBase* find_base(const void* site) const {
        if(!site)return nullptr;
        const auto i=base_sites.find(site);
        return i==PointerMap::kMissing||!bases[i].type?nullptr:&bases[i];
    }
    void remember_fold(const void* site,const Type* operand,const Type* result,uint64_t bits) {
        if(!site||!operand||!result||bits>1||!operand->canonical||!result->canonical)return;
        operand=operand->canonical;result=result->canonical;
        const auto i=fold_sites.find(site);
        if(i!=PointerMap::kMissing) {
            auto& f=folds[i];if(f.operand!=operand||f.result!=result||f.bits!=bits)f={};return;
        }
        if(folds.size()>=PointerMap::kMissing)return;
        fold_sites.set(site,static_cast<uint32_t>(folds.size()));folds.push_back({operand,result,bits});
    }
    void remember_base(const void* site,const syntax::Expr* expr,const Type* type) {
        if(!site||!expr||!type)return;
        const auto i=base_sites.find(site);
        if(i!=PointerMap::kMissing) {
            auto& b=bases[i];if(b.expression!=expr||b.type!=type)b={};return;
        }
        if(bases.size()>=PointerMap::kMissing)return;
        base_sites.set(site,static_cast<uint32_t>(bases.size()));bases.push_back({expr,type});
    }
private:
    PointerMap fold_sites,base_sites;
    std::vector<TrivialCopyFold> folds;
    std::vector<TrivialCopyBase> bases;
};

// Sparse witnessed actual clone/assertion and layout-query observations.
// No semantic creation or re-evaluation. Conflicting identities tombstone.
struct ExpectedAlternativeAssertObservation {
    const ClassEntity* owner=nullptr;
    const syntax::Decl* original=nullptr;
    const syntax::Decl* concrete=nullptr;
    const Type* result=nullptr;
    uint64_t bits=0;
    uint64_t new_demands=0;
    const VariableEntity* first=nullptr;
    const VariableEntity* second=nullptr;
    uint64_t consumed=0;
    const VariableEntity* consumed_first=nullptr;
    const VariableEntity* consumed_second=nullptr;
};
struct ExpectedAlternativeValueObservation {
    const syntax::Expr* expression=nullptr;
    const syntax::Expr* id=nullptr;
    const VariableEntity* variable=nullptr;
    uint64_t bits=0,new_demands=0;
    const VariableEntity* first=nullptr;
    const VariableEntity* last=nullptr;
    uint64_t consumed=0;
    const VariableEntity* consumed_member=nullptr;
};
struct ExpectedAlternativeLayoutObservation {
    const ClassEntity* owner=nullptr;
    const Type* operand=nullptr;
    const Type* result=nullptr;
    uint64_t bits=0;
};
struct ExpectedAlternativeObservations {
    const ExpectedAlternativeAssertObservation* assertion(const void* site) const {
        const auto i=assert_sites.find(site);
        return i==PointerMap::kMissing||!assertions[i].owner?nullptr:&assertions[i];
    }
    const ExpectedAlternativeLayoutObservation* layout(const void* site) const {
        const auto i=layout_sites.find(site);
        return i==PointerMap::kMissing||!layouts[i].owner?nullptr:&layouts[i];
    }
    void remember_assert(const void* site,const ClassEntity* owner,const syntax::Decl* original,
        const syntax::Decl* concrete,const Type* result,uint64_t bits,uint64_t new_demands,const VariableEntity* first,const VariableEntity* second,
        uint64_t consumed=0,const VariableEntity* consumed_first=nullptr,const VariableEntity* consumed_second=nullptr) {
        if(!site||!owner||!original||!concrete||original==concrete||!result||!result->canonical||bits!=1||
           consumed>2||bool(consumed_first)!=bool(consumed)||bool(consumed_second)!=(consumed==2)||
           (consumed==2&&consumed_first==consumed_second))return;
        result=result->canonical;
        const auto i=assert_sites.find(site);
        if(i!=PointerMap::kMissing) {
            auto& x=assertions[i];
            if(x.owner!=owner||x.original!=original||x.concrete!=concrete||x.result!=result||x.bits!=bits||x.new_demands!=new_demands||x.first!=first||x.second!=second||
               x.consumed!=consumed||x.consumed_first!=consumed_first||x.consumed_second!=consumed_second)x={};
            return;
        }
        if(assertions.size()>=PointerMap::kMissing)return;
        assert_sites.set(site,static_cast<uint32_t>(assertions.size()));assertions.push_back({owner,original,concrete,result,bits,new_demands,first,second,consumed,consumed_first,consumed_second});
    }
    void remember_layout(const void* site,const ClassEntity* owner,const Type* operand,const Type* result,uint64_t bits) {
        if(!site||!owner||!operand||!operand->canonical||!result||!result->canonical||!bits)return;
        operand=operand->canonical;result=result->canonical;
        const auto i=layout_sites.find(site);
        if(i!=PointerMap::kMissing) {
            auto& x=layouts[i];
            if(x.owner!=owner||x.operand!=operand||x.result!=result||x.bits!=bits)x={};
            return;
        }
        if(layouts.size()>=PointerMap::kMissing)return;
        layout_sites.set(site,static_cast<uint32_t>(layouts.size()));layouts.push_back({owner,operand,result,bits});
    }
    void remember_value(const VariableEntity* variable,const syntax::Expr* expression,const syntax::Expr* id,
        uint64_t bits,uint64_t new_demands,const VariableEntity* first,const VariableEntity* last,
        uint64_t consumed=0,const VariableEntity* consumed_member=nullptr) {
        if(!variable||!expression||!id||bits!=2||consumed>1||bool(consumed_member)!=bool(consumed)||
           (consumed&&consumed_member!=variable))return;
        const auto i=value_sites.find(variable);
        if(i!=PointerMap::kMissing) {
            auto& x=values[i];
            if(x.expression!=expression||x.id!=id||x.variable!=variable||x.bits!=bits||
               x.new_demands!=new_demands||x.first!=first||x.last!=last||x.consumed!=consumed||x.consumed_member!=consumed_member)x={};
            return;
        }
        if(values.size()>=PointerMap::kMissing)return;
        value_sites.set(variable,static_cast<uint32_t>(values.size()));values.push_back({expression,id,variable,bits,new_demands,first,last,consumed,consumed_member});
    }
    const ExpectedAlternativeValueObservation* value(const VariableEntity* variable) const {
        const auto i=value_sites.find(variable);return i==PointerMap::kMissing||!values[i].variable?nullptr:&values[i];
    }
    void remember_copy(const ClassEntity* owner,const syntax::ClassSpecifier* pattern,const syntax::ClassSpecifier* concrete) {
        if(!owner||!pattern||!concrete||pattern==concrete)return;
        const auto i=copy_sites.find(owner);
        if(i!=PointerMap::kMissing) {
            auto& x=copies[i];if(x.pattern!=pattern||x.concrete!=concrete)x={};return;
        }
        if(copies.size()>=PointerMap::kMissing)return;
        copy_sites.set(owner,static_cast<uint32_t>(copies.size()));copies.push_back({pattern,concrete});
    }
    struct Copy {const syntax::ClassSpecifier* pattern=nullptr;const syntax::ClassSpecifier* concrete=nullptr;};
    const Copy* copy(const ClassEntity* owner) const {
        const auto i=copy_sites.find(owner);return i==PointerMap::kMissing||!copies[i].pattern?nullptr:&copies[i];
    }
private:
    PointerMap assert_sites,layout_sites,copy_sites,value_sites;
    std::vector<ExpectedAlternativeValueObservation> values;
    std::vector<ExpectedAlternativeAssertObservation> assertions;
    std::vector<ExpectedAlternativeLayoutObservation> layouts;
    std::vector<Copy> copies;
};

// Sparse origin observation retains the actual raw suffix independently
// from any exactly consumed selected member. The before-index correlates
// only a still-retained, unconsumed prior identity.
struct ExpectedPrimaryConstraintObservation {
    const ClassEntity* owner=nullptr;
    const syntax::ClassSpecifier* pattern=nullptr;
    const syntax::ClassSpecifier* copy=nullptr;
    const syntax::Decl* original=nullptr;
    const syntax::Decl* concrete=nullptr;
    const ClassEntity* alternative=nullptr;
    const VariableEntity* selected=nullptr;
    const Type* argument=nullptr;
    const Type* result=nullptr;
    uint64_t bits=0,new_demands=0,prior_demands=0,demand_begin=0,consumed=0;
    const VariableEntity* consumed_member=nullptr;
    uint8_t ordinal=0;
    bool prior_storage_read=false,complete_suffix=false;
    std::vector<const VariableEntity*> suffix;
    // Return the exact relative index only when the raw bounded suffix
    // has precisely one selected identity and no earlier storage demand.
    size_t selected_index() const {
        if(!selected||!complete_suffix||new_demands!=suffix.size()||suffix.size()>4||
           prior_demands||prior_storage_read)return suffix.size();
        size_t index=suffix.size();
        for(size_t i=0;i<suffix.size();++i)if(suffix[i]==selected) {
            if(index!=suffix.size())return suffix.size();
            index=i;
        }
        return index;
    }
    bool operator==(const ExpectedPrimaryConstraintObservation&)const=default;
};
struct ExpectedPrimaryConstraintObservations {
    bool has_site(const syntax::Decl* site)const{return sites.find(site)!=PointerMap::kMissing;}
    void remember(ExpectedPrimaryConstraintObservation x) {
        if(!x.owner||!x.pattern||!x.copy||x.pattern==x.copy||!x.original||!x.concrete||
           x.original==x.concrete||!x.alternative||!x.selected||!x.argument||!x.result||
           !x.argument->canonical||!x.result->canonical||x.bits!=1||x.ordinal>1||x.suffix.size()>4||
           (x.complete_suffix?x.new_demands!=x.suffix.size():x.new_demands<=4)||
           x.consumed>1||(x.consumed?(x.consumed_member!=x.selected||x.selected_index()==x.suffix.size()):
               x.consumed_member!=nullptr))return;
        x.argument=x.argument->canonical;x.result=x.result->canonical;
        const auto i=sites.find(x.concrete);
        if(i!=PointerMap::kMissing) {
            auto& old=observed[i];if(!(old==x))old={};return;
        }
        if(observed.size()>=PointerMap::kMissing)return;
        sites.set(x.concrete,static_cast<uint32_t>(observed.size()));observed.push_back(std::move(x));
    }
    const ExpectedPrimaryConstraintObservation* find(const syntax::Decl* site)const {
        const auto i=sites.find(site);return i==PointerMap::kMissing||!observed[i].owner?nullptr:&observed[i];
    }
    const std::vector<ExpectedPrimaryConstraintObservation>& rows()const{return observed;}
private:
    PointerMap sites;
    std::vector<ExpectedPrimaryConstraintObservation> observed;
};

// Sparse diagnostic-only observation of the actual selected concrete
// unexpected class's Boolean constraint; retain raw suffix and any exact
// locally consumed selected member separately.
struct UnexpectedConstraintObservation {
    const ClassEntity* owner=nullptr;
    const syntax::ClassSpecifier* pattern=nullptr;
    const syntax::ClassSpecifier* copy=nullptr;
    const syntax::Decl* original=nullptr;
    const syntax::Decl* concrete=nullptr;
    const ClassEntity* alternative=nullptr;
    const VariableEntity* selected=nullptr;
    const Type* argument=nullptr;
    const Type* result=nullptr;
    uint64_t bits=0,new_demands=0,prior_demands=0,consumed=0;
    const VariableEntity* consumed_member=nullptr;
    const syntax::Decl* prior_expected_primary=nullptr;
    bool prior_storage_read=false;
    bool complete_suffix=false;
    // Obstruction observer only; preserve exact bounded suffix identities.
    std::vector<const VariableEntity*> suffix;
};
struct UnexpectedConstraintObservations {
    bool has_site(const ClassEntity* owner) const{return sites.find(owner)!=PointerMap::kMissing;}
    void remember(UnexpectedConstraintObservation x) {
        if(!x.owner||!x.pattern||!x.copy||x.pattern==x.copy||!x.original||!x.concrete||
           x.original==x.concrete||!x.alternative||!x.selected||!x.argument||!x.result||
           !x.argument->canonical||!x.result->canonical||x.bits!=1||x.suffix.size()>4||
           (x.complete_suffix?x.new_demands!=x.suffix.size():x.new_demands<=4)||
           x.consumed>1||bool(x.consumed_member)!=bool(x.consumed)||
           (x.prior_expected_primary&&(x.prior_demands!=1||x.new_demands||x.prior_storage_read))||
           (x.consumed&&(!x.complete_suffix||x.new_demands!=1||x.suffix[0]!=x.selected||
                         x.consumed_member!=x.selected||x.prior_demands||x.prior_storage_read)))return;
        x.argument=x.argument->canonical;x.result=x.result->canonical;
        const auto i=sites.find(x.owner);
        if(i!=PointerMap::kMissing) {
            auto& old=observed[i];
            if(old.owner!=x.owner||old.pattern!=x.pattern||old.copy!=x.copy||
               old.original!=x.original||old.concrete!=x.concrete||old.alternative!=x.alternative||
               old.selected!=x.selected||old.argument!=x.argument||old.result!=x.result||
               old.bits!=x.bits||old.new_demands!=x.new_demands||old.prior_demands!=x.prior_demands||
               old.consumed!=x.consumed||old.consumed_member!=x.consumed_member||
               old.prior_expected_primary!=x.prior_expected_primary||
               old.prior_storage_read!=x.prior_storage_read||old.complete_suffix!=x.complete_suffix||
               old.suffix!=x.suffix)old={};
            return;
        }
        if(observed.size()>=PointerMap::kMissing)return;
        sites.set(x.owner,static_cast<uint32_t>(observed.size()));observed.push_back(std::move(x));
    }
    const std::vector<UnexpectedConstraintObservation>& rows()const{return observed;}
private:
    PointerMap sites;
    std::vector<UnexpectedConstraintObservation> observed;
};

// Read-only exact one-argument declared-guide observations for the
// error-owner source-enrollment diagnostic. No new resolution request.
struct UnexpectedGuideObservations {
    struct Written {const ClassEntity* owner;const FunctionEntity* function;const syntax::DeductionGuideDecl* declaration;};
    struct Selected {const ClassEntity* owner;const FunctionEntity* declared;const FunctionEntity* selected;
        const syntax::Expr* argument;const Type* result;uint32_t location;};
    void remember_written(const ClassEntity* owner,const FunctionEntity* f,const syntax::DeductionGuideDecl* decl) {
        if(!owner||!f||!decl)return;
        const auto i=written_sites.find(f);
        if(i!=PointerMap::kMissing) {
            auto& old=written[i];if(old.owner!=owner||old.declaration!=decl)old={};return;
        }
        if(written.size()>=PointerMap::kMissing)return;
        written_sites.set(f,static_cast<uint32_t>(written.size()));written.push_back({owner,f,decl});
    }
    const Written* declaration(const FunctionEntity* f)const {
        const auto i=written_sites.find(f);return i==PointerMap::kMissing||!written[i].owner?nullptr:&written[i];
    }
    void remember_selected(const ClassEntity* owner,const FunctionEntity* declared,const FunctionEntity* selected,
        const syntax::Expr* arg,const Type* result,uint32_t location) {
        const auto* w=declaration(declared);
        if(!w||w->owner!=owner||!selected||!arg||!result||!result->canonical)return;
        result=result->canonical;const auto i=selected_sites.find(arg);
        if(i!=PointerMap::kMissing) {
            auto& old=selections[i];
            if(old.owner!=owner||old.declared!=declared||old.selected!=selected||
               old.argument!=arg||old.result!=result||old.location!=location)old={};
            return;
        }
        if(selections.size()>=PointerMap::kMissing)return;
        selected_sites.set(arg,static_cast<uint32_t>(selections.size()));
        selections.push_back({owner,declared,selected,arg,result,location});
    }
    const Written* sole_written()const {
        return written.size()==1&&written[0].owner?&written[0]:nullptr;
    }
    uint64_t declaration_count()const {uint64_t n=0;for(const auto& x:written)if(x.owner)++n;return n;}
    uint64_t selection_count()const {uint64_t n=0;for(const auto& x:selections)if(x.owner)++n;return n;}
    const Selected* selection(const syntax::Expr* arg)const {
        const auto i=selected_sites.find(arg);return i==PointerMap::kMissing||!selections[i].owner?nullptr:&selections[i];
    }
private:
    PointerMap written_sites,selected_sites;
    std::vector<Written> written;
    std::vector<Selected> selections;
};

// The semantic graph of one translation unit and the storage it lives in:
// records in the arena, types interned in `types`, names indexed by
// `names`. Everything is released with the graph.
struct SemanticGraph
{
	explicit SemanticGraph(bool plain_char_unsigned = false, target_model::Target target = target_model::Target::Linux);

	Arena arena;
	TypeTable types;
	NameLookup names;
	Scope* global;
	// Semantics mode: the functions namespace-scope code odr-uses (the
	// roots of the demand graph), and the unnamed classes named so far.
	DemandList* root_demands;
	DemandList* last_root_demand;
	// The scalar types a GNU may_alias typedef names.
	std::vector<const Type*> may_alias_types;
	const RuntimeTypeEvaluation* runtime_bounds(const void* site) const
	{
		const uint32_t index = runtime_bound_sites.find(site);
		return index == PointerMap::kMissing ? nullptr : runtime_bound_plans[index];
	}
	void set_runtime_bounds(const void* site, const RuntimeTypeEvaluation* bounds)
	{
		runtime_bound_sites.set(site, static_cast<uint32_t>(runtime_bound_plans.size()));
		runtime_bound_plans.push_back(bounds);
	}
	LogicalOrBaseObservations logical_or_bases;
    const Type* logical_or_base_type(const void* site) const {return logical_or_bases.find(site);}
    TrivialCopyObservations trivial_copy_observations;
    ClassIdentityAssertionObservations class_identity_assertion_observations;
    ExpectedAlternativeObservations expected_alternative_observations;
    ExpectedPrimaryConstraintObservations expected_primary_constraint_observations;
    UnexpectedConstraintObservations unexpected_constraint_observations;
    UnexpectedGuideObservations unexpected_guide_observations;
	PointerMap runtime_bound_sites;
	std::vector<const RuntimeTypeEvaluation*> runtime_bound_plans;
	const FunctionEntity* scope_cleanup(const VariableEntity* variable) const
	{
		const uint32_t index = scope_cleanup_indices.find(variable);
		return index == PointerMap::kMissing ? nullptr : scope_cleanup_functions[index];
	}
	void set_scope_cleanup(const VariableEntity* variable, const FunctionEntity* function)
	{
		scope_cleanup_indices.set(variable, static_cast<uint32_t>(scope_cleanup_functions.size()));
		scope_cleanup_functions.push_back(function);
	}
	PointerMap scope_cleanup_indices;
	std::vector<const FunctionEntity*> scope_cleanup_functions;
	uint32_t local_types;
	uint32_t scopes;
	uint32_t bindings;
	telemetry::SmallCounter entities;
	// Constant evaluations (PA16: the interpreter's evaluations and
	// initializations, the integral evaluator's expressions) and the
	// interpreter's steps (its budget's unit: expressions, statements and
	// value elements).
	telemetry::Counter constant_evaluations;
	telemetry::Counter constant_steps;
	telemetry::Counter constant_call_builds = 0;
	telemetry::Counter constant_call_reuses = 0;
	telemetry::Counter constant_interpreter_runs = 0;
	telemetry::Counter constant_steps_executed = 0, constant_steps_reused = 0, constant_steps_forced = 0;
	telemetry::Counter constant_call_body_requests = 0, constant_call_body_executions = 0;
	telemetry::Counter constant_memo_requests = 0, constant_memo_hits = 0, constant_memo_misses = 0;
	telemetry::Counter constant_memo_saturated = 0, constant_call_depth_peak = 0;
	telemetry::Counter constant_step_rejections = 0, constant_depth_rejections = 0;
	telemetry::Counter constant_call_proof_sites = 0, constant_call_proof_observations = 0;
	telemetry::Counter named_jump_requests = 0, named_jump_label_probes = 0;
	telemetry::Counter named_jump_matches = 0, named_jump_rejections = 0, named_jump_depth_peak = 0;
	telemetry::Counter named_jump_cache_hits = 0, named_jump_cache_misses = 0;
	telemetry::Counter deleted_reason_declarations = 0, deleted_reason_uses = 0;
	const ConstantCallProof* constant_call_proof(const syntax::Expr* expression) const
	{
		const uint32_t i = constant_call_proof_index.find(expression);
		return i == PointerMap::kMissing ? nullptr : &constant_call_proofs[i];
	}
	void note_constant_call(const syntax::Expr* expression,const FunctionEntity* function,const Type* type,uint64_t bits)
	{
		++constant_call_proof_observations;
		const uint32_t i = constant_call_proof_index.find(expression);
		if (i != PointerMap::kMissing) {
			auto& proof = constant_call_proofs[i];
			proof.stable = proof.stable && proof.function == function && proof.type == type && proof.bits == bits;
			return;
		}
		// Witnesses are bounded; an omitted fact never admits a Strict path.
		if (constant_call_proofs.size() >= (1u << 18)) return;
		constant_call_proof_index.set(expression, static_cast<uint32_t>(constant_call_proofs.size()));
		constant_call_proofs.push_back({function,type,bits,true});
		++constant_call_proof_sites;
	}
	PointerMap constant_call_proof_index;
	std::vector<ConstantCallProof> constant_call_proofs;
	telemetry::Counter function_order_builds = 0;
	telemetry::Counter function_order_reuses = 0;
	// Semantics-mode work: expressions typed, conversions recorded,
	// overload resolutions and the candidates they considered, function
	// template specializations declared, demand edges recorded.
	telemetry::Counter expressions;
	telemetry::Counter conversions;
	telemetry::Counter resolutions;
	telemetry::Counter candidates;
	// S04 actual procedural resolver work: visited candidates, viable
	// records, attempted argument sequences and ranking comparisons.
	telemetry::Counter overload_candidates = 0;
	telemetry::Counter overload_viable = 0;
	telemetry::Counter conversion_sequences = 0;
	telemetry::Counter overload_comparisons = 0;
	telemetry::Counter conversion_rank_comparisons = 0;
	// Interning of retained conversion records, excluding rehash work
	// from lookup probes (rehash has its own counter).
	telemetry::Counter conversion_intern_requests = 0;
	telemetry::Counter conversion_intern_hits = 0;
	telemetry::Counter conversion_intern_probes = 0;
	telemetry::Counter conversion_intern_records = 0;
	telemetry::Counter conversion_rehash_probes = 0;
	telemetry::Counter specializations;
	telemetry::Counter demands;
	// Virtual functions: the base classes overriding searches probed, the
	// virtual-table slots built.
	telemetry::Counter override_steps;
	telemetry::Counter class_layout_requests = 0;
	telemetry::Counter class_layout_hits = 0;
	telemetry::Counter class_layout_misses = 0;
	telemetry::Counter class_layout_builds = 0;
	telemetry::Counter class_layout_dependency_visits = 0;
	telemetry::Counter class_layout_fields = 0;
	telemetry::Counter class_layout_bases = 0;
	telemetry::Counter layout_work_steps = 0;
	telemetry::Counter empty_layout_conflict_checks = 0;
	telemetry::Counter empty_layout_probes = 0;
	telemetry::Counter virtual_slot_requests = 0;
	telemetry::Counter virtual_slot_hits = 0;
	telemetry::Counter virtual_slot_builds = 0;
	telemetry::Counter virtual_slots;
	// Templates: class definitions, function definitions, default arguments
	// and static data member definitions instantiated (specializations
	// declared are counted above).
	telemetry::Counter instantiated_classes;
	telemetry::Counter instantiated_functions;
	telemetry::Counter instantiated_arguments;
	telemetry::Counter instantiated_variables;
	// S05 canonical template-key lookup and actual lazy definition work.
	telemetry::Counter function_template_requests = 0, function_template_hits = 0, function_template_entities = 0;
	telemetry::Counter class_template_requests = 0, class_template_hits = 0, class_template_entities = 0;
	telemetry::Counter function_body_requests = 0, function_body_reuses = 0, function_body_in_progress = 0;
	telemetry::Counter class_body_requests = 0, class_body_reuses = 0, class_body_in_progress = 0;
	telemetry::Counter template_depth_peak = 0;
	// S06 real constraint state/key work, normalized atom interning,
	// ordered-pair subsumption, and partial-specialization resolution.
	telemetry::Counter constraint_predicate_requests = 0, constraint_predicate_hits = 0;
	telemetry::Counter constraint_predicate_evaluations = 0, constraint_predicate_dependent = 0;
	telemetry::Counter constraint_atomic_checks = 0;
	telemetry::Counter constraint_normalization_requests = 0, constraint_normalization_hits = 0;
	telemetry::Counter constraint_normalization_builds = 0;
	telemetry::Counter constraint_atom_requests = 0, constraint_atom_hits = 0;
	telemetry::Counter constraint_subsumption_requests = 0, constraint_subsumption_hits = 0;
	telemetry::Counter constraint_subsumption_evaluations = 0, constraint_subsumption_steps = 0;
	telemetry::Counter partial_order_requests = 0, partial_order_hits = 0, partial_order_evaluations = 0;
	telemetry::Counter partial_matches = 0, partial_selections = 0;
	// Metaprogramming: value-dependent template arguments of
	// substituted types evaluated (instantiated bodies evaluate theirs in
	// the frame), and partial specializations tried for a specialization
	// (after the index's filter).
	telemetry::Counter value_substitutions;
	telemetry::Counter partial_candidates;
	// Deduction and SFINAE: substitutions whose failure was their
	// result (a candidate dropped, 14.8.2p8). NameLookup counts the
	// lookups an instantiation's definition context limited (14.6.4.2).
	telemetry::Counter substitution_failures;
	// Multiple inheritance: the classes its base walks stepped
	// through (base path tables built, base path counts, access path
	// choices, the interpreter's base offset searches).
	telemetry::Counter base_steps;
	// Classes whose destructor is not trivial: none, and no expression
	// makes a temporary that needs destroying.
	uint32_t nontrivial_destructors;
	// Closure types (5.1.2p3): each one's facts and function call operator
	// (null for another class), kept beside the classes, whose records
	// carry no closure facts; a unit without lambdas looks up nothing.
	const ClosureFacts* closure_facts(const ClassEntity* entity) const
	{
		if (closures.empty())
			return nullptr;
		const uint32_t index = closure_index.find(entity);
		return index == PointerMap::kMissing ? nullptr : closures[index];
	}
	const FunctionEntity* closure_call(const ClassEntity* entity) const
	{
		const ClosureFacts* facts = closure_facts(entity);
		return facts != nullptr ? facts->call : nullptr;
	}
	PointerMap closure_index;
	std::vector<ClosureFacts*> closures;
	const CoroutineFacts* coroutine(const FunctionEntity* function) const
	{
		const uint32_t index = coroutine_index.find(function);
		return index == PointerMap::kMissing ? nullptr : coroutines[index];
	}
	void set_coroutine(const FunctionEntity* function, const CoroutineFacts* facts)
	{
		coroutine_index.set(function, static_cast<uint32_t>(coroutines.size()));
		coroutines.push_back(facts);
	}
	PointerMap coroutine_index;
	std::vector<const CoroutineFacts*> coroutines;
	const Type* const* c_parameter_objects(const syntax::ParameterClause* clause) const
	{
		const auto index = c_parameter_index.find(clause);
		return index == PointerMap::kMissing ? nullptr : c_parameter_types[index];
	}
	PointerMap c_parameter_index;
	std::vector<const Type* const*> c_parameter_types;
	Scope* c_parameter_scope(const syntax::ParameterClause* clause) const
	{
		const uint32_t index = c_parameter_scope_index.find(clause);
		return index == PointerMap::kMissing ? nullptr : c_parameter_scopes[index];
	}
	void set_c_parameter_scope(const syntax::ParameterClause* clause, Scope* scope)
	{
		c_parameter_scope_index.set(clause, static_cast<uint32_t>(c_parameter_scopes.size()));
		c_parameter_scopes.push_back(scope);
	}
	PointerMap c_parameter_scope_index;
	std::vector<Scope*> c_parameter_scopes;
	// The constructors (not trivial ones) a namespace-scope or static data
	// member initializer names, which the variable's constant initialization
	// may run uncalled: the lowering emits them with the variable (the
	// course's form). By initializer, a chain from the latest; a repeat of
	// the latest is not noted again.
	struct InitializerConstructor
	{
		const FunctionEntity* constructor;
		uint32_t next;
	};
	void note_initializer_constructor(const syntax::Initializer* initializer, const FunctionEntity* constructor)
	{
		const uint32_t head = initializer_constructor_heads.find(initializer);
		if (head != PointerMap::kMissing && initializer_constructors[head].constructor == constructor)
			return;
		initializer_constructor_heads.set(initializer, static_cast<uint32_t>(initializer_constructors.size()));
		initializer_constructors.push_back(InitializerConstructor{ constructor, head });
	}
	PointerMap initializer_constructor_heads;
	std::vector<InitializerConstructor> initializer_constructors;
	// GNU asm labels: the symbol name replacing a function's or variable's
	// object name, kept beside the entities, whose records carry none (a
	// unit without asm labels looks up nothing).
	const char* asm_label(const Entity* entity) const
	{
		if (asm_labels.empty())
			return nullptr;
		const uint32_t index = asm_label_index.find(entity);
		return index == PointerMap::kMissing ? nullptr : asm_labels[index];
	}
	void set_asm_label(const Entity* entity, const char* label)
	{
		asm_label_index.set(entity, static_cast<uint32_t>(asm_labels.size()));
		asm_labels.push_back(label);
	}
	PointerMap asm_label_index;
	std::vector<const char*> asm_labels;
	// Structured binding declarations (C++17's 11.5): each one's record,
	// kept beside its unnamed object e as asm labels are (e's Itanium name
	// lists the names, 5.1.4).
	const Decomposition* decomposition(const Entity* object) const
	{
		if (decompositions.empty())
			return nullptr;
		const uint32_t index = decomposition_index.find(object);
		return index == PointerMap::kMissing ? nullptr : decompositions[index];
	}
	void set_decomposition(const Entity* object, const Decomposition* record)
	{
		decomposition_index.set(object, static_cast<uint32_t>(decompositions.size()));
		decompositions.push_back(record);
	}
	PointerMap decomposition_index;
	std::vector<const Decomposition*> decompositions;
	// GNU weak and section attributes of functions and variables (pa27),
	// kept beside the entities as asm labels are.
	struct SymbolAttributes
	{
		const char* section; // an object's ELF section, or null
		bool weak;
		bool used;
		bool has_visibility;
		ir_model::SymbolVisibility visibility;
	};
	const SymbolAttributes* symbol_attributes(const Entity* entity) const
	{
		if (symbol_attribute_list.empty())
			return nullptr;
		const uint32_t index = symbol_attribute_index.find(entity);
		return index == PointerMap::kMissing ? nullptr : &symbol_attribute_list[index];
	}
	SymbolAttributes& own_symbol_attributes(const Entity* entity)
	{
		const uint32_t index = symbol_attribute_index.find(entity);
		if (index != PointerMap::kMissing)
			return symbol_attribute_list[index];
		symbol_attribute_index.set(entity, static_cast<uint32_t>(symbol_attribute_list.size()));
		symbol_attribute_list.push_back(SymbolAttributes{});
		return symbol_attribute_list.back();
	}
	void default_symbol_visibility(const Entity* entity, ir_model::SymbolVisibility visibility)
	{
		SymbolAttributes& attributes = own_symbol_attributes(entity);
		if (!attributes.has_visibility)
		{
			attributes.has_visibility = true;
			attributes.visibility = visibility;
		}
	}
	PointerMap symbol_attribute_index;
	std::vector<SymbolAttributes> symbol_attribute_list;
	// GNU aliases name ABI objects, resolved after all declarations in the unit.
	struct ObjectAlias
	{
		const Entity* entity;
		const char* target;
		uint32_t location;
	};
	PointerMap object_alias_index;
	std::vector<ObjectAlias> object_aliases;
	// GNU lifetime hooks are rare; ordinary function records do not grow.
	struct LifetimeFunction
	{
		const FunctionEntity* function;
		uint32_t priority;
	};
	struct LifetimeFunctions
	{
		PointerMap index;
		std::vector<LifetimeFunction> entries;
	};
	LifetimeFunctions startup_functions;
	LifetimeFunctions shutdown_functions;
	// Sparse target function bindings; ordinary function records stay small.
	struct WasmBinding
	{
		const char* module = nullptr;
		const char* import_name = nullptr;
		const char* export_name = nullptr;
	};
	WasmBinding wasm_binding(const FunctionEntity* function) const;
	WasmBinding& own_wasm_binding(const Entity* entity);
	PointerMap wasm_binding_index;
	std::vector<WasmBinding> wasm_bindings;
	// GNU abi_tag (pa28): the tags, sorted and unique, of a class, function
	// or variable, or of an inline namespace (keyed by its scope), kept
	// beside them as asm labels are. A unit without tags (has_abi_tags()
	// false) looks up nothing and derives no implicit tags.
	struct AbiTags
	{
		const char* const* tags;
		uint32_t count;
	};
	const AbiTags* abi_tags(const void* owner) const
	{
		if (abi_tag_list.empty())
			return nullptr;
		const uint32_t index = abi_tag_index.find(owner);
		return index == PointerMap::kMissing ? nullptr : &abi_tag_list[index];
	}
	void set_abi_tags(const void* owner, AbiTags tags)
	{
		const uint32_t index = abi_tag_index.find(owner);
		if (index != PointerMap::kMissing)
		{
			abi_tag_list[index] = tags;
			return;
		}
		abi_tag_index.set(owner, static_cast<uint32_t>(abi_tag_list.size()));
		abi_tag_list.push_back(tags);
	}
	bool has_abi_tags() const { return !abi_tag_list.empty(); }
	PointerMap abi_tag_index;
	std::vector<AbiTags> abi_tag_list;
	// A function's dynamic-exception-specification (15.4, `throw()`
	// included): its types as 15.4p2 adjusts them (a reference's kept),
	// kept beside the functions for the host objects' regions that call
	// the unexpected handler (15.5.2; pa28).
	struct ThrowSpecification
	{
		const Type* const* types;
		uint32_t count;
	};
	const ThrowSpecification* throw_specification(const Entity* function) const
	{
		if (throw_specification_list.empty())
			return nullptr;
		const uint32_t index = throw_specification_index.find(function);
		return index == PointerMap::kMissing ? nullptr : &throw_specification_list[index];
	}
	void set_throw_specification(const Entity* function, ThrowSpecification specification)
	{
		throw_specification_index.set(function, static_cast<uint32_t>(throw_specification_list.size()));
		throw_specification_list.push_back(specification);
	}
	PointerMap throw_specification_index;
	std::vector<ThrowSpecification> throw_specification_list;
	// An inheriting constructor's root (12.9): the constructor at the end
	// of its bases' inheriting constructors (one a class declared, or a
	// constructor template's specialization), recorded when it is
	// declared for one inheriting another inheriting constructor (else its
	// `inherited` is the root); null for another function.
	const FunctionEntity* inherited_root(const FunctionEntity* function) const
	{
		if (function->inherited == nullptr || inherited_root_list.empty())
			return function->inherited;
		const uint32_t index = inherited_root_index.find(function);
		return index == PointerMap::kMissing ? function->inherited : inherited_root_list[index];
	}
	void set_inherited_root(const FunctionEntity* function, const FunctionEntity* root)
	{
		inherited_root_index.set(function, static_cast<uint32_t>(inherited_root_list.size()));
		inherited_root_list.push_back(root);
	}
	PointerMap inherited_root_index;
	std::vector<const FunctionEntity*> inherited_root_list;
	// A block-scope static or thread_local variable's discriminator
	// (Itanium 5.1.7): the number of its function's earlier ones of its
	// name, kept beside the entities for those that have earlier ones.
	uint32_t local_discriminator(const Entity* entity) const
	{
		const uint32_t found = local_discriminators.find(entity);
		return found == PointerMap::kMissing ? 0 : found;
	}
	PointerMap local_discriminators;
	// An unnamed class or enumeration defined in a function body (a
	// closure type excepted): its position among the function's in
	// definition order, those a typedef-name later names included (the
	// Itanium <unnamed-type-name> number as GCC and Clang count it).
	uint32_t unnamed_local_ordinal(const Entity* entity) const { return unnamed_local_ordinals.find(entity); }
	PointerMap unnamed_local_ordinals;
	// The classes defined in function bodies other than a template
	// specialization's (closure types included), in the order their
	// definitions began; whether an unnamed class (or a member class of
	// one) defines a member function in its member-specification.
	std::vector<const ClassEntity*> local_classes;
	bool unnamed_member_definitions = false;
};

} // namespace sema
