// SPDX-License-Identifier: Apache-2.0
#include "sema/native_strict_scope.h"
#include "sema/native_strict_range_declarations.h"
#include "sema/native_strict_list_declarations.h"
#include "sema/native_strict_interface_declarations.h"
#include "sema/native_strict_forward_declarations.h"
#include "sema/native_strict_grouped_expected_declarations.h"
#include "sema/native_strict_grouped_expected_runtime.h"
#include "sema/native_expected_source_observer.h"
#include "sema/native_expected_layout_observer.h"
#include "sema/native_strict_summary.h"
#include "sema/analyzer.h"
#include "sema/semantic_graph.h"
#include "sema/semantic_unit.h"
#include "sema/entity_records.h"
#include "sema/expression_facts.h"
#include "sema/statement_facts.h"
#include "sema/conversions.h"
#include "sema/template_records.h"
#include "sema/constant_values.h"
#include "sema/integral_arithmetic.h"
#include "syntax/ast.h"
#include "lex/identifier_table.h"
#include "sema/string_literals.h"
#include "lex/gnu_builtins.h"
#include <initializer_list>
#include <string_view>

#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sema {
// A demand list alone misses specializations formed in unevaluated
// contexts. Inspect Analyzer::specialize's actual cache once, charging
// its entire capacity to the same per-unit Strict work budget.
struct NativeStrictTemplateAudit {
    // Inspect precisely the type the parser recorded before the parameter's
    // own declaration. Do not re-run lookup or instantiate a default here.
    static const ClassEntity* default_class(Analyzer& a,const TemplateHead* h,unsigned i) {
        if(!h||i>=h->count||!h->defaults||!h->defaults[i]||
           !h->default_scopes||!h->default_scopes[i])return nullptr;
        const auto* hit=a.unbound_defaults_.find(DefaultKey{h->defaults[i],h->default_scopes[i]});
        const auto* t=hit?*hit:nullptr;
        return t&&!t->cv&&t->kind==TypeKind::Class?ClassOf(t):nullptr;
    }
    static bool paired_characters(Analyzer& a,const ClassEntity* cls) {
        return a.existing_unary_class_specialization(cls,a.types_.fundamental(FundamentalType::Char))&&
               a.existing_unary_class_specialization(cls,a.types_.fundamental(FundamentalType::WcharT));
    }
    static uint32_t default_point(const Analyzer& a,const TemplateHead* h,unsigned i) {
        return a.added_default_ordinal(h,i);
    }
    // A read of the actual allocation lookup cache, never a new query.
    static const Type* new_alignment(const Analyzer& a) {return a.alignment_type_;}
    // Check the registered partial directly. No partial ordering, type
    // formation or substitution attempts are made by the source proof.
    static bool vec_partial(Analyzer& a,const ClassEntity* c) {
        const auto* f=c->templ;
        const auto* row=a.partial_arguments_.find(SpecializationKey{f->pattern,f->arguments,f->argument_count});
        return row&&*row==c&&a.partial_argument_predecessor_index_.find(c)==PointerMap::kMissing;
    }
    static const Entity* existing_family(Analyzer& a,const ClassEntity* primary,
                                         const Type* const* args,uint32_t count) {
        const auto* slot=a.specializations_.find(SpecializationKey{primary,args,count});
        return slot?*slot:nullptr;
    }
    static bool descriptor(const Analyzer& a,const ClassEntity* c) {
        return a.is_initializer_list_template(c);
    }
    static bool trivial_record(Analyzer& a,const Type* t) {
        return a.standard_layout(t)&&a.trivially_copyable(t);
    }
    // Recover only the recorded source constraint. No satisfaction query.
    static bool constraint(const Analyzer& a,const FunctionEntity* f,const ConstraintPredicate*& c) {
        c=a.function_constraint(f);
        return c==a.template_constraint(HeadOf(f));
    }
    static bool no_function_requests(const Analyzer& a,const FunctionEntity* fn,std::size_t& budget) {
        const auto slots=a.specializations_.capacity();
        if(slots>budget)return false;
        budget-=slots;
        return a.specializations_.visit_bounded(slots,[&](const SpecializationKey& key,Entity* const& e) {
            if(!e||!key.primary||key.primary==fn||e==fn)return false;
            if(e->kind!=EntityKind::Function)return true;
            const auto* f=static_cast<const FunctionEntity*>(e);
            return f->primary!=fn&&PatternOf(f)!=fn;
        });
    }
    static const ConstraintPredicate* dormant_condition(const Analyzer& a,const FunctionEntity* f) {
        return a.function_constraint(f);
    }
    static const ConstraintPredicate* dormant_condition(const Analyzer& a,const TemplateHead* h) {
        return a.template_constraint(h);
    }
    static bool unconstrained(const Analyzer& a,const TemplateHead* h) {
        return !a.template_constraint(h);
    }
    static const ConceptEvaluation* satisfied(const Analyzer& a,std::size_t& budget,
                                               const ConstraintPredicate* predicate,
                                               const Type* const* arguments,uint32_t count) {
        const auto& table=a.concept_evaluations_;
        if(!predicate||!arguments||table.capacity()>budget)return nullptr;
        budget-=table.capacity();
        const ConceptEvaluation* found=nullptr;
        const bool complete=table.visit_bounded(table.capacity(),[&](const SpecializationKey& key,const ConceptEvaluation* value) {
            if(key.primary!=predicate||key.count!=count)return true;
            if(!key.arguments)return false;
            for(uint32_t i=0;i<count;++i) {
                if(!key.arguments[i]||!arguments[i])return false;
                if(key.arguments[i]->canonical!=arguments[i]->canonical)return true;
            }
            if(found||!value||value->state!=FactState::Done||!value->satisfied)return false;
            found=value;
            return true;
        });
        return complete?found:nullptr;
    }
    // No normalization or evaluation of a dormant concept-id. A selected
    // width operation supplies one exact key, reconciled against the
    // originating requests and their results by binary_constraint_requests.
    static bool dormant_constraints(const Analyzer& a,std::size_t& budget,
                                    const std::unordered_set<const Entity*>& declarations,
                                    const ConceptEntity* width=nullptr,const Type* word=nullptr) {
        const auto clear=[&](const auto& table,bool values) {
            if(table.capacity()>budget)return false;
            budget-=table.capacity();
            return table.visit_bounded(table.capacity(),[&](const SpecializationKey& k,const auto&) {
                if(!k.primary)return false;
                if(!declarations.contains(k.primary))return true;
                return values&&width&&word&&k.primary==width&&k.count==1&&k.arguments&&
                    k.arguments[0]==word->canonical;
            });
        };
        return clear(a.concept_evaluations_,true)&&clear(a.constraint_normalizations_,false);
    }
    // Eleven conversion defaults request the same canonical dependent
    // alias. Count cache hits as well as checking the single matching
    // key. Hidden per-type bindings in this table have a null primary.
    static bool dormant_conversion(const Analyzer& a,std::size_t& budget,const AliasTemplateEntity* alias,
                                   const Type* outer,const Type* inner) {
        const auto& cache=a.alias_specializations_;
        if(!alias||!outer||!inner||!alias->head||alias->head->alias_requests!=11||
           alias->stand_in||cache.capacity()>budget)return false;
        budget-=cache.capacity();
        unsigned seen=0;
        return cache.visit_bounded(cache.capacity(),[&](const SpecializationKey& k,const Binding* b) {
            if(k.primary!=alias)return true;
            if(++seen!=1||!b||b->kind!=BindingKind::TypeAlias||!b->hidden||!k.arguments||k.count!=2||
               k.arguments[0]!=outer->canonical||k.arguments[1]!=inner->canonical||
               !b->type||b->type->kind!=TypeKind::TemplateParameter||!b->type->entity||
               b->type->entity->kind!=EntityKind::TemplateParameter)return false;
            const auto* p=static_cast<const TemplateParameterEntity*>(b->type->entity);
            return !p->non_type&&!p->pack&&!p->template_template&&p->expression;
        })&&seen==1;
    }
    static const Type* formed_invoke_result(Analyzer& a,const AliasTemplateEntity* alias,
                                             const SpecializationKey& key) {
        const auto* b=a.alias_specializations_.find(SpecializationKey{alias,key.arguments,key.count});
        return b&&*b?(*b)->type:nullptr;
    }
    // A dependent explicit-specifier is kept separately from the
    // function entity. Read its original expression and lexical scope.
    static const ConstraintPredicate* constructor(const Analyzer& a,const FunctionEntity* f,
                                                   const syntax::Expr* written,const Scope* scope) {
        const auto i=a.explicit_index_.find(f);
        if(i>=a.explicits_.size()||a.explicits_[i].condition!=written||a.explicits_[i].scope!=scope)return nullptr;
        const auto* predicate=a.function_constraint(f);
        return !HeadOf(f)||predicate==a.template_constraint(HeadOf(f))?predicate:nullptr;
    }
    static bool explicit_condition(const Analyzer& a,const FunctionEntity* f,const syntax::Expr* expr,const Scope* scope) {
        const auto i=a.explicit_index_.find(f);
        return i<a.explicits_.size()&&a.explicits_[i].condition==expr&&a.explicits_[i].scope==scope;
    }
    // Deduction guides are deliberately absent from ordinary lookup.
    // Return one of an exact set of declared guides only when no implicit
    // deduction candidate has been requested.
    static const FunctionEntity* declared_guide(const Analyzer& a,const ClassEntity* cls,
                                                unsigned count=1,unsigned position=0) {
        const auto i=a.class_deduction_index_.find(cls);
        if(i>=a.class_deduction_sets_.size())return nullptr;
        const auto& set=a.class_deduction_sets_[i];
        return set.implicit.empty()&&set.declared.size()==count&&position<count?set.declared[position]:nullptr;
    }
    // Alias substitutions are canonicalized independently of class
    // specializations. Lookup only; never substitute in the safety check.
    static const Type* existing_alias(Analyzer& a,const AliasTemplateEntity* alias,const Type* t) {
        const Type* key=t->canonical;
        const auto* b=a.alias_specializations_.find(SpecializationKey{alias,&key,1});
        return b&&*b?(*b)->type:nullptr;
    }
    // Read back the exact delayed exception specification without ever
    // instantiating it or treating it as evidence of runtime nothrow.
    // Indexed class partials are absent from ClassTemplateFacts::partials.
    // Match the table as well, including extra partials indexed by a
    // different value at the very same Boolean position.
    static bool indexed_class_partial(const Analyzer& a,const ClassEntity* primary,
                                      const ClassEntity* wanted,const Type* argument,std::size_t& budget) {
        const auto slots=a.partial_index_.capacity();
        if(slots>budget||!wanted||!wanted->templ||wanted->templ->next_partial)return false;
        budget-=slots;
        bool found=false;
        const bool complete=a.partial_index_.visit_bounded(slots,[&](const SpecializationKey& key,Entity* const& e) {
            if(!e||!key.primary)return false;
            if(key.primary!=primary)return true;
            if(found||key.count!=2||!key.arguments||key.arguments[1]!=argument||e!=wanted)return false;
            found=true;
            return true;
        });
        return complete&&found;
    }
    static const VariableEntity* indexed_partial(const Analyzer& a,const VariableEntity* primary,
                                                std::size_t& budget) {
        const auto slots=a.partial_index_.capacity();
        if(slots>budget)return nullptr;
        budget-=slots;
        const VariableEntity* found=nullptr;
        const bool complete=a.partial_index_.visit_bounded(slots,[&](const SpecializationKey& key,Entity* const& e) {
            if(!e||!key.primary)return false;
            if(key.primary!=primary)return true;
            if(found||key.count!=2||e->kind!=EntityKind::Variable)return false;
            found=static_cast<const VariableEntity*>(e);
            return found->templ&&!found->templ->next_partial;
        });
        return complete?found:nullptr;
    }
    static const VariableEntity* formed_flag(Analyzer& a,const VariableEntity* primary,
                                              const Type* first,const Type* second) {
        const Type* args[]={first,second};
        auto* hit=a.specializations_.find(SpecializationKey{primary,args,second?2u:1u});
        return hit&&*hit&&(*hit)->kind==EntityKind::Variable?static_cast<const VariableEntity*>(*hit):nullptr;
    }
    static bool check_alias_placeholder(const Analyzer& a,const AliasTemplateEntity* alias) {
        const auto* c=alias->stand_in;
        if(!c||!c->templ||!c->templ->alias_stand_in||c->templ->role!=TemplateRole::Template||
           c->templ->definition||c->complete||c->scope||c->members||c->layout!=FactState::NotStarted||
           c->owner!=alias->owner||c->name!=alias->name)return false;
        const auto index=a.alias_index_.find(c);
        return index<a.alias_facts_.size()&&a.alias_facts_[index]==alias;
    }
    // Only the already-interned expression can stand for a dependent
    // decltype. A structurally similar expression is not a cache identity.
    static const Type* existing_operand(const Analyzer& a,const syntax::Expr* expr,const Scope* scope,std::size_t& budget) {
        const auto slots=a.decltype_placeholders_.capacity();
        if(!expr||slots>budget)return nullptr;
        budget-=slots;
        const Type* result=nullptr;
        const bool all=a.decltype_placeholders_.visit_bounded(slots,[&](const auto&,const TemplateParameterEntity* p) {
            if(!p)return false;
            if(p->expression!=expr||p->expression_scope!=scope)return true;
            if(result||!p->type)return false;
            result=p->type;
            return true;
        });
        return all?result:nullptr;
    }
    // The first argument is a local decltype. Its placeholder need not
    // be globally interned. Observe the alias entry directly and require
    // its complete argument identity in the class cache as well.
    static const Type* algorithm_alias_form(Analyzer& a,const AliasTemplateEntity* alias,
                                           const ClassEntity* primary,const Type* output,std::size_t& budget) {
        const auto slots=a.alias_specializations_.capacity();
        if(slots>budget)return nullptr;
        budget-=slots;
        const Type* found=nullptr;
        const bool complete=a.alias_specializations_.visit_bounded(slots,[&](const SpecializationKey& k,const Binding* result) {
            if(k.primary!=alias)return true;
            if(found||k.count!=2||!k.arguments||k.arguments[1]!=output||!result||!result->type||
               result->type->kind!=TypeKind::Class||result->type->cv||
               ClassOf(result->type)!=existing_family(a,primary,k.arguments,k.count))return false;
            found=result->type;
            return true;
        });
        return complete?found:nullptr;
    }
    static bool pending_exception(const Analyzer& a,const FunctionEntity* f,const syntax::Expr* operand) {
        const auto i=a.noexcept_index_.find(f);
        if(i>=a.noexcepts_.size())return false;
        const auto& spec=a.noexcepts_[i];
        return spec.function==f&&spec.operand==operand&&spec.parameters==f->parameters&&
            spec.scope==f->template_parameters&&!spec.unit&&!spec.in_class_instantiation;
    }
    enum class Role { RemoveReference,Forward,EnumExchange,UnionExchange,Advance,Next,Previous,Distance,IntegralProjection,Factory,
                      ConstView,DeletedView,ReplaceExchange,PointerExchange,MoveExchange,Comparison,BitAlgorithm };
    struct Pattern {
        Role role;
        const ClassEntity* transform;
        const ClassEntity* projection=nullptr;
        bool iterator() const {
            return role==Role::Advance||role==Role::Next||role==Role::Previous||role==Role::Distance;
        }
        bool integral() const {return role==Role::IntegralProjection;}
        bool exchange() const {
            return role==Role::EnumExchange||role==Role::UnionExchange||role==Role::MoveExchange||
                role==Role::ReplaceExchange||role==Role::PointerExchange;
        }
        bool view() const {return role==Role::ConstView||role==Role::DeletedView;}
    };
    using Patterns=std::unordered_map<const FunctionEntity*,Pattern>;
    // Both the variable and its unevaluated observer are declaration-only.
    using Probes=std::unordered_map<const Entity*,const VariableEntity*>;
    using Classes=std::unordered_set<const ClassEntity*>;
    using Formations=std::unordered_map<const ClassEntity*,unsigned>;
    template<class CheckClass>
    static bool none_selected(const Analyzer& analyzer,
                              const Patterns& patterns,const Probes& probes,const Classes& classes,const Formations& formations,
                              const Formations& dependent_owners,
                              std::size_t& budget,const FunctionEntity*& selected,const VariableEntity*& probe,
                              const ClassEntity*& instance,const CheckClass& check_class,
                              const std::unordered_set<const FunctionEntity*>& deferred,
                              const std::unordered_set<const FunctionEntity*>& decimal_bits) {
        const auto& cache=analyzer.specializations_;
        const auto slots=cache.capacity();
        if(slots>budget)return false;
        budget-=slots;
        // One use can specialize both an exchange and its move helper.
        // Diagnostics must not depend on the specialization table order.
        const auto note_class=[&](const ClassEntity* c) {
            if(c&&classes.contains(c)&&(!instance||c->templ->definition_ordinal<instance->templ->definition_ordinal))
                instance=c;
        };
        const auto note=[&](const Entity* primary) {
            if(!primary)return;
            if(!classes.empty()&&primary->kind==EntityKind::Class)note_class(static_cast<const ClassEntity*>(primary));
            if(!probes.empty()) {
                const auto it=probes.find(primary);
                if(it!=probes.end()&&(!probe||it->second->templ->location<probe->templ->location))probe=it->second;
            }
            if(primary->kind!=EntityKind::Function)return;
            const auto* f=static_cast<const FunctionEntity*>(primary);
            if(patterns.contains(f)&&(!selected||f->definition_location<selected->definition_location))selected=f;
        };
        const bool complete=cache.visit_bounded(slots,[&](const SpecializationKey& key,Entity* const& entity) {
            if(!key.primary||!entity)return false;
            if(!check_class(key,entity))return false;
            // A deferred owner has only its own template argument and
            // uncompleted operand/union/test formations. The introducing
            // AST sites and exact key multiplicities were checked first.
            if(!dependent_owners.empty()&&entity->kind==EntityKind::Class) {
                const auto* c=static_cast<const ClassEntity*>(entity);
                auto it=dependent_owners.find(c);
                if(it!=dependent_owners.end()) {
                    const auto* f=c->templ;
                    return f&&f->pattern==key.primary&&f->arguments==key.arguments&&
                        f->argument_count==1&&key.count==1&&f->dependent&&
                        f->dependent_repeats==it->second&&!c->complete&&!c->scope;
                }
            }
            // Reconcile every dependent formation of checked descriptor
            // and pair declarations, including shared canonical arguments.
            if(!formations.empty()&&entity->kind==EntityKind::Class&&
               formations.contains(static_cast<const ClassEntity*>(entity))) {
                const auto* facts=static_cast<const ClassEntity*>(entity)->templ;
                if(!facts||facts->pattern!=key.primary||key.count!=facts->argument_count||
                   (key.count!=2&&(key.count!=1||!descriptor(analyzer,facts->pattern)))||
                   key.arguments!=facts->arguments)return false;
                // An unrelated template-id can hit exactly this key. The
                // converters share one key; the guide forms its own once.
                if(facts->dependent_repeats==formations.at(static_cast<const ClassEntity*>(entity)))return true;
            }
            if(entity->kind==EntityKind::Function) {
                const auto* method=static_cast<const FunctionEntity*>(entity);
                // check_class has verified the concrete bit operation,
                // including its selected body and both template arguments
                // for a cast. Its incoming uses are closed in binary_finish.
                if(decimal_bits.contains(method)) {
                    const auto* pattern=method->primary;
                    return pattern&&pattern==key.primary&&patterns.contains(pattern)&&
                        patterns.at(pattern).role==Role::BitAlgorithm&&HeadOf(pattern)&&
                        key.count==HeadOf(pattern)->count&&ArgumentsOf(method)==key.arguments;
                }
                if(deferred.contains(method))return method->primary==key.primary&&key.count==1;
            }
            note(key.primary);
            if(entity->kind==EntityKind::Function)note(static_cast<const FunctionEntity*>(entity)->primary);
            if(!probes.empty()&&entity->kind==EntityKind::Variable) {
                const auto* t=static_cast<const VariableEntity*>(entity)->templ;
                if(t)note(t->pattern);
            }
            if(!classes.empty()&&entity->kind==EntityKind::Class) {
                const auto* t=static_cast<const ClassEntity*>(entity)->templ;
                if(t)note_class(t->pattern);
            }
            return true;
        });
        return complete&&!selected&&!probe&&!instance;
    }
};
namespace {
using namespace syntax;
enum class Origin : uint8_t { unknown, automatic, temporary, stable };

bool mutable_bool_reference(const Type* t) {
    return t&&t->kind==TypeKind::LValueReference&&!t->cv&&t->element&&
        t->element->kind==TypeKind::Fundamental&&!t->element->cv&&
        t->element->fundamental==FundamentalType::Bool&&FundamentalTypeSize(t->element->fundamental,t->element->target)==1;
}
bool reference(const Type* t) {
    return t && (t->kind==TypeKind::LValueReference || t->kind==TypeKind::RValueReference);
}
bool scalar(const Type* t, bool allow_void=false) {
    if (!t || t->kind!=TypeKind::Fundamental || (t->cv & ~kConst)) return false;
    return t->fundamental==FundamentalType::Int || t->fundamental==FundamentalType::UnsignedInt ||
           t->fundamental==FundamentalType::Bool || (allow_void && IsVoid(t));
}
// Restricted unsigned-byte operand; NOT a general scalar admission.
bool byte_type(const Type* t) {
    return t && t->kind==TypeKind::Fundamental && !(t->cv & ~kConst) &&
        t->fundamental==FundamentalType::UnsignedChar &&
        FundamentalTypeSize(t->fundamental,t->target)==1;
}
// The production stack-distance helper needs the actual Native LP64
// uintptr_t value type. Keep the existing scalar reference/class/template
// domain unchanged: the new width is strictly a direct runtime value.
bool wide_unsigned(const Type* t) {
    return t&&t->kind==TypeKind::Fundamental&&!(t->cv&~kConst)&&
        t->target==target_model::Target::Linux&&t->fundamental==FundamentalType::UnsignedLongInt&&
        FundamentalTypeSize(t->fundamental,t->target)==8;
}
// Signed LP64 raw descriptor result: direct parameter and literal only;
// no general signed wide arithmetic or local owning storage.
bool wide_signed(const Type* t) {
    return t&&t->kind==TypeKind::Fundamental&&!(t->cv&~kConst)&&
        t->target==target_model::Target::Linux&&t->fundamental==FundamentalType::LongInt&&
        FundamentalTypeSize(t->fundamental,t->target)==8;
}
bool runtime_scalar(const Type* t,bool allow_void=false) {
    return scalar(t,allow_void)||wide_unsigned(t)||wide_signed(t);
}
bool value_scalar(const Type* t,bool allow_void=false) {
    return runtime_scalar(t,allow_void)||byte_type(t);
}
const Expr* bare(const Expr* e) {
    while(e && e->kind==ExprKind::Paren) e=static_cast<const ParenExpr*>(e)->inner;
    return e;
}
const Entity* named(const Expr* e) {
    e=bare(e);
    return e && e->kind==ExprKind::Id && e->facts ? e->facts->entity : nullptr;
}
const Expr* initializer(const Initializer* init) {
    if (!init) return nullptr;
    if (init->kind==InitializerKind::Parenthesized)
        return init->arguments.size==1 ? init->arguments[0] : nullptr;
    const auto* e=init->expression;
    if (e && e->kind==ExprKind::BracedInit) {
        const auto& list=static_cast<const BracedInitList&>(*e);
        if (list.has_c_designators || list.designators) return nullptr;
        return list.elements.size==1 ? list.elements[0] : nullptr;
    }
    return init->kind==InitializerKind::Assign ? e : nullptr;
}

// Only actual selected same-graph source roles. Neither this witness
// nor the enum/record identities escape the source checker.
struct GroupedExpectedDeclarationWitness {
    const EnumEntity* enumeration=nullptr;
    const ClassEntity* record=nullptr;
    const VariableEntity* kind=nullptr;
    const VariableEntity* index=nullptr;
    uint32_t location=UINT32_MAX;
    bool provider=false;
    NativeExpectedProviderPlan provider_plan{};
    NativeExpectedProjectionPlan caller_plan{};
};
bool grouped_expected_error_fields(GroupedExpectedDeclarationWitness& out,
    const Entity* k,const Entity* i) {
    if(!k||!i||k->kind!=EntityKind::Variable||i->kind!=EntityKind::Variable||
       !k->owner||k->owner!=i->owner||k->owner->kind!=ScopeKind::Class||
       !k->owner->entity||k->owner->entity->kind!=EntityKind::Class||
       !k->type||!k->type->canonical||k->type->cv||k->type->kind!=TypeKind::Enum||
       !k->type->entity||k->type->entity->kind!=EntityKind::Enum||!wide_unsigned(i->type)||i->type->cv)
        return false;
    const auto* en=static_cast<const EnumEntity*>(k->type->entity);
    const auto* cls=static_cast<const ClassEntity*>(k->owner->entity);
    const auto* kind=static_cast<const VariableEntity*>(k);
    const auto* index=static_cast<const VariableEntity*>(i);
    if(!en->type||en->type->canonical!=k->type->canonical||!cls->complete||cls->scope!=k->owner||
       !kind->data_member||!index->data_member||cls->members!=kind->data_member||
       kind->data_member->next!=index->data_member||index->data_member->next||
       kind->data_member->ordinal||index->data_member->ordinal!=1||
       (out.enumeration&&(out.enumeration!=en||out.record!=cls||out.kind!=kind||out.index!=index)))
        return false;
    out.enumeration=en;out.record=cls;out.kind=kind;out.index=index;return true;
}
GroupedExpectedDeclarationWitness grouped_expected_declaration_witness(const TranslationUnit& tree,
    const SemanticGraph& graph,Analyzer& analyzer,uint32_t builtin_begin,uint32_t builtin_end) {
    GroupedExpectedDeclarationWitness out;
    if(graph.expected_primary_constraint_observations.rows().empty())return {};
    // Existing exact provider plan needs completed actual layout; no
    // additional analyzer request or selected lowering here.
    NativeExpectedProviderPlan plan;
    if(graph.unexpected_guide_observations.selection_count()&&
       BuildNativeExpectedProviderPlan(tree,graph,builtin_begin,builtin_end,plan)) {
        unsigned errors=0,values=0,enumerators=0;
        for(const auto& row:plan.returns) {
            if(!row.enumerator){++values;continue;}
            if(!grouped_expected_error_fields(out,row.kind,row.index)||!row.enumerator->facts||
               !row.enumerator->facts->entity||row.enumerator->facts->entity->kind!=EntityKind::Enumerator)return {};
            const auto* e=static_cast<const EnumeratorEntity*>(row.enumerator->facts->entity);
            if(e->enumeration!=out.enumeration||e->value_dependent||e->extended_value||e->value.bits>1||
               !e->type||e->type->canonical!=out.enumeration->type->canonical||
               (enumerators&(1u<<e->value.bits)))return {};
            enumerators|=1u<<e->value.bits;++errors;
            if(out.location==UINT32_MAX)out.location=row.enumerator->location;
        }
        if(errors!=2||values!=1||enumerators!=3)return {};
        out.provider=true;out.provider_plan=plan;return out;
    }
    // One existing whole caller plan: it performs the bounded complete
    // ordinary layout request only after its genuine source shape check.
    NativeExpectedProjectionPlan caller;
    NativeExpectedProjectionDiagnostic diagnostic;
    if(!BuildNativeExpectedProjectionPlan(tree,graph,builtin_begin,builtin_end,caller,diagnostic,
        [&](const Type* type,uint64_t& size,uint64_t& align){return analyzer.object_layout(type,size,align);}))return {};
    const auto* first=caller.reads[0].owner;
    unsigned ordinals=0,values=0,errors=0;
    const VariableEntity* owners[4]={};
    unsigned counts[4]={},bits[4]={};
    for(const auto& row:caller.reads) {
        if(!row.owner||!first||ClassOf(row.owner->type)!=ClassOf(first->type)||
           !row.function||row.function!=caller.reads[0].function||row.lexical_ordinal>=4||
           row.guard_bit>1||!row.lexical_initializer||!row.lexical_scope||
           row.lexical_scope!=caller.reads[0].lexical_scope||
           !row.lexical_dtors[0]||!row.lexical_dtors[1]||!row.lexical_dtors[2])return {};
        const unsigned i=row.lexical_ordinal;
        if(owners[i]&&(owners[i]!=row.owner||bits[i]!=row.guard_bit))return {};
        owners[i]=row.owner;bits[i]=row.guard_bit;++counts[i];ordinals|=1u<<i;
        if(!row.guard_bit) {
            const auto* record=row.active?ClassOf(row.active->type):nullptr;
            if(!record||!record->members||!record->members->next||
               !grouped_expected_error_fields(out,record->members->variable,record->members->next->variable))return {};
            if(out.location==UINT32_MAX)out.location=row.leaf->location;
        }
    }
    for(unsigned i=0;i<4;++i) {
        if(!owners[i]||counts[i]!=(bits[i]?1u:2u))return {};
        for(unsigned j=0;j<i;++j)if(owners[i]==owners[j])return {};
        if(bits[i])++values;else ++errors;
    }
    if(values!=2||errors!=2||ordinals!=15)return {};
    out.caller_plan=caller;
    return out;
}

struct Local {
    Origin origin = Origin::unknown;
    bool admitted = false;
    // A proved readonly view is tied to its actual immutable local owner.
    const Entity* owner = nullptr;
    bool borrow_owner_ready=false; // only after actual initializer was checked
    bool exclusive_loan=false;
};
struct ActiveLoans {std::size_t shared=0;const Entity* exclusive=nullptr;};
struct Edge { const FunctionEntity* from; const FunctionEntity* to; uint32_t loc; };
struct Definition { const FunctionBody* body; uint32_t loc; };
struct LoopFrame {
    const Stmt* statement;
    const Entity* index;
    std::size_t prior_multiplier;
};

class Check {
    using RangeDeclarations=strict_range::Declarations<Check,NativeStrictTemplateAudit>;
    friend RangeDeclarations;
    RangeDeclarations range_{*this};
    using ListDeclarations=strict_range::ListDeclarations<Check,NativeStrictTemplateAudit>;
    friend ListDeclarations;
    ListDeclarations lists_{*this};
    bool observed_new_alignment() const {
        const auto* t=NativeStrictTemplateAudit::new_alignment(analyzer_);
        return t&&t->kind==TypeKind::Enum&&t->entity&&t->entity->kind==EntityKind::Enum&&
            inert_alignment_types_.contains(static_cast<const EnumEntity*>(t->entity));
    }
    using Interfaces=strict_interface::Declarations<Check>;
    friend Interfaces;
    Interfaces interfaces_{*this};
    using ForwardDeclarations=strict_interface::Forwards<Check,NativeStrictTemplateAudit>;
    friend ForwardDeclarations;
    ForwardDeclarations forwards_{*this};
    NativeStrictScopeResult out_;
    const SemanticGraph& graph_;
    const unsigned edition_;
    Analyzer& analyzer_;
    const NativeStrictSummarySet* summaries_;
    const GroupedExpectedDeclarationWitness* grouped_expected_=nullptr;
    NativeStrictGroupedDeclarationObservation* grouped_observation_=nullptr;
    NativeStrictGroupedCandidateSource* grouped_candidate_=nullptr;
    bool grouped_provider_runtime_ready_=false,grouped_caller_runtime_ready_=false,grouped_caller_body_checked_=false;
    std::unordered_set<const ClassEntity*> grouped_independent_records_;
    const NativeAllocationRoleSource* allocation_role_;
    const NativeStrictUnexpectedPlan* unexpected_enrolled_=nullptr;
    bool unexpected_observe_lowir_=false;
    const UnexpectedConstraintObservation* expected_provider_unexpected_=nullptr;
    const ExpectedPrimaryConstraintObservation* expected_provider_primary_[2]={};
    const Binding* expected_provider_task_alias_=nullptr;
    const Binding* expected_provider_result_alias_=nullptr;
    const FunctionEntity* expected_provider_alias_prototypes_[2]={};
    const VariableEntity* expected_provider_layout_object_=nullptr;
    uint32_t expected_provider_layout_location_=UINT32_MAX;
    NativeExpectedProviderPlan expected_provider_plan_{};
    uint8_t expected_provider_function_mask_=0;
    std::array<uint64_t,6> expected_provider_layout_values_{};
    const NativeStrictExpectedProviderSource* expected_provider_witness_=nullptr;
    const UnexpectedGuideObservations::Written* expected_provider_guide_=nullptr;
    const ClassEntity* expected_caller_unexpected_primary_=nullptr;
    const UnexpectedGuideObservations::Selected* expected_provider_selections_[2]={};
    uint8_t unexpected_alias_mask_=0,unexpected_read_mask_=0;
    const FunctionEntity* allocation_provider_=nullptr;
    const FunctionEntity* release_provider_=nullptr;
    std::size_t allocation_declarations_=0,release_declarations_=0;
    void observe_allocation_role(const Binding* binding,const Declarator* declarator) {
        if(!allocation_role_||!binding||!binding->entity||
           binding->entity->kind!=EntityKind::Function||!binding->name)return;
        const std::string_view name(binding->name->spelling,binding->name->length);
        if(name!="malloc"&&name!="free")return;
        const bool allocating=name=="malloc";
        auto& seen=allocating?allocation_declarations_:release_declarations_;
        auto& provider=allocating?allocation_provider_:release_provider_;
        ++seen;
        if(seen!=1||!analyzer_.source_positions()){provider=nullptr;return;}
        const auto role=classify_native_allocation_role(graph_,binding,declarator,*analyzer_.source_positions(),
            allocation_role_->path,allocation_role_->text,allocation_role_->device,allocation_role_->inode);
        if(role==(allocating?NativeAllocationRole::allocate:NativeAllocationRole::release))
            provider=static_cast<const FunctionEntity*>(binding->entity);
    }
    std::unordered_map<const ClassEntity*,std::vector<const DataMember*>> class_shapes_;
    // Closed by-value records never enter the existing local aggregate
    // domain. Every use needs its own source, LowIR and ABI witness.
    std::unordered_set<const ClassEntity*> pair_records_;
    const ClassEntity* pair_record(const Type* t) {
        if(!t||t->kind!=TypeKind::Class||t->cv||!t->entity||t->entity->kind!=EntityKind::Class)return nullptr;
        const auto* cls=static_cast<const ClassEntity*>(t->entity);
        return pair_records_.contains(cls)&&same_type(t,cls->type)?cls:nullptr;
    }
    std::unordered_set<const ClassEntity*> wide_record_classes_;
    std::unordered_set<const Expr*> wide_record_read_operands_;
    // Exact actual namespace declarations, indexed once on first written enum.
    bool enum_indexed_=false;
    std::unordered_map<const EnumSpecifier*,const EnumEntity*> enum_definitions_;
    std::unordered_set<const EnumEntity*> inert_int_enums_;
    std::unordered_set<const EnumEntity*> enum_shapes_;
    std::unordered_set<const EnumeratorEntity*> enum_values_;
    std::unordered_set<const ClassEntity*> type_only_patterns_;
    std::unordered_set<const ClassEntity*> inert_value_patterns_;
    std::unordered_map<const Binding*,const ClassEntity*> checked_boolean_aliases_;
    std::unordered_map<const ClassEntity*,uint32_t> inert_byte_records_;
    std::unordered_set<const ClassEntity*> inert_opaque_classes_;
    std::unordered_set<const ClassEntity*> static_scalar_classes_;
    std::unordered_map<const FunctionEntity*,Definition> static_scalar_members_;
    std::unordered_map<const FunctionEntity*,std::unordered_set<const FunctionEntity*>> static_direct_demands_;
    const Entity* enum_parameter_=nullptr;
    std::unordered_map<const FunctionEntity*,Definition> immediate_definitions_;
    std::unordered_map<const FunctionEntity*,Definition> definitions_;
    std::unordered_map<const FunctionEntity*,bool> template_patterns_;
    std::vector<const FunctionEntity*> order_;
    std::unordered_map<const Entity*,Local> locals_;
    std::unordered_map<const Entity*,std::size_t> tls_;
    // A known member is the actual semantic DataMember identity; nullptr
    // means no must-active alternative survives the checked paths.
    using UnionState=std::unordered_map<const Entity*,const DataMember*>;
    UnionState active_unions_;
    struct UnionBranch {UnionState entry,then_state;uint32_t location;};
    std::unordered_map<const Entity*,ActiveLoans> owner_loans_;
    bool arithmetic_in_function_=false;
    std::unordered_map<const Entity*,uint32_t> borrow_parameters_;
    const Entity* array_view_parameter_=nullptr;
    const Entity* mutable_bool_parameter_=nullptr;
    std::unordered_map<const FunctionEntity*,bool> external_matches_;
    std::vector<std::vector<const Entity*>> scopes_;
    std::vector<Edge> edges_;
    std::vector<LoopFrame> loops_;
    std::unordered_set<const Stmt*> active_loops_;
    std::unordered_set<const Entity*> active_indices_;
    static constexpr std::size_t loop_work_limit=1u<<20;
    std::size_t loop_work_remaining_=loop_work_limit, loop_multiplier_=1;
    const FunctionEntity* function_=nullptr;
    const Type* result_=nullptr;
    std::size_t budget_=1u<<18;
    bool exhausted_=false;
    uint32_t builtin_begin_=0, builtin_end_=0;

    void finding(uint32_t loc,const char* code,const char* message,bool unsupported) {
        // The first bounded set suffices to reject; no unbounded diagnostics.
        if (out_.findings.size()<64) out_.findings.push_back({code,message,loc,unsupported});
    }
    void unknown(uint32_t loc,const char* message) {finding(loc,"CXN0001",message,true);}
    bool step(uint32_t loc) {
        if(exhausted_) return false;
        if(budget_==0) {
            unknown(loc,"native scalar scope node budget exhausted");exhausted_=true;return false;
        }
        --budget_;return true;
    }
    const FunctionEntity* function(const Binding* binding) {
        return binding && binding->entity && binding->entity->kind==EntityKind::Function
            ? static_cast<const FunctionEntity*>(binding->entity) : nullptr;
    }
    static bool written_requires(const Declarator* d) {
        // Only mark the existence of a written obligation. Its truth is
        // never decided from the source syntax by this pass.
        for(;d;d=d->nested)
            for(const auto& suffix:d->suffixes)if(RequiresClause(&suffix))return true;
        return false;
    }
    bool constraint_proved(const FunctionEntity* f) {
        if(!f || !f->primary)return false;
        auto pattern=template_patterns_.find(f->primary);
        if(pattern==template_patterns_.end())return false;
        const auto* predicate=f->constraint_predicate;
        if(!pattern->second && !predicate)return true;
        // Real satisfaction was already evaluated/cached by the Native
        // specialization producer, for these exact semantic arguments.
        // Unresolved/dependent acceptance or a missing predicate is not
        // a proof; do not normalize or query satisfaction again in Strict.
        return predicate && f->constraint_satisfaction_proved &&
               predicate->kind==EntityKind::ConstraintPredicate &&
               predicate->head==HeadOf(f->primary) &&
               predicate->normalization_state!=FactState::InProgress;
    }
    bool concrete_arguments(const FunctionEntity* f,uint32_t loc) {
        const auto* head=f&&f->primary?HeadOf(f->primary):nullptr;
        const auto* arguments=f?ArgumentsOf(f):nullptr;
        if(!head || !arguments || !head->count)return false;
        for(uint32_t i=0;i<head->count;++i) {
            if(!step(loc))return false;
            const auto* argument=arguments[i];
            if(!scalar(argument) || argument->dependence==2 || !checked_type(argument))return false;
        }
        return true;
    }
    void explicit_specialization(const TemplateDecl& t) {
        // This is a source-defined, independently typed concrete function,
        // not an implicitly instantiated copy of the primary body. It can
        // be an emission root even when no admitted caller names it.
        const auto* d=t.declaration;
        if(TemplateConstraint(t) || !d) {unknown(t.location,"unsupported explicit specialization");return;}
        if(d->kind==DeclKind::Simple) {
            const auto& simple=static_cast<const SimpleDecl&>(*d);
            const auto* f=simple.declarators.size==1 && !simple.declarators[0].initializer
                ?function(simple.declarators[0].declared):nullptr;
            if(!f || !f->explicit_specialization || !f->primary || !template_patterns_.contains(f->primary))
                unknown(t.location,"explicit specialization declaration has no checked primary identity");
            // Declaration only: actual definition/argument checks are done
            // once, if a same-TU concrete definition is present.
            return;
        }
        if(d->kind!=DeclKind::Function) {unknown(t.location,"explicit specialization outside native function scope");return;}
        const auto& declaration=static_cast<const FunctionDecl&>(*d);
        const auto* f=function(declaration.declared);
        if(!f || !f->explicit_specialization || f->instantiated || f->templated || f->member ||
           !f->primary || !template_patterns_.contains(f->primary) || f->owner!=f->primary->owner ||
           f->is_constexpr || f->is_consteval || f->explicit_instantiation || f->extern_instantiation ||
           PatternOf(f) || !f->defined || f->unanalyzed_body || !f->scope || f->scope->entity!=f ||
           !f->body || !f->body->body || f->body->body!=declaration.body.body ||
           f->body->try_block || f->body->ctor_initializer || f->body->reserved_call ||
           !binding_identity(declaration.declared) || !f->type || !f->type->canonical ||
           f->type->canonical->kind!=TypeKind::Function || !concrete_arguments(f,t.location) || !constraint_proved(f)) {
            unknown(t.location,"explicit specialization lacks a checked concrete definition or constraint identity");return;
        }
        if(definitions_.emplace(f,Definition{f->body,d->location}).second)order_.push_back(f);
    }
    // Type-only, single-parameter identity/one-wrapper-removal patterns.
    // Prove actual semantic declarations, not template spelling or name.
    // No pattern is added to the runtime class/object whitelist.
#include "sema/native_strict_value_identity.inc"
#include "sema/native_strict_forward_type_alias.inc"
#include "sema/native_strict_void_pack_alias.inc"
#include "sema/native_strict_bool_selector.inc"
#include "sema/native_strict_same_type.inc"
#include "sema/native_strict_cv_composition.inc"
#include "sema/native_strict_unary_predicates.inc"
#include "sema/native_strict_reference_or.inc"
#include "sema/native_strict_pointer_delegate.inc"
#include "sema/native_strict_remove_pointer.inc"
#include "sema/native_strict_type_shape.inc"
#include "sema/native_strict_shape_delegate.inc"
#include "sema/native_strict_type_transform.inc"
#include "sema/native_strict_enum_transform.inc"
#include "sema/native_strict_type_skeleton.inc"
#include "sema/native_strict_common_pair.inc"
#include "sema/native_strict_unsigned_map.inc"
#include "sema/native_strict_invocation.inc"
#include "sema/native_strict_invocation_probe.inc"
#include "sema/native_strict_invocation_facade.inc"
#include "sema/native_strict_trivial_copy.inc"
#include "sema/native_strict_trivial_copy_forward.inc"
#include "sema/native_strict_expected_alternative.inc"
#include "sema/native_strict_mixed_storage.inc"
#include "sema/native_strict_unexpected_source.inc"
    using InertRole=NativeStrictTemplateAudit::Role;
    using InertPattern=NativeStrictTemplateAudit::Pattern;
    NativeStrictTemplateAudit::Patterns inert_functions_;
    NativeStrictTemplateAudit::Probes default_probes_;
    NativeStrictTemplateAudit::Classes inert_class_templates_;
    NativeStrictTemplateAudit::Formations record_formations_;
#include "sema/native_strict_reference_cast.inc"
#include "sema/native_strict_utility_exchange.inc"
#include "sema/native_strict_exchange.inc"
#include "sema/native_strict_default_probe.inc"
#include "sema/native_strict_integral_guard.inc"
#include "sema/native_strict_integral_projection.inc"
#include "sema/native_strict_numeric_traits.inc"
#include "sema/native_strict_record_elements.inc"
#include "sema/native_strict_dispatch_tag.inc"
#include "sema/native_strict_new_declarations.inc"
#include "sema/native_strict_callback.inc"
#include "sema/native_strict_inline_slot.inc"
#include "sema/native_strict_dormant_allocator.inc"
#include "sema/native_strict_dormant_optional.inc"
#include "sema/native_strict_dormant_unique.inc"
#include "sema/native_strict_sequence.inc"
#include "sema/native_strict_integer_comparison.inc"
#include "sema/native_strict_dormant_concepts.inc"
#include "sema/native_strict_inert_function.inc"
#include "sema/native_strict_record_comparison.inc"
#include "sema/native_strict_template_record.inc"
#include "sema/native_strict_type_tags.inc"
#include "sema/native_strict_iterator_traits.inc"
#include "sema/native_strict_iterator_operations.inc"
    bool type_only_template(const TemplateDecl& t,const Scope* transform_scope=nullptr) {
        const auto* list=t.parameters;
        const auto* d=t.declaration;
        if(!list||list->parameters.size!=1||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class)return false;
        const auto* written_param=list->parameters[0];
        if(!written_param||written_param->kind!=TemplateParameterKind::Type||!written_param->name||
           written_param->pack||written_param->default_type||written_param->default_value)return false;
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* written=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!written||written->key!=TokenKind::KW_STRUCT||written->final||written->has_base_clause||
           !written->bases.empty()||written->attributes||written->pack||!written->name||
           written->name->global||written->name->dependent_qualifier||written->name->components.size!=1||
           written->name->last().kind!=NameComponentKind::Identifier||written->name->last().template_keyword||
           written->members.size!=1||!written->members[0]||written->members[0]->kind!=DeclKind::Alias)return false;
        if(!step(t.location)||!step(written->members[0]->location))return false;
        const auto& alias=static_cast<const AliasDecl&>(*written->members[0]);
        if(alias.attributes||!alias.name||!alias.type||alias.type->specifiers.size!=1||
           !selector_empty_declarator(alias.type->declarator))return false;
        if(transform_scope) {
            if(alias.type->specifiers[0].kind!=DeclSpecKind::Decltype)return false;
        }else if(!expected_param_name(transform_name(alias.type),written_param->name))return false;
        const auto* binding=alias.declared;
        const auto* owner=binding&&binding->entity?binding->entity->owner:nullptr;
        const auto* cls=owner&&owner->kind==ScopeKind::Class&&owner->entity&&owner->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(owner->entity):nullptr;
        const auto* facts=cls?cls->templ:nullptr;
        const auto* head=facts?facts->head:nullptr;
        if(!cls||!facts||!head||facts->definition!=written||
           (facts->role!=TemplateRole::Template&&facts->role!=TemplateRole::Partial)||
           facts->explicit_specialization||facts->explicit_instantiation||facts->extern_instantiation||facts->alias_stand_in||
           !cls->name||cls->name!=written->name->last().identifier||!cls->owner||cls->owner->kind!=ScopeKind::Namespace||
           cls->scope!=owner||owner->entity!=cls||!facts->definition_parameters||
           owner->parent!=facts->definition_parameters||facts->definition_parameters->kind!=ScopeKind::TemplateParameters||
           !cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||!checked_type(cls->type)||
           !cls->complete||cls->anonymous||!cls->empty||cls->dynamic||cls->polymorphic||cls->members||
           cls->member_count||cls->bases||cls->base_count||cls->user_declared_constructor||
           cls->has_conversion_functions||cls->dependent_bases||cls->inherits_constructors||
           cls->members_initialized||cls->pack||cls->packed||cls->may_alias||cls->alignment_request||
           head->count!=1||head->trailing_pack!=1||!head->parameters||
           (head->defaults&&head->defaults[0])||(head->default_values&&head->default_values[0]))return false;
        const auto* param=head->parameters[0];
        if(!param||param->kind!=EntityKind::TemplateParameter||param->non_type||param->template_template||param->pack||
           param->name!=written_param->name||param->index!=0||!param->type||
           param->type->kind!=TypeKind::TemplateParameter||param->type->cv||!checked_type(param->type))return false;
        const auto* param_entry=graph_.names.find(facts->definition_parameters,written_param->name);
        const auto* param_binding=param_entry?param_entry->type:nullptr;
        if(!param_binding||!param_binding->entity||param_binding->entity->kind!=EntityKind::TemplateParameter||
           !same_type(param_binding->type,param->type))return false;
        const auto* alias_entry=graph_.names.find(owner,alias.name);
        if(!alias_entry||alias_entry->type!=binding||binding->kind!=BindingKind::TypeAlias||
           !binding->entity||binding->entity->kind!=EntityKind::Typedef||binding->name!=alias.name||
           binding->declared_in!=owner||binding->aligned_alias||!same_type(binding->type,binding->entity->type)||
           (!transform_scope&&!same_type(binding->type,param->type)))return false;
        const auto* name_entry=graph_.names.find(cls->owner,cls->name);
        const auto* declared=name_entry?name_entry->tag:nullptr;
        const bool partial=facts->role==TemplateRole::Partial;
        if(!declared||!IsClassTemplate(declared)||declared->name!=cls->name||
           declared->declared_in!=cls->owner)return false;
        if(transform_scope)return !partial&&declared->entity==cls&&!written->name->last().has_arguments&&
            transform_scope==cls->owner&&builtin_transform(t,cls,alias,param);
        if(partial) {
            const auto* primary=facts->pattern;
            if(!primary||declared->entity!=primary||!type_only_patterns_.contains(primary)||
               !written->name->last().has_arguments||written->name->last().arguments.size!=1||
               facts->argument_count!=1||!facts->arguments||!facts->arguments[0])return false;
            const auto* arg=facts->arguments[0];
            if(!checked_type(arg))return false;
            const bool cv=arg->kind==TypeKind::TemplateParameter&&(arg->cv==kConst||arg->cv==kVolatile)&&
                same_type(arg->unqualified,param->type);
            const bool wrapper=!arg->cv&&(arg->kind==TypeKind::Pointer||arg->kind==TypeKind::LValueReference||
                arg->kind==TypeKind::RValueReference)&&same_type(arg->element,param->type);
            if(!cv&&!wrapper)return false;
        } else if(declared->entity!=cls||written->name->last().has_arguments)return false;
        if(!type_only_patterns_.insert(cls).second)return false;
        remember_simple_transform(cls,facts,alias.name,partial);
        ++out_.type_only_template_checks;++out_.type_only_template_alias_checks;
        if(partial)++out_.type_only_template_partial_checks;
        return true;
    }
    bool check_opaque_demand(const FunctionEntity* f) {
        if(!projections_.primary&&!callable_.owner&&inert_opaque_classes_.empty()&&type_tags_.empty()&&iterator_traits_.empty()&&
           !interfaces_.active()&&!forwards_.active()&&!emit_.digits&&!decimal_.primary&&!floats_.extended&&!mb_.record)return true;
        if(!inert_opaque_classes_.empty())++out_.sdk_inert_opaque_demand_checks;
        bool declaration_only=false,interface_type=false;
        const auto blocked=[&](const ClassEntity* c) {
            interface_type=projection_class(c)||callable_class(c)||interfaces_.contains(c)||forwards_.contains(c)||unit_family_class(c)||view_family(c)||borrowed_family(c)||
                (c&&(c==emit_.digits||c==emit_.record||c==decimal_.primary||c==floats_.extended||c==mb_.record||stream_class(c)||string_class(c)||
                     (formatting_.primary&&c->templ&&c->templ->pattern==formatting_.primary)||
                     (decimal_.primary&&c->templ&&c->templ->pattern==decimal_.primary)));
            declaration_only=type_tags_.contains(c)||iterator_traits_.contains(c)||
                (c&&c->templ&&iterator_traits_.contains(c->templ->pattern));
            return declaration_only||inert_opaque_classes_.contains(c)||interface_type;
        };
        const auto reject=[&](){
            unknown(UINT32_MAX,interface_type?"runtime function demand involving a declaration-only interface":
                declaration_only?"runtime function demand involving a declaration-only iterator type":
                "runtime function demand involving an inert opaque record is outside Native scope");
            return false;
        };
        if(!f||!f->type||!f->type->canonical||f->type->canonical->kind!=TypeKind::Function)return reject();
        if(parser_active_&&f==parser_.parse&&text_owner_.closed)return true;
        if(parser_forward_demand(f))return true;
        const auto* home=f->owner;
        if(home&&home->kind==ScopeKind::Class&&home->entity&&home->entity->kind==EntityKind::Class&&
           blocked(static_cast<const ClassEntity*>(home->entity)))return reject();
        std::vector<const Type*> pending{f->type->canonical};
        while(!pending.empty()) {
            const auto* t=pending.back();pending.pop_back();
            if(!step(UINT32_MAX))return false;
            if(!t)return reject();
            switch(t->kind) {
            case TypeKind::Class:
                if(!t->entity||t->entity->kind!=EntityKind::Class||
                   blocked(static_cast<const ClassEntity*>(t->entity)))return reject();
                break;
            case TypeKind::Pointer:case TypeKind::LValueReference:case TypeKind::RValueReference:
            case TypeKind::Array:case TypeKind::BlockPointer:
                pending.push_back(t->element);break;
            case TypeKind::MemberPointer:
                pending.push_back(t->owner);pending.push_back(t->element);break;
            case TypeKind::Function:
                pending.push_back(t->element);
                for(uint32_t i=0;i<t->param_count;++i) {
                    if(!step(UINT32_MAX))return false;
                    if(!t->params)return reject();
                    pending.push_back(t->params[i]);
                }
                break;
            default:break;
            }
        }
        return true;
    }
    void check_inert_demands() {
        if(!throw_finish())unknown(UINT32_MAX,"unaccounted exception construction or throw helper use");
        if(!string_prepare()) {
            unknown(UINT32_MAX,"unproved string policy declarations");return;
        }
        if(!rounding_prepare()) {
            unknown(UINT32_MAX,"unproved selected decimal rounding algorithms");return;
        }
        if(!audit_cv_compositions()||!audit_unary_predicates()||!audit_remove_pointer_patterns()||
           !audit_integral_guards()||!audit_inert_functions()||!audit_dormant_searches()||
           !audit_dormant_text()||!audit_dormant_new())return;
        forwards_.finish();
        if(!multibyte_finish())unknown(UINT32_MAX,"unproved multibyte state definition or demand");
        if(!string_operator_finish())unknown(UINT32_MAX,"unproved owning string operator family");
        if(!string_parse_finish())unknown(UINT32_MAX,"unproved numeric string parser");
        interfaces_.finish(out_.dormant_throw_constructor,parsing_.finished?parsing_.invalid:nullptr,
                           parsing_.finished?parsing_.range:nullptr);
        if(!wide_string_finish())unknown(UINT32_MAX,"incomplete code unit string aliases");
        if(!string_fp_finish()||!string_access_finish())unknown(UINT32_MAX,"unproved string conversion demand");
        if(!float_finish())unknown(UINT32_MAX,"unproved floating classifier or demand");
        if(!binary_finish())unknown(UINT32_MAX,"unaccounted dependent floating representation");
        if(!rounding_finish())unknown(UINT32_MAX,"unproved decimal rounding demand");
        if(!expansion_finish())unknown(UINT32_MAX,"unproved decimal expansion demand");
        if(!render_finish())unknown(UINT32_MAX,"unaccounted decimal conversion caller");
        if(!decimal_finish())unknown(UINT32_MAX,"unaccounted decimal specialization or demand");
        if(!string_finish())unknown(UINT32_MAX,"incomplete owning string declarations or use");
        if(!view_finish())unknown(UINT32_MAX,"incomplete or demanded view formation");
        if(!vec_complete())unknown(UINT32_MAX,"incomplete or used vector predicate family");
        if(!cursor_complete())unknown(UINT32_MAX,"incomplete dependent cursor formations");
        if(!stream_forward_complete())unknown(UINT32_MAX,"incomplete stream alias or policy specialization");
        if(!unit_finish())unknown(UINT32_MAX,"incomplete or demanded character-policy template family");
        if(!fold_.pattern&&!projections_.primary&&!callable_.owner&&!mb_.record&&!floats_.extended&&!decimal_.primary&&!forwards_.active()&&!interfaces_.active()&&!range_.active()&&numeric_primaries_.empty()&&deferred_byte_operations_.empty()&&inert_value_patterns_.empty()&&type_only_patterns_.empty()&&inert_byte_records_.empty()&&
           inert_opaque_classes_.empty()&&static_scalar_classes_.empty()&&inert_functions_.empty()&&
           default_probes_.empty()&&inert_class_templates_.empty()&&type_tags_.empty())return;
        const auto audit=[&](const DemandList* node,bool root) {
            while(node) {
                if(!step(UINT32_MAX))return;
                if(!type_only_patterns_.empty())++out_.type_only_template_demand_checks;
                if(!inert_value_patterns_.empty())++out_.inert_value_demand_checks;
                if(!inert_byte_records_.empty())++out_.inert_record_demand_checks;
                const auto* f=node->function;
                if(!f){unknown(UINT32_MAX,"missing actual runtime demand identity");return;}
                // Only a direct projection with independently reconciled
                // pre-deduplication uses may consume a root demand here.
                if(root&&node->call&&f==out_.dormant_throw_constructor&&node==f->demand_node) {
                    node=node->next;continue;
                }
                if(root&&node->call&&text_owner_.closed&&interfaces_.adapter_root(node)) {
                    node=node->next;continue;
                }
                if(root&&node->call&&text_owner_.closed&&text_owner_.roots.contains(f)) {
                    node=node->next;continue;
                }
                if(root&&node->call&&view_projected_.contains(f)){node=node->next;continue;}
                if(numeric_methods_.contains(f)&&!static_scalar_members_.contains(f)) {
                    unknown(UINT32_MAX,"runtime use of a declaration-only numeric trait");return;
                }
                if(deferred_byte_operations_.contains(f)) {
                    unknown(UINT32_MAX,"byte operation demand lacks a checked pointer extent or value proof");return;
                }
                if(inert_function_demand(f)&&!inline_instances_.contains(f)&&!range_.consume_projection(node)) {
                    unknown(UINT32_MAX,"runtime demand on a declaration-only function template");return;
                }
                if(!check_opaque_demand(f))return;
                const auto* scope=f->owner;
                if(scope&&scope->kind==ScopeKind::Class&&scope->entity&&scope->entity->kind==EntityKind::Class) {
                    const auto* cls=static_cast<const ClassEntity*>(scope->entity);
                    const auto* facts=cls->templ;
                    if(inert_class_templates_.contains(cls)||(facts&&inert_class_templates_.contains(facts->pattern))) {
                        unknown(UINT32_MAX,"runtime member demand on a declaration-only class template");return;
                    }
                    if(static_scalar_classes_.contains(cls)) {
                        ++out_.static_member_demand_checks;
                        if(!node->call||!static_scalar_members_.contains(f)||!definitions_.contains(f)) {
                            unknown(UINT32_MAX,"static scalar class demand lacks a checked same-TU direct member body");return;
                        }
                    }
                    if(inert_value_patterns_.contains(cls)||(facts&&inert_value_patterns_.contains(facts->pattern))) {
                        unknown(UINT32_MAX,"runtime member demand from checked inert value template is outside Native scope");return;
                    }
                    if(inert_byte_records_.contains(cls)) {
                        unknown(UINT32_MAX,"runtime member demand from checked inert byte record is outside Native scope");return;
                    }
                    if(type_only_patterns_.contains(cls)||(facts&&
                       (type_only_patterns_.contains(facts->pattern)||type_only_patterns_.contains(facts->partial)))) {
                        unknown(UINT32_MAX,"runtime member demand from checked type-only template is outside Native scope");return;
                    }
                }
                node=node->next;
            }
        };
        audit(graph_.root_demands,true);
        if(!range_.complete())unknown(UINT32_MAX,"missing projected scalar initializer demand");
        for(const auto* f:out_.checked_functions)if(!exhausted_&&check_opaque_demand(f))audit(f->demands,false);
    }
    // Reuse the same exact declaration predicates and actual dependent
    // identity maps. Mixed-union storage is NOT an inert grouped rule.
    // The existing actual demand audits remain mandatory.
    bool type_only_declaration(const TemplateDecl& t,bool allow_mixed_storage) {
        return type_only_template(t)||type_only_forwarding_alias(t)||type_only_void_pack_alias(t)||
            type_only_bool_selector(t)||type_only_bool_selector_alias(t)||type_only_same_pattern(t)||
            type_only_unary_predicate(t)||type_only_reference_or(t)||type_only_pointer_delegate(t)||
            type_only_remove_pointer(t)||type_only_remove_pointer_forward(t)||type_only_trivial_copy(t)||
            type_only_trivial_copy_forward(t)||type_only_expected_alternative(t)||
            (allow_mixed_storage&&type_only_mixed_union(t))||type_only_cv_composition(t)||
            type_only_cv_composed_forward(t)||inert_value_primary(t)||inert_value_alias_template(t);
    }
    void template_pattern(const TemplateDecl& t,const TemplateDecl*& fresh_prototype) {
        const auto* list=t.parameters;
        if(!list) {unknown(t.location,"template head outside native basic function scope");return;}
        if(list->parameters.empty()){explicit_specialization(t);return;}
        if((!summaries_||grouped_observation_)&&type_only_declaration(t,!summaries_)) {
            if(summaries_)++grouped_observation_->inert_templates;
            return;
        }
        bool constrained=TemplateConstraint(t)!=nullptr;
        for(const auto* p:list->parameters) {
            if(!step(p?p->location:t.location))return;
            if(!p || (p->kind!=TemplateParameterKind::Type && p->kind!=TemplateParameterKind::ConstrainedType) ||
               p->pack || p->default_type) {
                unknown(p?p->location:t.location,"template parameter outside native basic type substitution");return;
            }
            constrained=constrained || p->kind==TemplateParameterKind::ConstrainedType;
        }
        const auto* d=t.declaration;
        if(d && d->kind==DeclKind::Concept) {
            // Native concept declaration has no runtime emission, and its
            // selected uses need real predicate evidence. No generic body
            // or concept's source text is treated as a safety proof.
            if(!static_cast<const ConceptDecl&>(*d).constraint)
                unknown(d->location,"concept declaration lacks a Native constraint definition");
            return;
        }
        const FunctionEntity* primary=nullptr;
        if(d && d->kind==DeclKind::Function) {
            const auto& f=static_cast<const FunctionDecl&>(*d);
            primary=function(f.declared);
            constrained=constrained || written_requires(f.declarator);
        } else if(d && d->kind==DeclKind::Simple) {
            const auto& simple=static_cast<const SimpleDecl&>(*d);
            if(simple.declarators.size==1 && !simple.declarators[0].initializer) {
                primary=function(simple.declarators[0].declared);
                constrained=constrained || written_requires(simple.declarators[0].declarator);
            }
        }
        const auto* head=primary?HeadOf(primary):nullptr;
        if(!primary || !head || !primary->templated || primary->member || primary->instantiated ||
           primary->primary || primary->explicit_specialization || primary->is_constexpr || primary->is_consteval ||
           !primary->owner || primary->owner->kind!=ScopeKind::Namespace ||
           head->count!=list->parameters.size || head->trailing_pack!=head->count || !head->parameters) {
            unknown(t.location,"template declaration outside native basic concrete function proof");return;
        }
        for(uint32_t i=0;i<head->count;++i) {
            const auto* p=head->parameters[i];
            if(!p || p->non_type || p->template_template || p->pack ||
               (head->defaults && head->defaults[i]) || (head->default_values && head->default_values[i])) {
                unknown(t.location,"semantic template head outside native basic concrete substitution");return;
            }
        }
        if(default_probes_.contains(primary)) {
            unknown(t.location,"redeclaration of a declaration-only default probe observer");return;
        }
        auto [it,inserted]=template_patterns_.emplace(primary,constrained);
        if(!inserted)it->second=it->second || constrained;
        else if(!constrained&&d->kind==DeclKind::Simple)fresh_prototype=&t;
    }
    // Called only with the actual selected typed FunctionEntity from a
    // direct call. A demanded, completed same-TU instantiation must have
    // its own typed cloned FunctionBody, distinct from the primary syntax.
    bool direct_static_demand(const FunctionEntity* f,uint32_t loc) {
        if(!function_)return false;
        // Analyzer::function_body records odr-use for inline members in
        // their own demand list; bodies always emitted use root demands.
        // definition_demanded is an instantiation flag, not this ordinary
        // non-template body's actual selected-call evidence.
        const auto* owner=function_->inline_member?function_:nullptr;
        auto [it,inserted]=static_direct_demands_.try_emplace(owner);
        if(inserted)for(const auto* node=owner?owner->demands:graph_.root_demands;node;node=node->next) {
            if(!step(loc))return false;
            if(node->function&&node->call&&static_scalar_members_.contains(node->function))
                it->second.insert(node->function);
        }
        return it->second.contains(f);
    }
    bool demanded_definition(const FunctionEntity* f,uint32_t loc) {
        if(!f)return false;
        if(const auto stored=static_scalar_members_.find(f);stored!=static_scalar_members_.end()) {
            if(summaries_||!direct_static_demand(f,loc)||!f->defined||f->unanalyzed_body||
               !f->scope||f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||
               !f->body||!f->body->body||f->body->body!=stored->second.body->body||
               f->body->try_block||f->body->ctor_initializer||f->body->reserved_call)
                return false;
            if(definitions_.emplace(f,stored->second).second)order_.push_back(f);
            return true;
        }
        if(definitions_.contains(f)) {
            if(f->instantiated)++out_.template_instance_reuses;
            return true;
        }
        const auto* primary=f->primary;
        if(!f->instantiated || f->templated || f->member || !primary ||
           !template_patterns_.contains(primary) || f->owner!=primary->owner ||
           f->explicit_specialization || f->explicit_instantiation || f->extern_instantiation ||
           f->is_constexpr || f->is_consteval || PatternOf(f) || !f->definition_demanded ||
           f->instantiation!=FactState::Done || !f->defined || f->unanalyzed_body ||
           !f->scope || f->scope->kind!=ScopeKind::Function || f->scope->entity!=f ||
           !f->body || !f->body->body || f->body->try_block || f->body->ctor_initializer || f->body->reserved_call ||
           !primary->body || !primary->body->body || f->body==primary->body || f->body->body==primary->body->body ||
           !f->type || !f->type->canonical || f->type->canonical->kind!=TypeKind::Function ||
           !concrete_arguments(f,loc) || !constraint_proved(f))return false;
        definitions_.emplace(f,Definition{f->body,f->definition_location});
        order_.push_back(f);
        return true;
    }
    bool automatic(const Entity* entity) {
        if (!entity || !entity->type || !entity->owner) return false;
        if (entity->kind==EntityKind::Parameter) return true;
        if (entity->kind!=EntityKind::Variable ||
            (entity->owner->kind!=ScopeKind::Block && entity->owner->kind!=ScopeKind::Function)) return false;
        const auto& v=static_cast<const VariableEntity&>(*entity);
        return !v.is_static && !v.is_extern && !v.is_thread_local && !v.member &&
               !v.structured_binding && !v.init_capture;
    }
    // Verify the actual interned graph records and canonical identity.
    // This is a check of the semantic producer's type identity, not a
    // comparison of written spellings (aliases, qualifiers or names).
    bool checked_type(const Type* t) {
        if(!t || !t->canonical || !t->unqualified ||
           t->canonical->canonical!=t->canonical || t->canonical->kind!=t->kind ||
           t->unqualified->cv!=0 || t->unqualified->kind!=t->kind ||
           t->canonical->target!=t->target || t->unqualified->target!=t->target)return false;
        ++out_.type_identity_checks;
        return true;
    }
    bool same_type(const Type* a,const Type* b) {
        return checked_type(a) && checked_type(b) && a->canonical==b->canonical;
    }
    static bool bounded_array_type(const Type* t) {
        return t && t->kind==TypeKind::Array && !t->cv && !t->function_cv &&
            !t->owner && !t->runtime_array() && !t->c_variably_modified &&
            t->bound>=1 && t->bound<=64 && t->dependence!=2 &&
            value_scalar(t->element) && !t->element->cv && t->element->dependence!=2 &&
            (byte_type(t->element) ||
             ((t->element->fundamental==FundamentalType::Int ||
               t->element->fundamental==FundamentalType::UnsignedInt) &&
              FundamentalTypeSize(t->element->fundamental,t->element->target)==4));
    }
    bool enum_type(const Type* t) {
        return !summaries_&&t&&t->kind==TypeKind::Enum&&!t->cv&&t->dependence!=2&&
            t->entity&&t->entity->kind==EntityKind::Enum&&
            enum_shapes_.contains(static_cast<const EnumEntity*>(t->entity))&&
            same_type(t,t->entity->type);
    }
    // Declaration-only exact group identity; never a runtime enum.
    bool grouped_declaration_enum_type(const Type* t) {
        return summaries_&&grouped_expected_&&grouped_observation_&&grouped_observation_->enum_declarations==1&&
            t&&t->kind==TypeKind::Enum&&!t->cv&&t->dependence!=2&&t->entity==grouped_expected_->enumeration&&
            same_type(t,grouped_expected_->enumeration->type);
    }
    // Unscoped enumerators are bound in the enclosing namespace. Prove a
    // literal-only definition there without publishing runtime enum facts.
#include "sema/native_strict_bit_algorithms.inc"
    bool inert_int_enum(const EnumDecl& declaration,const Scope* owner) {
        const auto* spec=declaration.enum_specifier;
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||!spec||spec->scoped||
           !spec->has_body||spec->attributes||!plain_name(spec->name)||spec->name->qualified()||
           !spec->enumerators.size||spec->enumerators.size>256)return false;
        const auto* base=spec->underlying;
        if(!base||base->declarator||base->specifiers.size!=1||
           base->specifiers[0].kind!=DeclSpecKind::Keyword||base->specifiers[0].keyword!=TokenKind::KW_INT)return false;
        const auto* name=spec->name->last().identifier;
        if(!name)return false;
        const auto* entry=graph_.names.find(owner,name);
        const auto* tag=entry?entry->tag:nullptr;
        // binding_identity checks both tag->type and en->type via same_type.
        if(!tag||tag->kind!=BindingKind::Type||tag->key!=TokenKind::KW_ENUM||tag->scoped||tag->hidden||
           tag->declared_in!=owner||tag->name!=name||tag->invisible||tag->introduced_by_using||
           !tag->entity||tag->entity->kind!=EntityKind::Enum||!binding_identity(tag))return false;
        const auto* en=static_cast<const EnumEntity*>(tag->entity);
        uint64_t size=0,align=0;
        if(en->definition!=spec||!en->defined||en->scoped||en->scope||!en->fixed||en->negative||
           en->definition_active||en->templ||en->owner!=owner||en->name!=name||
           !en->type||en->type->kind!=TypeKind::Enum||en->type->entity!=en||en->type->cv||
           en->type->dependence==2||en->type->target!=target_model::Target::Linux||
           !int32(en->underlying)||en->underlying->cv||en->underlying->dependence==2||
           en->underlying->target!=en->type->target||!checked_type(en->underlying)||
           !analyzer_.object_layout(en->type,size,align)||size!=4||align!=4)return false;
        // The tag and its enumerators form a contiguous run. Later unrelated
        // namespace declarations may follow the final enumerator.
        const auto* actual=tag->next;
        for(const auto& written:spec->enumerators) {
            uint64_t value=0;
            if(!step(written.location)||!written.name||!literal_int32(written.value,value)||
               (written.value->facts->flags&(kDependentUse|kValueDependentUse|kUserConverted|kUserLiteral))||
               written.value->facts->type->dependence==2||
               !same_type(written.value->facts->type,en->underlying))return false;
            const auto* e=graph_.names.find(owner,written.name);
            const auto* b=e?e->value:nullptr;
            if(!b||b!=actual||b->kind!=BindingKind::Enumerator||b->declaration!=tag||b->hidden||
               b->declared_in!=owner||b->name!=written.name||b->invisible||b->introduced_by_using||
               b->value_dependent||!b->entity||b->entity->kind!=EntityKind::Enumerator||!binding_identity(b))return false;
            const auto* v=static_cast<const EnumeratorEntity*>(b->entity);
            if(v->enumeration!=en||v->owner!=owner||v->name!=written.name||v->argument||
               v->value_dependent||v->extended_value||v->value.bits!=value||
               !same_type(v->type,en->type)||!same_type(v->value.type,en->type))return false;
            actual=actual->next;
        }
        if((actual&&actual->declaration==tag)||!inert_int_enums_.insert(en).second)return false;
        ++out_.enum_declaration_checks;out_.enum_enumerator_checks+=spec->enumerators.size;
        return true;
    }
    void enum_declaration(const EnumDecl& declaration) {
        const auto* spec=declaration.enum_specifier;
        const auto reject=[&](){unknown(declaration.location,"enumeration outside checked named scoped fixed unsigned-byte declaration");};
        // An empty scoped enum still has a fixed underlying representation.
        // Verify its actual type, tag, layout and empty binding list below.
        if((summaries_&&(!grouped_expected_||!grouped_observation_))||!spec||!spec->has_body||!spec->scoped||!spec->underlying||!spec->name||
           spec->name->qualified()||spec->attributes||spec->enumerators.size>256) {reject();return;}
        if(!enum_indexed_) {
            enum_indexed_=true;
            std::vector<const Scope*> work{graph_.global};
            while(!work.empty()) {
                const auto* scope=work.back();work.pop_back();
                if(!scope||!step(declaration.location))return;
                for(const auto* child=scope->children;child;child=child->next_sibling) {
                    if(!step(declaration.location))return;
                    if(child->kind==ScopeKind::Namespace)work.push_back(child);
                    else if(child->kind==ScopeKind::Enum&&child->entity&&child->entity->kind==EntityKind::Enum) {
                        const auto* en=static_cast<const EnumEntity*>(child->entity);
                        if(en->definition&&en->scope==child&&en->owner==scope) {
                            if(!enum_definitions_.emplace(en->definition,en).second) {reject();return;}
                        }
                    }
                }
            }
        }
        const auto it=enum_definitions_.find(spec);
        if(it==enum_definitions_.end()){reject();return;}
        const auto* en=it->second;
        if(summaries_&&(en!=grouped_expected_->enumeration||spec->enumerators.size!=2||
           grouped_observation_->enum_declarations)){reject();return;}
        uint64_t size=0,align=0;
        if(!en->defined||!en->scoped||!en->fixed||en->negative||en->definition_active||en->templ||
           !en->name||en->name!=spec->name->last().identifier||!en->owner||en->owner->kind!=ScopeKind::Namespace||
           !en->scope||en->scope->parent!=en->owner||!en->type||en->type->kind!=TypeKind::Enum||
           en->type->entity!=en||en->type->cv||en->type->dependence==2||
           !checked_type(en->type)||!byte_type(en->underlying)||en->underlying->cv||
           en->underlying->target!=target_model::Target::Linux||!checked_type(en->underlying)||
           !analyzer_.object_layout(en->type,size,align)||size!=1||align!=1) {reject();return;}
        const auto* entry=graph_.names.find(en->owner,en->name);
        const auto* binding=entry?entry->tag:nullptr;
        if(!binding||binding->kind!=BindingKind::Type||binding->entity!=en||binding->name!=en->name||
           binding->declared_in!=en->owner||!binding->scoped||!binding_identity(binding)) {reject();return;}
        std::vector<const EnumeratorEntity*> checked;
        const auto* actual=en->scope->bindings;
        for(uint32_t i=0;i<spec->enumerators.size;++i) {
            const auto& written=spec->enumerators[i];
            if(!step(written.location))return;
            const auto* e=graph_.names.find(en->scope,written.name);
            const auto* b=e?e->value:nullptr;
            if(written.value||!b||b!=actual||b->kind!=BindingKind::Enumerator||b->declaration!=binding||
               b->declared_in!=en->scope||b->name!=written.name||!b->entity||b->entity->kind!=EntityKind::Enumerator||
               !binding_identity(b)) {reject();return;}
            const auto* v=static_cast<const EnumeratorEntity*>(b->entity);
            if(v->enumeration!=en||v->owner!=en->scope||v->name!=written.name||v->argument||
               v->value_dependent||v->extended_value||v->value.bits!=i||
               !same_type(v->type,en->type)||!same_type(v->value.type,en->type)) {reject();return;}
            checked.push_back(v);actual=actual->next;
        }
        if(actual){reject();return;}
        if(summaries_) {
            ++grouped_observation_->enum_declarations;grouped_observation_->enumerators+=checked.size();
            return; // no enum_shapes_, enum_values_, or runtime counters
        }
        if(!enum_shapes_.insert(en).second){reject();return;}
        for(const auto* v:checked)enum_values_.insert(v);
        ++out_.enum_declaration_checks;out_.enum_enumerator_checks+=checked.size();
    }
    bool enum_signature(const FunctionEntity* f,const Type* t) {
        return f&&t&&t->kind==TypeKind::Function&&!t->variadic&&t->param_count==1&&
            enum_type(t->params[0])&&scalar(t->element)&&t->element->fundamental==FundamentalType::Bool&&
            !f->member&&!f->templated&&!f->instantiated&&!f->is_constexpr&&!f->is_consteval;
    }
    bool enumerator_value(const Expr* operand) {
        const auto* e=bare(operand);const auto* entity=named(e);
        if(!entity||entity->kind!=EntityKind::Enumerator||!e||!e->facts||
           !enum_type(e->facts->type)||e->facts->category!=ValueCategory::PRValue)return false;
        const auto* v=static_cast<const EnumeratorEntity*>(entity);
        return enum_values_.contains(v)&&same_type(v->type,e->facts->type)&&
            (e->facts->flags&kFolded)&&e->facts->value==v->value.bits;
    }
    void check_enum_parameter(const FunctionEntity* f,const Type* t,uint32_t loc) {
        for(const auto* b=f->scope?f->scope->bindings:nullptr;b;b=b->next) {
            if(!step(loc))return;
            if(b->kind!=BindingKind::Parameter)continue;
            const auto* e=b->entity;
            if(enum_parameter_||!e||e->kind!=EntityKind::Parameter||!b->name||b->declared_in!=f->scope||
               e->owner!=f->scope||b->name!=e->name||!binding_identity(b)||!same_type(e->type,t->params[0])) {
                unknown(loc,"enum parameter lacks exact by-value source binding");return;
            }
            enum_parameter_=e;
        }
        if(!enum_parameter_)unknown(loc,"enum parameter lacks exact by-value source binding");
        else {out_.enum_parameters.push_back({f,enum_parameter_});++out_.enum_parameter_checks;}
    }
    bool binding_identity(const Binding* b) {
        if(!b || !b->entity)return false;
        // Analyzer::declare_in conservatively marks every block binding
        // dependent, including ordinary nested non-template declarations.
        // That flag alone cannot invalidate a concrete Native type. Only
        // resolve that particular marker for an actual checked function's
        // own lexical block, with a concrete scalar or scalar referent.
        if(b->dependent) {
            const auto* home=b->declared_in;
            const auto* type=b->type;
            // Type::dependence: 0 unknown cache, 1 no, 2 yes. A concrete
            // scalar/referent shape itself proves the unknown cache case.
            constexpr uint8_t known_dependent=2;
            const bool concrete=type && type->dependence!=known_dependent &&
                (runtime_scalar(type,true) || (reference(type) && scalar(type->element) &&
                    type->element->dependence!=known_dependent) || checked_class(type) || bounded_array_type(type));
            if(!function_ || function_->templated || !home || home->kind!=ScopeKind::Block ||
               home!=b->entity->owner || !enclosing_scope(function_->scope,home) || !concrete)return false;
        }
        return same_type(b->type,b->entity->type);
    }
    const std::vector<const DataMember*>* checked_class(const Type* type) const {
        if(!type || type->kind!=TypeKind::Class || (type->cv & ~kConst) || type->transparent_union())return nullptr;
        const auto* cls=ClassOf(type);
        const auto it=class_shapes_.find(cls);
        return it==class_shapes_.end() ? nullptr : &it->second;
    }
    // Separate declaration/layout identity only. This does not add a
    // record to the runtime class_shapes_ map, and never permits storage,
    // field access, class return or member execution.
    bool inert_byte_record(const ClassDecl& decl) {
        if(summaries_)return false;
        const auto& spec=decl.specifier;
        const auto* written=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(!written||written->key!=TokenKind::KW_STRUCT||written->final||!written->name||
           !plain_name(written->name)||written->name->components.size!=1||written->name->global||
           written->has_base_clause||!written->bases.empty()||written->attributes||written->pack||
           written->members.empty()||written->members.size>64)return false;
        const ClassEntity* cls=nullptr;
        std::vector<const DataMember*> fields;
        // A completed earlier declaration is the only source of an
        // embedded width. Never insert a partial shape or publish nested
        // field permissions in the runtime object map.
        std::vector<uint32_t> offsets;
        uint32_t total=0,embedded=0,embedded_bytes=0;
        bool non_scalar_byte=false;
        for(const auto* d:written->members) {
            if(!d||!step(decl.location)||d->kind!=DeclKind::Simple)return false;
            const auto& members=static_cast<const SimpleDecl&>(*d);
            if(members.attributes||members.decomposition||members.declarators.size!=1)return false;
            const auto& entry=members.declarators[0];
            const auto* binding=entry.declared;
            const auto* field=binding?binding->entity:nullptr;
            const auto* scope=field?field->owner:nullptr;
            if(!field||field->kind!=EntityKind::Variable||!field->name||!scope||scope->kind!=ScopeKind::Class||
               !scope->entity||scope->entity->kind!=EntityKind::Class||binding->declared_in!=scope||
               binding->name!=field->name||!binding_identity(binding)||entry.initializer||!field->type||field->type->cv||
               field->type->target!=target_model::Target::Linux)return false;
            const bool byte=byte_type(field->type)||enum_type(field->type);
            const bool boolean=scalar(field->type)&&field->type->fundamental==FundamentalType::Bool&&
                FundamentalTypeSize(field->type->fundamental,field->type->target)==1;
            const auto* owner=static_cast<const ClassEntity*>(scope->entity);
            uint32_t width=1;
            if(!byte&&!boolean) {
                if(!checked_type(field->type)||field->type->kind!=TypeKind::Class)return false;
                const auto* child=ClassOf(field->type);
                const auto known=inert_byte_records_.find(child);
                if(!child||child==owner||child->owner!=owner->owner||known==inert_byte_records_.end()||
                   !child->type||field->type->canonical!=child->type->canonical||
                   child->layout!=FactState::Done||!known->second)return false;
                width=known->second;
                ++embedded;
                embedded_bytes+=width;
            }
            if(width>4096-total)return false;
            offsets.push_back(total);
            total+=width;
            non_scalar_byte|=byte||embedded!=0;
            const auto* variable=static_cast<const VariableEntity*>(field);
            const auto* member=variable->data_member;
            const auto* lookup=graph_.names.find(scope,field->name);
            if((cls&&cls!=owner)||!lookup||lookup->value!=binding||!variable->member||variable->is_static||
               variable->is_mutable||variable->member_initializer||variable->alignment_request||
               !member||member->variable!=field||member->ordinal!=fields.size()||
               member->access!=Access::Public||member->bit_field||member->packed||member->overlapping)return false;
            cls=owner;fields.push_back(member);
        }
        // All-scalar records retain their existing runtime proof route.
        if(!non_scalar_byte||!cls||!cls->name||cls->name!=written->name->last().identifier||
           cls->key!=TokenKind::KW_STRUCT||!cls->owner||cls->owner->kind!=ScopeKind::Namespace||
           !cls->scope||cls->scope->entity!=cls||cls->member_count!=fields.size()||
           !cls->type||!checked_type(cls->type)||ClassOf(cls->type)!=cls||
           cls->anonymous||!cls->complete||cls->templ||cls->not_aggregate||cls->user_declared_constructor||
           cls->members_initialized||cls->dynamic||cls->polymorphic||cls->bases||cls->base_count||
           cls->has_conversion_functions||cls->dependent_bases||cls->inherits_constructors||
           cls->packed||cls->may_alias||cls->pack||cls->alignment_request||
           (cls->destructor&&(!cls->destructor->trivial||cls->destructor->deleted)))return false;
        const auto* name=graph_.names.find(cls->owner,cls->name);
        const auto* class_binding=name?name->tag:nullptr;
        if(!class_binding||class_binding->kind!=BindingKind::Type||class_binding->entity!=cls||
           class_binding->name!=cls->name||class_binding->declared_in!=cls->owner||
           !binding_identity(class_binding))return false;
        uint64_t size=0,alignment=0;
        if(!analyzer_.object_layout(cls->type,size,alignment)||cls->layout!=FactState::Done||
           size!=total||alignment!=1||cls->contains_volatile||cls->contains_volatile_or_union)return false;
        const auto* member=cls->members;
        for(std::size_t i=0;i<fields.size();++i) {
            if(member!=fields[i]||member->offset!=8*offsets[i])return false;
            member=member->next;
        }
        if(member||cls->last_member!=fields.back()||!inert_byte_records_.emplace(cls,total).second)return false;
        ++out_.inert_record_declaration_checks;out_.inert_record_field_checks+=fields.size();out_.inert_record_bytes+=size;
        out_.inert_record_embedded_fields+=embedded;out_.inert_record_embedded_bytes+=embedded_bytes;
        return true;
    }
    void class_declaration(const ClassDecl& decl) {
        const auto& spec=decl.specifier;
        const auto* written=spec.kind==DeclSpecKind::Class ? spec.class_specifier : nullptr;
        auto reject=[&] {unknown(decl.location,"class declaration outside checked fixed scalar-field object scope");};
        if(!written || !written->name || !plain_name(written->name) ||
           written->name->components.size!=1 || written->name->global ||
           written->has_base_clause ||
           written->attributes || written->pack || written->members.empty()) {
            reject();return;
        }
        // ClassSpecifier itself has no direct declared binding. The actual
        // typed field bindings, owner scope and DataMember identity recover
        // the one complete class without a second name lookup.
        const bool is_union=written->key==TokenKind::KW_UNION;
        const bool independent_candidate=summaries_&&grouped_observation_&&!is_union&&
            written->key==TokenKind::KW_STRUCT&&!written->final&&written->members.size==4;
        bool wide_record=false,grouped_record=false,independent_record=false;
        const ClassEntity* cls=nullptr;
        std::vector<const DataMember*> fields;
        for(const auto* d:written->members) {
            if(!d || !step(decl.location))return;
            if(d->kind==DeclKind::Access)continue;
            if(d->kind!=DeclKind::Simple) {reject();return;}
            const auto& members=static_cast<const SimpleDecl&>(*d);
            if(members.attributes || members.decomposition || members.declarators.empty()) {reject();return;}
            for(const auto& entry:members.declarators) {
                if(!step(d->location))return;
                const auto* binding=entry.declared;
                const auto* field=binding ? binding->entity : nullptr;
                const auto* scope=field ? field->owner : nullptr;
                const bool group_field=summaries_&&grouped_expected_&&grouped_observation_&&field&&scope&&
                    scope->entity==grouped_expected_->record&&fields.size()<2&&
                    field==(fields.empty()?grouped_expected_->kind:grouped_expected_->index)&&
                    (fields.empty()?grouped_declaration_enum_type(field->type):wide_unsigned(field->type));
                const bool independent_field=independent_candidate&&members.declarators.size==1&&
                    fields.size()<4&&field&&field->type&&!field->type->cv&&wide_unsigned(field->type);
                if(fields.size()>=1024 || !field || field->kind!=EntityKind::Variable ||
                   !scope || scope->kind!=ScopeKind::Class || !scope->entity ||
                   scope->entity->kind!=EntityKind::Class || binding->declared_in!=scope ||
                   !binding_identity(binding) || (!scalar(field->type)&&!group_field&&!independent_field&&!(!summaries_&&(enum_type(field->type)||wide_unsigned(field->type)))) || field->type->cv ||
                   entry.initializer) {reject();return;}
                const auto* owner=static_cast<const ClassEntity*>(scope->entity);
                const auto* variable=static_cast<const VariableEntity*>(field);
                const auto* member=variable->data_member;
                if((cls && cls!=owner) || !variable->member || variable->is_static ||
                   variable->is_mutable || variable->member_initializer || variable->alignment_request ||
                   !member || member->variable!=field || member->ordinal!=fields.size() ||
                   member->access!=Access::Public || member->bit_field || member->packed || member->overlapping) {
                    reject();return;
                }
                if(!scalar(field->type))wide_record=true;
                grouped_record|=group_field;independent_record|=independent_field;
                cls=owner;fields.push_back(member);
            }
        }
        if(!cls || fields.empty() || cls->member_count!=fields.size() ||
           !cls->type || !checked_type(cls->type) || ClassOf(cls->type)!=cls ||
           cls->name!=written->name->last().identifier ||
           (cls->key==TokenKind::KW_UNION)!=is_union || cls->anonymous || !cls->complete || cls->templ ||
           cls->not_aggregate || cls->user_declared_constructor || cls->members_initialized ||
           cls->dynamic || cls->polymorphic || cls->bases || cls->base_count ||
           cls->has_conversion_functions || cls->dependent_bases || cls->inherits_constructors ||
           cls->packed || cls->may_alias || cls->pack || cls->alignment_request ||
           (cls->destructor && (!cls->destructor->trivial || cls->destructor->deleted))) {
            reject();return;
        }
        const auto* member=cls->members;
        for(auto* field:fields) {
            if(member!=field) {reject();return;}
            member=member->next;
        }
        if(member || cls->last_member!=fields.back()) {reject();return;}
        if(class_shapes_.count(cls))return;
        const bool pair_value=!summaries_&&wide_record&&fields.size()==2&&
            wide_unsigned(fields[0]->variable->type)&&
            (wide_unsigned(fields[1]->variable->type)||
             (scalar(fields[1]->variable->type)&&fields[1]->variable->type->fundamental==FundamentalType::Bool));
        if(wide_record) {
            const bool pair=fields.size()==2&&(enum_type(fields[0]->variable->type)||
                (grouped_record&&grouped_declaration_enum_type(fields[0]->variable->type)))&&wide_unsigned(fields[1]->variable->type);
            if(grouped_record&&(cls!=grouped_expected_->record||!pair||
               fields[0]->variable!=grouped_expected_->kind||fields[1]->variable!=grouped_expected_->index||
               grouped_observation_->record_declarations)){reject();return;}
            if(grouped_record||independent_record||pair_value) {
                const auto* name=cls->owner&&cls->name?graph_.names.find(cls->owner,cls->name):nullptr;
                const auto* b=name?name->tag:nullptr;
                if(!b||b->kind!=BindingKind::Type||b->entity!=cls||b->name!=cls->name||
                   b->declared_in!=cls->owner||!binding_identity(b)){reject();return;}
            }
            bool four=fields.size()==4;
            if(four)for(auto* field:fields)four=four&&wide_unsigned(field->variable->type);
            if(independent_record&&(!four||grouped_record)){reject();return;}
            if(is_union||written->key!=TokenKind::KW_STRUCT||!cls->owner||cls->owner->kind!=ScopeKind::Namespace||(!pair&&!four&&!pair_value)) {reject();return;}
        }
        // Ask the existing analyzer once for the actual lazy layout, only
        // after the complete shape is eligible. The same data survives into
        // lowering; prove byte bounds and nonoverlap, not guessed ABI.
        uint64_t size=0,alignment=0,end=0;
        if(!analyzer_.object_layout(cls->type,size,alignment) || cls->layout!=FactState::Done ||
           !size || !alignment || cls->contains_volatile || (!is_union && cls->contains_volatile_or_union)) {
            reject();return;
        }
        for(auto* field:fields) {
            const auto* type=field->variable->type;
            const uint64_t width=wide_record&&(enum_type(type)||(grouped_record&&grouped_declaration_enum_type(type)))?1:FundamentalTypeSize(type->fundamental,type->target);
            const uint64_t offset=field->offset/8;
            // One exact equal-typed, full-width physical scalar memory
            // region, not overlapping independent initialized field facts.
            if(!width || field->offset%8 || offset>size || width>size-offset ||
               (is_union ? (offset!=0 || width!=size || width!=alignment ||
                    !same_type(type,fields.front()->variable->type)) : offset<end)) {
                reject();return;
            }
            end=offset+width;
        }
        if(wide_record) {
            if(alignment!=8||size!=8*fields.size()) {reject();return;}
            for(std::size_t i=0;i<fields.size();++i)if(fields[i]->offset!=64*i) {reject();return;}
            if(grouped_record) {
                ++grouped_observation_->record_declarations;grouped_observation_->record_fields+=fields.size();
                grouped_observation_->record_bytes+=size;
                return; // no runtime class map or counters
            }
            if(independent_record) {
                if(!grouped_independent_records_.insert(cls).second){reject();return;}
                ++grouped_observation_->independent_records;grouped_observation_->independent_fields+=fields.size();
                grouped_observation_->independent_bytes+=size;
                return; // exact declaration layout only; no old runtime maps/counters
            }
            if(pair_value) {
                if(!NativeStrictTemplateAudit::trivial_record(analyzer_,cls->type)||
                   !pair_records_.insert(cls).second) {reject();return;}
                ++out_.object_layout_checks;
                return;
            }
            wide_record_classes_.insert(cls);++out_.wide_record_layout_checks;
            out_.wide_record_enum_fields+=fields.size()==2?1:0;
            out_.wide_record_u64_fields+=fields.size()==2?1:4;
        }
        class_shapes_.emplace(cls,std::move(fields));
        ++out_.object_layout_checks;
        if(is_union)++out_.union_layout_checks;
    }
    // A named, still incomplete namespace record has a semantic identity
    // but this proof neither requests layout nor admits object/pointer values.
    // Only exact direct tag lookup, never a spelling or trusted header.
#include "sema/native_strict_static_services.inc"
#include "sema/native_strict_multibyte.inc"
#include "sema/native_strict_stream_position.inc"
#include "sema/native_strict_code_units.inc"
#include "sema/native_strict_view_forms.inc"
#include "sema/native_strict_view_realization.inc"
#include "sema/native_strict_view_writer.inc"
#include "sema/native_strict_view_emitter.inc"
#include "sema/native_strict_decimal_formatter.inc"
#include "sema/native_strict_decimal_digits.inc"
#include "sema/native_strict_decimal_expansion.inc"
#include "sema/native_strict_decimal_rounding.inc"
#include "sema/native_strict_decimal_binary.inc"
#include "sema/native_strict_float_predicates.inc"
#include "sema/native_strict_stream_forward.inc"
#include "sema/native_strict_string_plan.inc"
#include "sema/native_strict_string_members.inc"
#include "sema/native_strict_string_fields.inc"
#include "sema/native_strict_string_owner.inc"
#include "sema/native_strict_wide_string.inc"
#include "sema/native_strict_string_graph.inc"
#include "sema/native_strict_decimal_client.inc"
#include "sema/native_strict_string_access.inc"
#include "sema/native_strict_string_operators.inc"
#include "sema/native_strict_string_parse.inc"
#include "sema/native_strict_dormant_search.inc"
#include "sema/native_strict_exception_handle.inc"
#include "sema/native_strict_shared_count.inc"
#include "sema/native_strict_dormant_shared.inc"
#include "sema/native_strict_dormant_table.inc"
#include "sema/native_strict_dormant_text.inc"
#include "sema/native_strict_dormant_predicates.inc"
#include "sema/native_strict_inline_owner.inc"
#include "sema/native_strict_dormant_throw.inc"
#include "sema/native_strict_unused_noreturn.inc"
#include "sema/native_strict_ordering.inc"
#include "sema/native_strict_enum_bitwise.inc"
#include "sema/native_strict_namespace_constant.inc"
#include "sema/native_strict_borrowed_range.inc"
#include "sema/native_strict_common_range.inc"
#include "sema/native_strict_algorithm_dispatch.inc"
#include "sema/native_strict_text_fold.inc"
#include "sema/native_strict_facade_scalar.inc"
#include "sema/native_strict_callable_dispatch.inc"
#include "sema/native_strict_pair_source.inc"
#include "sema/native_strict_mask.inc"
#include "sema/native_strict_integral_source.inc"
#include "sema/native_strict_value_selector.inc"
#include "sema/native_strict_byte_source.inc"
    bool static_scalar_class(const ClassDecl& decl) {
        const auto& spec=decl.specifier;
        const auto* written=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(summaries_||!written||written->key!=TokenKind::KW_STRUCT||!plain_name(written->name)||
           written->name->qualified()||written->final||written->has_base_clause||
           !written->bases.empty()||written->attributes||written->pack||written->members.empty()||
           written->members.size>64)return false;
        const ClassEntity* cls=nullptr;
        std::vector<std::pair<const FunctionEntity*,Definition>> methods;
        for(const auto* d:written->members) {
            if(!d||!step(decl.location))return false;
            if(d->kind==DeclKind::Access) {
                if(static_cast<const AccessDecl&>(*d).access!=TokenKind::KW_PUBLIC)return false;
                continue;
            }
            if(d->kind!=DeclKind::Function)return false;
            const auto& m=static_cast<const FunctionDecl&>(*d);
            const auto* b=m.declared;
            const auto* f=function(b);
            const auto* owner=f?f->owner:nullptr;
            const auto* sig=f&&f->type?f->type->canonical:nullptr;
            if(!f||!owner||owner->kind!=ScopeKind::Class||!owner->entity||owner->entity->kind!=EntityKind::Class||
               !b||b->declared_in!=owner||b->access!=Access::Public||!binding_identity(b)||
               !f->name||b->name!=f->name||!f->member||!f->is_static||f->has_implicit_object()||
               f->explicit_object||f->is_virtual||f->constructor||f->destructor||f->implicit||
               f->templated||f->instantiated||f->deleted||f->is_consteval||!f->defined||
               f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
               !f->inline_member||m.attributes||!m.body.body||m.body.try_block||
               m.body.ctor_initializer||m.body.reserved_call||!explicit_abi_supported(f)||
               !sig||sig->kind!=TypeKind::Function||sig->variadic||sig->function_cv||
               !scalar(sig->element,true)||!checked_type(sig->element)||sig->param_count>8)return false;
            for(uint32_t i=0;i<sig->param_count;++i) {
                if(!step(d->location)||!scalar(sig->params[i])||!checked_type(sig->params[i])||
                   (f->default_arguments&&f->default_arguments[i]))return false;
            }
            const auto* actual=static_cast<const ClassEntity*>(owner->entity);
            if(cls&&actual!=cls)return false;
            cls=actual;
            const auto* entry=graph_.names.find(owner,f->name);
            // This first scope deliberately excludes overload sets and
            // any inherited/using member. One exact actual binding.
            if(!entry||!entry->functions||entry->functions->next||!entry->functions->binding||
               entry->functions->binding->entity!=f||entry->functions->binding->declared_in!=owner||
               !binding_identity(entry->functions->binding))return false;
            methods.push_back({f,{&m.body,d->location}});
        }
        if(methods.empty()||!cls||!cls->name||cls->name!=written->name->last().identifier||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||!cls->scope||cls->scope->entity!=cls||
           cls->key!=TokenKind::KW_STRUCT||!cls->complete||!cls->empty||cls->anonymous||cls->templ||
           cls->members||cls->member_count||cls->bases||cls->base_count||cls->dynamic||cls->polymorphic||
           cls->user_declared_constructor||cls->members_initialized||cls->has_conversion_functions||
           cls->dependent_bases||cls->inherits_constructors||cls->alignment_request||cls->pack||cls->packed||
           cls->may_alias||!cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||
           cls->type->cv||cls->type->dependence==2||!checked_type(cls->type))return false;
        const auto* entry=graph_.names.find(cls->owner,cls->name);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||tag->kind!=BindingKind::Type||tag->entity!=cls||tag->declared_in!=cls->owner||
           tag->name!=cls->name||!binding_identity(tag)||static_scalar_classes_.contains(cls))return false;
        for(const auto& m:methods)if(static_scalar_members_.contains(m.first))return false;
        static_scalar_classes_.insert(cls);
        for(const auto& m:methods)static_scalar_members_.emplace(m.first,m.second);
        ++out_.static_member_class_checks;out_.static_member_declaration_checks+=methods.size();
        return true; // No object layout or class_shapes_ admission.
    }
#include "sema/native_strict_class_completion.inc"
#include "sema/native_strict_cursor.inc"
#include "sema/native_strict_vec.inc"
    bool inert_opaque_identity(const ClassEntity* cls,const Scope* owner) {
        if(summaries_||!cls||!owner||owner->kind!=ScopeKind::Namespace||cls->owner!=owner||
           !cls->name||cls->anonymous||cls->complete||cls->scope||cls->templ||
           (cls->key!=TokenKind::KW_STRUCT&&cls->key!=TokenKind::KW_CLASS)||
           cls->layout!=FactState::NotStarted||cls->members||cls->member_count||
           cls->bases||cls->base_count||cls->dynamic||cls->polymorphic||cls->alignment_request||
           cls->pack||cls->packed||cls->may_alias||!cls->type||cls->type->kind!=TypeKind::Class||
           cls->type->cv||cls->type->dependence==2||cls->type->transparent_union()||
           cls->type->target!=target_model::Target::Linux||cls->type->entity!=cls||!checked_type(cls->type))
            return false;
        const auto* entry=graph_.names.find(owner,cls->name);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||tag->kind!=BindingKind::Type||tag->entity!=cls||tag->name!=cls->name||
           tag->declared_in!=owner||tag->dependent||tag->invisible||tag->introduced_by_using||
           !binding_identity(tag))return false;
        inert_opaque_classes_.insert(cls);
        return true;
    }
    bool inert_opaque_alias(const Binding* b) {
        const auto* owner=b->declared_in;
        const auto* t=b->type;
        if(!owner||b->entity->owner!=owner||!b->name||b->dependent||b->introduced_by_using||
           !t||t->kind!=TypeKind::Class||t->cv||!t->entity||t->entity->kind!=EntityKind::Class)
            return false;
        const auto* alias=graph_.names.find(owner,b->name);
        // A repeated alias may retain an earlier binding but must keep the
        // exact same actual typedef entity and canonical class type.
        if(!alias||!alias->type||alias->type->kind!=BindingKind::TypeAlias||
           alias->type->entity!=b->entity||alias->type->declared_in!=owner||
           !same_type(alias->type->type,t))return false;
        const auto* cls=static_cast<const ClassEntity*>(t->entity);
        if(!inert_opaque_identity(cls,owner)||!same_type(t,cls->type))return false;
        ++out_.sdk_inert_opaque_alias_checks;
        return true;
    }
    bool inert_opaque_forward(const ClassDecl& d,const Scope* scope) {
        const auto& spec=d.specifier;
        if(!scope||scope->kind!=ScopeKind::Namespace||spec.kind!=DeclSpecKind::Elaborated||
           (spec.keyword!=TokenKind::KW_CLASS&&spec.keyword!=TokenKind::KW_STRUCT)||
           !plain_name(spec.name)||spec.name->qualified()||spec.name->typename_keyword)return false;
        const auto* entry=graph_.names.find(scope,spec.name->last().identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||!tag->entity||tag->entity->kind!=EntityKind::Class)return false;
        if(!inert_opaque_identity(static_cast<const ClassEntity*>(tag->entity),scope))return false;
        ++out_.sdk_inert_opaque_forward_checks;
        return true;
    }
    bool alias_type(const Type* t) {
        if(scalar(t,true))return true;
        return t && t->kind==TypeKind::LValueReference && t->cv==0 &&
               scalar(t->element) && (t->element->cv&kConst) && checked_type(t->element);
    }
    bool inert_namespace_alias(const Binding* binding) {
        // A concrete primitive namespace typedef itself creates no
        // storage, object lifetime, ABI operation, or runtime read. The
        // minimal SDK needs the genuine integer/type role declarations
        // even when a given program uses only its previously checked
        // int/unsigned int/bool operations. This applies by actual semantic
        // identity, not by a name, #line, or trusted-header spelling.
        const auto* type=binding->type;
        if(!binding->declared_in || binding->declared_in->kind!=ScopeKind::Namespace ||
           binding->entity->owner!=binding->declared_in || !type || type->cv ||
           type->kind!=TypeKind::Fundamental || type->dependence==2 ||
           type->target!=target_model::Target::Linux)return false;
        switch(type->fundamental) {
        case FundamentalType::SignedChar:case FundamentalType::UnsignedChar:
        case FundamentalType::ShortInt:case FundamentalType::UnsignedShortInt:
        case FundamentalType::LongInt:case FundamentalType::UnsignedLongInt:
        case FundamentalType::LongLongInt:case FundamentalType::UnsignedLongLongInt:
        case FundamentalType::LongDouble:case FundamentalType::NullptrT:
            return true;
        default:return false;
        }
    }
    bool type_only_concrete_declaration(const Binding* binding,bool allow_mixed_storage) {
        return inert_boolean_value_alias(binding)||type_only_same_concrete_alias(binding)||
            type_only_unary_concrete_alias(binding)||type_only_reference_or_concrete_alias(binding)||
            type_only_pointer_delegate_concrete_alias(binding)||type_only_remove_pointer_concrete_alias(binding)||
            type_only_trivial_copy_concrete_alias(binding)||type_only_expected_alternative_concrete_alias(binding)||
            (allow_mixed_storage&&type_only_mixed_union_alias(binding))||type_only_cv_concrete_alias(binding);
    }
    bool type_alias(const Binding* binding,uint32_t loc) {
        // The actual alias/typedef binding must point to the same interned
        // type as its entity. No newly admitted runtime operand, reference,
        // storage, or function signature follows from an inert alias.
        if(!binding || binding->kind!=BindingKind::TypeAlias || binding->aligned_alias ||
           !binding->entity || binding->entity->kind!=EntityKind::Typedef ||
           !binding_identity(binding)) {
            unknown(loc,"type alias outside the checked native scalar type identity");return false;
        }
        if(!summaries_&&pair_record(binding->type)&&binding->declared_in&&
           binding->declared_in->kind==ScopeKind::Namespace&&binding->declared_in==binding->entity->owner&&
           !binding->hidden&&!binding->invisible&&!binding->introduced_by_using) {
            ++out_.sdk_inert_type_alias_checks;
            return true;
        }
        if(bounded_array_type(binding->type)) {
            if(!checked_type(binding->type->element)) {
                unknown(loc,"bounded array alias lacks exact scalar element identity");return false;
            }
            ++out_.array_alias_checks;
        } else if(!alias_type(binding->type)) {
            if((!summaries_||grouped_observation_)&&type_only_concrete_declaration(binding,!summaries_)) {
                if(summaries_)++grouped_observation_->inert_aliases;
            }
            else if(unexpected_enrolled_alias(binding)){}
            else if(inert_namespace_alias(binding))++out_.sdk_inert_type_alias_checks;
            else if(!inert_opaque_alias(binding)) {
                unknown(loc,"type alias outside the checked native scalar type identity");return false;
            }
        }
        ++out_.lookup_identity_checks;
        return true;
    }
    // A later inline namespace also leaves an implicit using-directive
    // in its enclosing scope. It cannot change point-of-definition
    // lookup. Use the same declaration ordinals as NameLookup::limit.
    // No limit means no exemption. Local directives, visible entries,
    // incomplete records and exhausted work remain conservative failures.
    bool nominations_after(const NamespaceList* list,uint32_t limit) {
        if(!list)return true;
        if(!limit||limit>graph_.bindings)return false;
        for(const auto* n=list;n;n=n->next)
            if(!step(UINT32_MAX)||!n->scope||n->scope->kind!=ScopeKind::Namespace||
               n->ordinal<=limit||n->ordinal>graph_.bindings)return false;
        return true;
    }
    bool isolated_at(const Scope* scope,uint32_t limit) {
        return scope&&(!scope->directives||(scope->kind==ScopeKind::Namespace&&
            nominations_after(scope->directives,limit)));
    }
    static bool plain_name(const Name* n) {
        if(!n || n->components.empty() || n->dependent_qualifier)return false;
        for(const auto& part:n->components)
            if(part.kind!=NameComponentKind::Identifier || part.has_arguments || part.template_keyword)return false;
        return true;
    }
    void namespace_alias(const NamespaceAliasDecl& d) {
        // Native semantic analysis has already resolved this declaration
        // or failed. No runtime storage is admitted here; actual selected
        // entity IDs are checked at every subsequent use.
        if(!plain_name(d.target))unknown(d.location,"namespace alias outside the checked named lookup scope");
    }
#include "sema/native_strict_enum_import.inc"
#include "sema/native_strict_parser_atoms.inc"
#include "sema/native_strict_parser_match.inc"
#include "sema/native_strict_parser_calls.inc"
#include "sema/native_strict_parser_groups.inc"
#include "sema/native_strict_parser_vendor.inc"
#include "sema/native_strict_parser_owner.inc"
#include "sema/native_strict_parser_forward.inc"
    void using_declaration(const UsingDecl& d) {
        for(const auto* part=&d;part;part=part->following) {
            if(!step(part->location))return;
            if(part->pack || part->expanded_pack || part->using_enum || part->if_exists ||
               !plain_name(part->target) || !part->target->qualified()) {
                unknown(part->location,"using declaration outside the checked named lookup scope");return;
            }
        }
    }
    Origin origin(const Expr* e) {
        if(!e || !e->facts)return Origin::unknown;
        const auto* c=e->facts->conversion;
        if(c && c->form==ConversionForm::Reference && c->temporary)return Origin::temporary;
        if(const auto* owner=member_owner(e))return automatic(owner) ? Origin::automatic : Origin::unknown;
        if(const auto* owner=array_owner(e))return automatic(owner) ? Origin::automatic : Origin::unknown;
        const auto* entity=named(e);
        if(!entity || !entity->type)return Origin::unknown;
        if(reference(entity->type)) {
            auto it=locals_.find(entity);
            return it==locals_.end() ? Origin::unknown : it->second.origin;
        }
        if(automatic(entity))return Origin::automatic;
        if(entity->kind==EntityKind::Variable)return Origin::stable;
        return Origin::unknown;
    }
    static bool enclosing_scope(const Scope* owner,const Scope* view) {
        for(unsigned depth=0;view && depth<256;++depth,view=view->parent)
            if(view==owner)return true;
        return false;
    }
    void remember(const Entity* e,Local state,uint32_t loc) {
        if(scopes_.empty() || !locals_.emplace(e,state).second) {
            unknown(loc,"local declaration has no distinct active lexical scope");return;
        }
        scopes_.back().push_back(e);
    }
    void leave() {
        // The written scope ends in reverse declaration order. Only actual
        // admitted loans release their specific owner state; never release
        // an unrelated or merely similarly named reference.
        auto& entities=scopes_.back();
        for(auto it=entities.rbegin();it!=entities.rend();++it) {
            const auto* e=*it;
            auto local=locals_.find(e);
            if(local!=locals_.end() && local->second.admitted && local->second.owner) {
                auto loan=owner_loans_.find(local->second.owner);
                if(loan!=owner_loans_.end()) {
                    if(local->second.exclusive_loan && loan->second.exclusive==e)loan->second.exclusive=nullptr;
                    else if(!local->second.exclusive_loan && loan->second.shared) --loan->second.shared;
                    else {unknown(UINT32_MAX,"lexical loan state has no matching active owner");}
                    ++out_.lexical_loan_ends;
                    if(!loan->second.shared && !loan->second.exclusive)owner_loans_.erase(loan);
                } else unknown(UINT32_MAX,"lexical loan ended without an active owner");
            }
            active_unions_.erase(e);
            locals_.erase(e);
        }
        scopes_.pop_back();
    }
    bool owner_conflict(const Entity* e,uint32_t location,bool write) {
        const auto it=owner_loans_.find(e);
        if(it==owner_loans_.end())return false;
        if(it->second.exclusive) {
            finding(location,"CX2001","owner access conflicts with a live exclusive borrow",false);
            return true;
        }
        if(write && it->second.shared) {
            finding(location,"CX2008","mutation while a borrow is live",false);
            return true;
        }
        return false;
    }
    bool mutable_bool_signature(const FunctionEntity* f,const Type* type) {
        // One initialized exclusive bool referent, no second reference,
        // pointer or cross-unit summary. This is the actual direct
        // source qualifier state transition, not a generic loan ABI.
        return !summaries_&&f&&type&&type->kind==TypeKind::Function&&!type->variadic&&
            type->param_count==1&&mutable_bool_reference(type->params[0])&&
            scalar(type->element)&&type->element->fundamental==FundamentalType::Bool&&
            !f->member&&!f->templated&&!f->instantiated&&!f->is_constexpr&&!f->is_consteval&&
            checked_type(type->params[0])&&checked_type(type->params[0]->element);
    }
    void check_mutable_bool_parameter(const FunctionEntity* f,const Type* type,uint32_t loc) {
        for(const auto* b=f->scope?f->scope->bindings:nullptr;b;b=b->next) {
            if(!step(loc))return;
            if(b->kind!=BindingKind::Parameter)continue;
            const auto* e=b->entity;
            if(mutable_bool_parameter_||!e||e->kind!=EntityKind::Parameter||!b->name||
               b->declared_in!=f->scope||e->owner!=f->scope||b->name!=e->name||
               !binding_identity(b)||!same_type(e->type,type->params[0])) {
                unknown(loc,"mutable bool parameter has no unique actual typed referent");return;
            }
            mutable_bool_parameter_=e;
        }
        if(!mutable_bool_parameter_) {unknown(loc,"mutable bool parameter binding missing");return;}
        out_.mutable_bool_parameters.push_back({f,0});++out_.mutable_bool_parameter_checks;
    }
    bool check_mutable_bool_argument(const Expr* arg,const FunctionEntity* callee,const Type* formal) {
        const auto* e=bare(arg);const auto* entity=named(e);
        if(!arg||!step(arg->location)||!e||e!=arg||!e->facts||!entity||
           entity->kind!=EntityKind::Variable||!automatic(entity)||!entity->type||
           !mutable_bool_reference(formal)||!same_type(entity->type,formal->element)||
           e->facts->category!=ValueCategory::LValue||!same_type(e->facts->type,entity->type)||
           (e->facts->flags&(kBitField|kOperatorCall))||!loops_.empty())return false;
        const auto local=locals_.find(entity);const auto loan=owner_loans_.find(entity);
        if(local==locals_.end()||!local->second.admitted||!local->second.borrow_owner_ready||
           (loan!=owner_loans_.end()&&(loan->second.shared||loan->second.exclusive)))return false;
        const auto* c=e->facts->conversion;
        if(!c||c->form!=ConversionForm::Reference||c->rank!=ConversionRank::Exact||
           c->rvalue_reference||c->temporary||c->function_lvalue||c->implicit_object||c->constructor||
           c->argument||c->after||c->ambiguous||c->qualification||c->initializer_list||c->array_list||
           c->first!=LvalueTransform::None||c->second!=ValueConversion::None||
           !same_type(c->target,formal)||!same_type(c->result,formal->element))return false;
        out_.mutable_bool_calls.push_back({function_,callee,static_cast<const VariableEntity*>(entity)});
        ++out_.mutable_bool_argument_checks;++out_.lookup_identity_checks;++out_.expressions;
        return true;
    }
    bool readonly_four_byte_array(const Type* t) {
        return t&&t->kind==TypeKind::Array&&!t->cv&&!t->function_cv&&!t->owner&&
            !t->runtime_array()&&!t->c_variably_modified&&t->bound==4&&t->dependence!=2&&
            byte_type(t->element)&&t->element->cv==kConst&&t->element->dependence!=2&&
            checked_type(t)&&checked_type(t->element);
    }
    bool readonly_array_signature(const FunctionEntity* f,const Type* t) {
        return !summaries_&&f&&t&&t->kind==TypeKind::Function&&!t->variadic&&t->param_count==2&&
            t->params[0]&&t->params[0]->kind==TypeKind::LValueReference&&!t->params[0]->cv&&
            readonly_four_byte_array(t->params[0]->element)&&checked_type(t->params[0])&&
            uint32(t->params[1])&&uint32(t->element)&&!f->member&&!f->templated&&!f->instantiated&&
            !f->is_constexpr&&!f->is_consteval;
    }
    void check_array_view_parameter(const FunctionEntity* f,const Type* t,uint32_t loc) {
        uint32_t index=0;
        for(const auto* b=f->scope?f->scope->bindings:nullptr;b;b=b->next) {
            if(!step(loc))return;
            if(b->kind!=BindingKind::Parameter)continue;
            const auto* e=b->entity;
            if(index>=2||!e||e->kind!=EntityKind::Parameter||!b->name||b->declared_in!=f->scope||
               e->owner!=f->scope||b->name!=e->name||!binding_identity(b)||!same_type(e->type,t->params[index])) {
                unknown(loc,"readonly byte view lacks exact ordered parameter binding");return;
            }
            if(index==0)array_view_parameter_=e;
            ++index;
        }
        uint64_t bytes=0,align=0;
        if(index!=2||!array_view_parameter_||!analyzer_.object_layout(t->params[0]->element,bytes,align)||bytes!=4||align!=1) {
            unknown(loc,"readonly byte view lacks exact four-byte referent layout");return;
        }
        out_.array_view_parameters.push_back({f,0});++out_.array_view_parameter_checks;
    }
    bool check_array_view_argument(const Expr* arg,const FunctionEntity* callee,const Type* formal) {
        const auto* e=bare(arg);const auto* entity=named(e);
        if(!arg||!step(arg->location)||!e||e!=arg||!e->facts||!entity||entity->kind!=EntityKind::Variable||
           !automatic(entity)||!bounded_array_type(entity->type)||entity->type->bound!=4||!byte_type(entity->type->element)||
           !readonly_four_byte_array(formal->element)||entity->type->element->unqualified!=formal->element->element->unqualified||
           e->facts->category!=ValueCategory::LValue||!same_type(e->facts->type,entity->type)||
           (e->facts->flags&(kBitField|kOperatorCall))||!loops_.empty())return false;
        const auto local=locals_.find(entity);const auto loan=owner_loans_.find(entity);
        if(local==locals_.end()||!local->second.admitted||!local->second.borrow_owner_ready||
           (loan!=owner_loans_.end()&&(loan->second.shared||loan->second.exclusive)))return false;
        const auto* c=e->facts->conversion;
        if(!c||c->form!=ConversionForm::Reference||c->rank!=ConversionRank::Exact||c->rvalue_reference||
           c->temporary||c->function_lvalue||c->implicit_object||c->constructor||c->argument||c->after||c->ambiguous||
           c->initializer_list||c->array_list||c->first!=LvalueTransform::None||c->second!=ValueConversion::None||
           c->c_array_extension!=CArrayPointerExtension::None||!same_type(c->target,formal)||!same_type(c->result,formal->element))return false;
        out_.array_view_calls.push_back({function_,callee,static_cast<const VariableEntity*>(entity)});
        ++out_.array_view_argument_checks;++out_.lookup_identity_checks;++out_.expressions;
        return true;
    }
    const Type* checked_array_view_read(const Expr* root) {
        if(!array_view_parameter_||!root||root->kind!=ExprKind::Subscript||!root->facts||
           (root->facts->flags&(kOperatorCall|kCommuted)))return nullptr;
        const auto& sub=static_cast<const SubscriptExpr&>(*root);
        const auto* base=bare(sub.base);
        if(!base||named(base)!=array_view_parameter_)return nullptr;
        const auto* array=array_view_parameter_->type->element;
        const auto* actual=root->facts->type;
        const auto* c=base->facts?base->facts->conversion:nullptr;
        if(sub.extended_subscript||sub.multi_arguments.size||!sub.index||!loops_.empty()||!base->facts||
           base->facts->category!=ValueCategory::LValue||!same_type(base->facts->type,array)||
           !same_type(actual,array->element)||root->facts->category!=ValueCategory::LValue||
           !c||c->form!=ConversionForm::Standard||c->constructor||c->argument||c->after||c->temporary||
           c->first!=LvalueTransform::ArrayToPointer||c->second!=ValueConversion::None||c->qualification||
           c->c_array_extension!=CArrayPointerExtension::None||!c->target||!c->result||c->target->kind!=TypeKind::Pointer||c->result->kind!=TypeKind::Pointer||
           !same_type(c->target->element,array->element)||!same_type(c->result->element,array->element))return nullptr;
        int64_t index=0;
        if(!literal_number(sub.index,index)) {finding(root->location,"CX3003","readonly byte view index lacks a proved constant bound",true);return nullptr;}
        if(index<0||index>=4) {finding(root->location,"CX3001","constant readonly byte view index is outside checked extent",false);return nullptr;}
        if(!root->facts->conversion||root->facts->conversion->first!=LvalueTransform::LvalueToRvalue)return nullptr;
        const auto before=out_.findings.size();expr(sub.index);
        if(exhausted_||out_.findings.size()!=before)return nullptr;
        out_.array_view_reads.push_back({function_,static_cast<uint32_t>(index)});++out_.array_view_read_checks;return actual;
    }
    bool readonly_reference(const Type* t) {
        return summaries_ && t && t->kind==TypeKind::LValueReference && !t->cv &&
            scalar(t->element) && t->element->cv==kConst &&
            t->dependence!=2 && t->element->dependence!=2 &&
            checked_type(t) && checked_type(t->element);
    }
    void check_borrow_parameters(const FunctionEntity* f,const Type* type,uint32_t loc) {
        // Match actual parameter bindings in the same order used by Native
        // lowering; no guessed parameter names or signature spelling.
        uint32_t index=0;
        for(const auto* b=f->scope?f->scope->bindings:nullptr;b;b=b->next) {
            if(!step(loc))return;
            if(b->kind!=BindingKind::Parameter)continue;
            if(index>=type->param_count) {
                unknown(loc,"borrow summary has unmatched actual parameter binding");return;
            }
            const auto* formal=type->params[index];
            if(readonly_reference(formal)) {
                const auto* e=b->entity;
                if(!e || e->kind!=EntityKind::Parameter || !b->name ||
                   b->declared_in!=f->scope || e->owner!=f->scope || b->name!=e->name ||
                   !binding_identity(b) || !same_type(e->type,formal) ||
                   !borrow_parameters_.emplace(e,index).second) {
                    unknown(loc,"borrow summary lacks exact checked readonly parameter identity");return;
                }
                ++out_.borrow_parameter_checks;
            }
            ++index;
        }
        if(index!=type->param_count)unknown(loc,"borrow summary has incomplete actual parameter bindings");
    }
    bool check_borrow_argument(const Expr* arg,const Type* formal) {
        if(!arg || !step(arg->location))return false;
        const auto* e=bare(arg);
        if(!e || !e->facts || !arg->facts || e->facts!=arg->facts ||
           e->kind!=ExprKind::Id || e->facts->category!=ValueCategory::LValue ||
           (e->facts->flags&(kBitField|kOperatorCall)))return false;
        const auto* entity=named(e);
        if(!entity || !entity->type || !readonly_reference(formal))return false;
        const auto* c=e->facts->conversion;
        if(!c || c->form!=ConversionForm::Reference || c->rank!=ConversionRank::Exact ||
           c->rvalue_reference || c->temporary || c->function_lvalue || c->implicit_object ||
           c->constructor || c->argument || c->after || c->ambiguous || c->qualification ||
           c->initializer_list || c->array_list || c->first!=LvalueTransform::None ||
           c->second!=ValueConversion::None || !same_type(c->target,formal) ||
           !same_type(c->result,formal->element) || !same_type(e->facts->type,formal->element))return false;
        if(borrow_parameters_.contains(entity)) {
            if(!readonly_reference(entity->type) || !same_type(entity->type,formal))return false;
            ++out_.borrow_forward_checks;
        } else {
            const auto it=locals_.find(entity);
            if(entity->kind!=EntityKind::Variable || !automatic(entity) || it==locals_.end() ||
               !it->second.admitted || !it->second.borrow_owner_ready ||
               !scalar(entity->type) || entity->type->cv!=kConst ||
               !same_type(entity->type,formal->element))return false;
        }
        // This is a direct lvalue loan, not a scalar read. Its initialized
        // storage and physical nonescape are separate LowIR obligations.
        ++out_.borrow_argument_checks;
        ++out_.lookup_identity_checks;
        ++out_.expressions;
        return true;
    }
    bool verified_external(const FunctionEntity* f) {
        if(!summaries_ || !f || f->defined || !explicit_abi_supported(f))return false;
        auto found=external_matches_.find(f);
        if(found!=external_matches_.end()){++out_.external_summary_reuses;return found->second;}
        ++out_.external_summary_checks;
        const bool matched=summaries_->match_external(*f,graph_);
        external_matches_.emplace(f,matched);
        return matched;
    }
    bool checked_tls_access(const Expr* expression,const Entity* entity,bool write) {
        const auto it=tls_.find(entity);
        if(it==tls_.end()||!expression||!expression->facts||!function_||function_->is_constexpr||function_->is_consteval)
            return false;
        const auto& facts=*expression->facts;
        if(facts.category!=ValueCategory::LValue||!same_type(entity->type,facts.type))return false;
        if(write) {
            if(facts.conversion||facts.type->cv)return false;
            ++out_.checked_tls[it->second].writes;
        } else {
            if(!facts.conversion||facts.conversion->form!=ConversionForm::Standard||
               facts.conversion->first!=LvalueTransform::LvalueToRvalue)return false;
            ++out_.checked_tls[it->second].reads;
        }
        ++out_.lookup_identity_checks;
        return true;
    }
    void tls_declaration(const Binding* binding,const Initializer* init,uint32_t loc) {
        const auto* v=static_cast<const VariableEntity*>(binding->entity);
        const auto* value=initializer(init);
        int64_t number=0;
        // Only namespace-private exact four-byte integral storage and an
        // independently typed literal initializer; no dynamic initializer,
        // block lifetime, external/inline TLS, or same-program imported TLS.
        if(summaries_||tls_.size()>=16||!v->defined||!v->internal_linkage||!v->is_static||v->is_extern||
           v->is_inline||v->member||v->templ||v->constructor||v->throwing_initializer||v->alignment_request||
           !v->owner||v->owner->kind!=ScopeKind::Namespace||v->owner->parent||
           !v->type||v->type->cv||(!int32(v->type)&&!uint32(v->type))||!binding_identity(binding)||
           !value||!literal_number(value,number)||!converted_to(value,v->type)||
           !same_type(v->type,arithmetic_operand_type(value))||graph_.asm_label(v)) {
            unknown(loc,"thread-local object lacks checked private constant scalar TLS coverage");return;
        }
        if(!tls_.emplace(v,out_.checked_tls.size()).second) {
            unknown(loc,"duplicate private TLS definition identity");return;
        }
        out_.checked_tls.push_back({v,static_cast<uint32_t>(number),uint32(v->type),0,0});
        ++out_.constant_value_checks;
    }
    bool readable(const Entity* e) {
        if(!e || !e->type)return false;
        if(e->kind==EntityKind::Parameter)return function_ && enclosing_scope(function_->scope,e->owner) &&
            (runtime_scalar(e->type) || borrow_parameters_.contains(e) || e==mutable_bool_parameter_ || e==enum_parameter_);
        auto it=locals_.find(e);
        if(it==locals_.end() || !it->second.admitted)return false;
        if(!reference(e->type))return true;
        const auto* owner=it->second.owner;
        auto own=locals_.find(owner);
        const auto loans=owner_loans_.find(owner);
        return owner && own!=locals_.end() && own->second.admitted &&
            scalar(owner->type) && loans!=owner_loans_.end() &&
            (it->second.exclusive_loan ? loans->second.exclusive==e :
             loans->second.shared!=0 && !loans->second.exclusive);
    }
    const Type* writable_type(const Entity* e) {
        if(!readable(e))return nullptr;
        if(scalar(e->type) && !e->type->cv)return e->type;
        if(e==mutable_bool_parameter_&&mutable_bool_reference(e->type))return e->type->element;
        const auto it=locals_.find(e);
        if(it!=locals_.end() && it->second.exclusive_loan && reference(e->type) &&
           scalar(e->type->element) && !e->type->element->cv)return e->type->element;
        return nullptr;
    }
    bool writeable(const Entity* e) {return writable_type(e)!=nullptr;}

    const VariableEntity* member_owner(const Expr* e) const {
        const auto* root=bare(e);
        if(!root || root->kind!=ExprKind::Member || !root->facts || !root->facts->entity ||
           root->facts->entity->kind!=EntityKind::Variable)return nullptr;
        const auto& member=static_cast<const MemberExpr&>(*root);
        const auto* base=bare(member.base);
        const auto* object=named(base);
        if(member.op!=TokenKind::OP_DOT || !base || !base->facts || !object ||
           object->kind!=EntityKind::Variable || !object->type || !base->facts->type ||
           base->facts->category!=ValueCategory::LValue || base->facts->conversion ||
           base->facts->type->canonical!=object->type->canonical)return nullptr;
        const auto* owner=static_cast<const VariableEntity*>(object);
        const auto* shape=checked_class(owner->type);
        const auto local=locals_.find(owner);
        const auto* field=static_cast<const VariableEntity*>(root->facts->entity);
        const auto* record=field->data_member;
        if(!shape || local==locals_.end() || !local->second.admitted ||
           !record || record->variable!=field || record->ordinal>=shape->size() ||
           (*shape)[record->ordinal]!=record || field->owner!=ClassOf(owner->type)->scope)return nullptr;
        return owner;
    }
    const VariableEntity* array_owner(const Expr* e) const {
        const auto* root=bare(e);
        if(!root || root->kind!=ExprKind::Subscript || !root->facts ||
           (root->facts->flags&(kOperatorCall|kCommuted)))return nullptr;
        const auto& sub=static_cast<const SubscriptExpr&>(*root);
        const auto* base=bare(sub.base);const auto* entity=named(base);
        if(sub.extended_subscript || sub.multi_arguments.size || !base || !base->facts || !sub.index ||
           !entity || entity->kind!=EntityKind::Variable || !bounded_array_type(entity->type) ||
           !base->facts->type || base->facts->category!=ValueCategory::LValue ||
           base->facts->type->canonical!=entity->type->canonical)return nullptr;
        const auto local=locals_.find(entity);
        const auto* c=base->facts->conversion;
        if(local==locals_.end()||!local->second.admitted || !c ||
           c->form!=ConversionForm::Standard || c->constructor || c->temporary ||
           c->first!=LvalueTransform::ArrayToPointer || c->second!=ValueConversion::None ||
           c->qualification || !c->target || !c->result ||
           c->target->kind!=TypeKind::Pointer || c->result->kind!=TypeKind::Pointer ||
           !c->target->element || !c->result->element ||
           c->target->element->canonical!=entity->type->element->canonical ||
           c->result->element->canonical!=entity->type->element->canonical)return nullptr;
        return static_cast<const VariableEntity*>(entity);
    }
    const Type* checked_subscript(const Expr* e,bool write) {
        const auto* root=bare(e);const auto* owner=array_owner(root);
        if(!owner)return nullptr;
        if(!loops_.empty()) {
            unknown(root->location,"array access outside checked fixed local scalar storage");return nullptr;
        }
        const auto& sub=static_cast<const SubscriptExpr&>(*root);
        const auto* actual=root->facts->type;
        if(root->facts->category!=ValueCategory::LValue || !actual ||
           !same_type(actual,owner->type->element) || (write && (actual->cv||root->facts->conversion)))return nullptr;
        int64_t index=0;
        if(!literal_number(sub.index,index)) {
            finding(root->location,"CX3003","array index lacks a proved constant bound",true);return nullptr;
        }
        if(index<0 || static_cast<uint64_t>(index)>=owner->type->bound) {
            finding(root->location,"CX3001","constant array index is outside checked extent",false);return nullptr;
        }
        const auto before=out_.findings.size();
        expr(sub.index);
        if(exhausted_||out_.findings.size()!=before)return nullptr;
        ++out_.array_bounds_checks;
        if(write) {
            ++out_.array_write_checks;
            if(byte_type(actual))++out_.byte_write_checks;
        } else {
            ++out_.array_read_checks;
            if(byte_type(actual))++out_.byte_read_checks;
        }
        return actual;
    }
    bool wide_record_member(const Expr* e) const {
        const auto* owner=member_owner(e);
        return (owner&&wide_record_classes_.contains(ClassOf(owner->type)))||mixed_union_field(e).owner||unexpected_enrolled_leaf(e)<2;
    }
    bool wide_record_input(const Expr* e,const Type* type) {
        const auto* v=bare(e);
        if(!v||!v->facts||!value_identity(v->facts->type,type)||v->facts->category!=ValueCategory::PRValue)return false;
        if(enum_type(type))return enumerator_value(v);
        if(!wide_unsigned(type)||v->kind!=ExprKind::Literal||v->facts->entity)return false;
        const auto& literal=static_cast<const LiteralExpr&>(*v);
        return !literal.floating&&!literal.imaginary&&!literal.bit_int&&!literal.has_string_value;
    }
    const Type* checked_member(const Expr* e,bool write) {
        const auto* root=bare(e);
        const auto mixed=mixed_union_field(root);
        if(mixed.owner)return checked_mixed_union_member(root,write,mixed);
        const auto* owner=member_owner(root);
        if(!owner)return nullptr;
        const auto* field=root->facts->entity;
        const auto* actual=root->facts->type;
        const bool wide_record=wide_record_classes_.contains(ClassOf(owner->type));
        if((!scalar(actual)&&!(wide_record&&(enum_type(actual)||wide_unsigned(actual)))) || !value_identity(actual,field->type) ||
           root->facts->category!=ValueCategory::LValue ||
           actual->cv!=static_cast<uint8_t>(field->type->cv|owner->type->cv) ||
           (write && (actual->cv&kConst)) || (write && root->facts->conversion))return nullptr;
        if(wide_record) {
            if(!loops_.empty()||(!write&&!wide_record_read_operands_.contains(root))) {
                unknown(root->location,"wide record member access outside checked direct comparison or write");return nullptr;
            }
            if(write)++out_.wide_record_writes;else ++out_.wide_record_reads;
        }
        if(ClassOf(owner->type)->key==TokenKind::KW_UNION) {
            auto state=active_unions_.find(owner);
            if(!loops_.empty() || state==active_unions_.end()) {
                unknown(root->location,"union member access outside checked local alternative lifetime");return nullptr;
            }
            if(!write) {
                const auto* selected=static_cast<const VariableEntity*>(field)->data_member;
                if(!state->second) {
                    unknown(root->location,"union member active lifetime is not proved on all checked paths");return nullptr;
                }
                if(state->second!=selected) {
                    finding(root->location,"CXN1004","read of an inactive union alternative",false);return nullptr;
                }
                ++out_.union_read_checks;
            }
        }
        ++out_.member_access_checks;
        return actual;
    }
    // The initial arithmetic proof admits only builtin signed 32-bit
    // integer literal addition. Values are Native typed facts, not source
    // spellings. Check in unsigned wide arithmetic before anything can
    // perform a potentially overflowing signed addition.
    static bool int32(const Type* t) {
        return scalar(t) && t->fundamental==FundamentalType::Int &&
               FundamentalTypeSize(t->fundamental,t->target)==4;
    }
    static bool literal_int32(const Expr* operand,uint64_t& value) {
        if(!operand || !operand->facts || !int32(operand->facts->type))return false;
        const auto* e=bare(operand);
        if(!e || e->kind!=ExprKind::Literal || !e->facts || !int32(e->facts->type) ||
           e->facts->entity || e->facts->category!=ValueCategory::PRValue)return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        if(l.floating || l.imaginary || l.bit_int || l.has_string_value)return false;
        for(const auto* facts:{operand->facts,e->facts}) {
            const auto* c=facts->conversion;
            if(c && (c->form!=ConversionForm::Standard || c->constructor ||
                     c->first!=LvalueTransform::None || c->second!=ValueConversion::None ||
                     !int32(c->target)))return false;
        }
        value=e->facts->value;
        return value<=2147483647u;
    }
    static bool proven_addition(const BinaryExpr& x) {
        if(x.op!=TokenKind::OP_PLUS || !x.facts || !int32(x.facts->type))return false;
        uint64_t left=0,right=0;
        return literal_int32(x.left,left) && literal_int32(x.right,right) &&
               left<=2147483647u-right;
    }
    bool value_identity(const Type* a,const Type* b) {
        if(enum_type(a)&&enum_type(b))return same_type(a,b);
        return value_scalar(a,true) && value_scalar(b,true) && checked_type(a) && checked_type(b) &&
               a->unqualified->canonical==b->unqualified->canonical;
    }
    bool converted_to(const Expr* e,const Type* destination) {
        if(!e || !e->facts)return false;
        const auto* c=e->facts->conversion;
        // Read the already selected sequence's result; its actual safety
        // is validated once when the operand itself is visited.
        return c ? value_identity(c->target,destination) && value_identity(c->result,destination)
                 : value_identity(e->facts->type,destination);
    }
    static bool uint32(const Type* t) {
        return scalar(t) && t->fundamental==FundamentalType::UnsignedInt &&
               FundamentalTypeSize(t->fundamental,t->target)==4;
    }
    static const Type* arithmetic_operand_type(const Expr* e) {
        if(!e || !e->facts)return nullptr;
        const auto* c=e->facts->conversion;
        return c && c->form==ConversionForm::Standard ? c->result:e->facts->type;
    }
    static bool literal_number(const Expr* operand,int64_t& value) {
        const auto* e=bare(operand);
        if(!e || !e->facts || e->facts->entity || e->facts->category!=ValueCategory::PRValue)return false;
        const auto* effective=arithmetic_operand_type(e);
        if(int32(e->facts->type) && int32(effective)) {
            uint64_t v=0;
            if(literal_int32(e,v)){value=static_cast<int64_t>(v);return true;}
            if(e->kind==ExprKind::Unary) {
                const auto& u=static_cast<const UnaryExpr&>(*e);
                if((u.op==TokenKind::OP_MINUS || u.op==TokenKind::OP_PLUS) &&
                   literal_int32(u.operand,v)) {
                    value=u.op==TokenKind::OP_MINUS?-static_cast<int64_t>(v):static_cast<int64_t>(v);
                    return true;
                }
            }
        }
        if(uint32(e->facts->type) && uint32(effective) && e->kind==ExprKind::Literal) {
            const auto& l=static_cast<const LiteralExpr&>(*e);
            const auto* c=e->facts->conversion;
            if(l.floating || l.imaginary || l.bit_int || l.has_string_value ||
               (c && (c->form!=ConversionForm::Standard || c->constructor ||
                      c->first!=LvalueTransform::None || c->second!=ValueConversion::None)) ||
               e->facts->value>UINT32_MAX)return false;
            value=static_cast<int64_t>(e->facts->value);return true;
        }
        return false;
    }
    bool arithmetic_candidate(const Expr* expression) {
        const auto loc=expression->location;
        if(!loops_.empty()) {
            unknown(loc,"new arithmetic range proof outside Native loop scope");return false;
        }
        if(function_ && function_->is_constexpr) {
            // A constexpr-only witness can omit its runtime body. Until
            // emitted-vs-omitted arithmetic proof is explicit, do not
            // infer a safe arbitrary runtime body from the known result.
            unknown(loc,"unproved arithmetic in a runtime-capable constexpr body");return false;
        }
        if(!arithmetic_in_function_) {
            out_.arithmetic_functions.push_back(function_);arithmetic_in_function_=true;
        }
        out_.integer_candidates.push_back({function_,expression});
        return true;
    }
    static bool positive_signed_wide_literal(const Expr* operand) {
        const auto* e=bare(operand);
        if(!e||e->kind!=ExprKind::Literal||!e->facts||e->facts->entity||e->facts->category!=ValueCategory::PRValue||
           !wide_signed(e->facts->type)||!wide_signed(arithmetic_operand_type(e))||e->facts->value>uint64_t(INT64_MAX))return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        const auto* c=e->facts->conversion;
        return !l.floating&&!l.imaginary&&!l.bit_int&&!l.has_string_value&&
            (!c||(c->form==ConversionForm::Standard&&!c->constructor&&!c->argument&&!c->after&&!c->qualification&&
                  !c->ambiguous&&c->first==LvalueTransform::None&&c->second==ValueConversion::None));
    }
    static bool signed_wide_literal(const Expr* operand) {
        const auto* e=bare(operand);
        if(positive_signed_wide_literal(e))return true;
        return e&&e->kind==ExprKind::Unary&&e->facts&&wide_signed(e->facts->type)&&
            static_cast<const UnaryExpr&>(*e).op==TokenKind::OP_MINUS&&positive_signed_wide_literal(static_cast<const UnaryExpr&>(*e).operand);
    }
    bool checked_wide_narrowing(const CastExpr& cast) {
        // Only an actual explicit, direct LP64 unsigned scalar parameter
        // converted to the exact unsigned int type. The actual CFG proof
        // separately has to establish the upper bound for this origin on
        // every path; a syntactic cast or a written guard isn't proof.
        const auto* operand=bare(cast.operand);const auto* entity=named(operand);
        const bool signed_narrow=cast.facts&&int32(cast.facts->type)&&entity&&wide_signed(entity->type)&&
            function_&&function_->type&&function_->type->canonical->param_count==1&&int32(function_->type->canonical->element);
        if(summaries_||!function_||function_->is_constexpr||function_->is_consteval||function_->instantiated||
           cast.cast!=TokenKind::KW_STATIC_CAST||!cast.facts||(!uint32(cast.facts->type)&&!signed_narrow)||
           cast.facts->category!=ValueCategory::PRValue||cast.facts->entity||
           (cast.facts->flags&(kReferenceCast|kBaseCast|kDerivedCast|kRuntimeCheck|kRuntimeTypeEvaluation|kOperatorCall))||
           !operand||operand!=cast.operand||!operand->facts||!entity||entity->kind!=EntityKind::Parameter||
           entity->owner!=function_->scope||!readable(entity)||(!wide_unsigned(entity->type)&&!signed_narrow)||
           !same_type(entity->type,operand->facts->type)||operand->facts->category!=ValueCategory::LValue||
           (operand->facts->flags&(kBitField|kOperatorCall)))return false;
        const auto* c=operand->facts->conversion;
        if(!c||c->form!=ConversionForm::Standard||c->first!=LvalueTransform::LvalueToRvalue||
           c->second!=ValueConversion::IntegralConversion||c->rank!=ConversionRank::Conversion||
           c->constructor||c->argument||c->after||c->qualification||c->ambiguous||c->temporary||
           c->rvalue_reference||c->function_lvalue||c->implicit_object||c->initializer_list||c->array_list||
           c->c_array_extension!=CArrayPointerExtension::None||!value_identity(c->target,cast.facts->type)||
           !value_identity(c->result,cast.facts->type)||!step(operand->location))return false;
        if(!arithmetic_candidate(&cast))return false;
        ++out_.expressions;++out_.lookup_identity_checks;++out_.conversion_checks;
        if(signed_narrow)++out_.wide_signed_narrowings;else ++out_.wide_narrowings;
        return true;
    }
    bool builtin_integer_unary(const UnaryExpr& u) {
        if(u.op!=TokenKind::OP_MINUS && u.op!=TokenKind::OP_COMPL)return false;
        const auto* result=u.facts?u.facts->type:nullptr;
        const auto* operand=arithmetic_operand_type(u.operand);
        if(!((int32(result)&&int32(operand)) || (uint32(result)&&uint32(operand))))return false;
        int64_t number=0;
        if(literal_number(u.operand,number)) {
            if(u.op==TokenKind::OP_MINUS && int32(result) && number==INT32_MIN) {
                finding(u.location,"CX3009","constant signed arithmetic overflows the promoted type",false);
                return false;
            }
            // Native lowering may already fold a genuinely proved literal.
            return true;
        }
        return arithmetic_candidate(&u);
    }
    bool builtin_integer_binary(const BinaryExpr& x) {
        if(!constant_binary(x.op) || !x.facts)return false;
        const auto* result=x.facts->type;
        const auto* left=arithmetic_operand_type(x.left);
        const auto* right=arithmetic_operand_type(x.right);
        const bool sign=int32(result);
        const bool shift=x.op==TokenKind::OP_LSHIFT || x.op==TokenKind::OP_RSHIFT;
        if(!((sign&&int32(left)) || (uint32(result)&&uint32(left))) ||
           !(shift ? (int32(right)||uint32(right)) : (sign?int32(right):uint32(right))))return false;
        int64_t a=0,b=0;
        const bool known_left=literal_number(x.left,a),known_right=literal_number(x.right,b);
        if((x.op==TokenKind::OP_DIV || x.op==TokenKind::OP_MOD) && known_right) {
            if(b==0 || (sign && known_left && a==INT32_MIN && b==-1)) {
                finding(x.location,"CX3004",b==0?"constant integer divisor is zero":
                    "signed minimum divided by minus one is not representable",false);return false;
            }
        }
        if(shift && known_right && (b<0 || b>=32)) {
            finding(x.location,"CX3006","invalid shift count",false);return false;
        }
        if(sign && known_left && known_right &&
           (x.op==TokenKind::OP_PLUS || x.op==TokenKind::OP_MINUS || x.op==TokenKind::OP_STAR)) {
            // Products of two actual signed 32-bit values fit within int64_t;
            // evaluate the proof without performing the unsafe target operation.
            const int64_t n=x.op==TokenKind::OP_PLUS?a+b:x.op==TokenKind::OP_MINUS?a-b:a*b;
            if(n<INT32_MIN || n>INT32_MAX) {
                finding(x.location,"CX3009","constant signed arithmetic overflows the promoted type",false);return false;
            }
        }
        if(known_left && known_right) {
            // Known fixed-width literal operations that cannot produce UB
            // may be folded by the actual Native producer. Preserve the
            // source proof rather than requiring a vanished runtime op.
            if(!shift || x.op==TokenKind::OP_RSHIFT || !sign ||
               (a>=0 && a*(int64_t{1}<<b)<=INT32_MAX))return true;
        }
        // Source typing is necessary, not sufficient. The selected actual
        // function must independently pass the physical CFG integer proof.
        return arithmetic_candidate(&x);
    }
    static bool representable_literal(const Expr* operand,const Type* source,const Type* target) {
        const auto* e=bare(operand);
        if(!e || e->kind!=ExprKind::Literal || !e->facts || !e->facts->type || e->facts->entity ||
           e->facts->category!=ValueCategory::PRValue ||
           e->facts->type->unqualified!=source->unqualified)return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        if(l.floating || l.imaginary || l.bit_int || l.has_string_value)return false;
        const auto value=e->facts->value;
        // Both operations are the actual target's 32-bit integer types.
        // A negative expression is not an integer literal in this proof.
        if(int32(source) && uint32(target))return value<=2147483647u;
        if(uint32(source) && int32(target))return value<=2147483647u;
        if((int32(source)||uint32(source)) && byte_type(target))return value<=255;
        return false;
    }
    bool check_conversion(const Expr* e) {
        const auto& facts=*e->facts;
        const auto* c=facts.conversion;
        if(!c)return true;
        ++out_.conversion_checks;
        const auto* source=facts.type;
        const auto* target=c->target;
        // This stage proves only real standard scalar value sequences.
        // Reference bindings are separately proved by local() as before.
        if(c->form!=ConversionForm::Standard || c->constructor || c->argument || c->after ||
           c->ambiguous || c->qualification || c->temporary || c->rvalue_reference ||
           c->function_lvalue || c->implicit_object || c->initializer_list || c->array_list ||
           c->c_array_extension!=CArrayPointerExtension::None || (!value_scalar(source)&&!enum_type(source)) ||
           (!value_scalar(target)&&!enum_type(target)) || (!value_scalar(c->result)&&!enum_type(c->result)) || !value_identity(target,c->result) ||
           c->first!=(facts.category==ValueCategory::PRValue ? LvalueTransform::None : LvalueTransform::LvalueToRvalue))return false;
        if(enum_type(source)||enum_type(target))
            return c->second==ValueConversion::None&&c->rank==ConversionRank::Exact&&value_identity(source,target);
        const auto from=source->fundamental,to=target->fundamental;
        switch(c->second) {
        case ValueConversion::None:
            return c->rank==ConversionRank::Exact && value_identity(source,target);
        case ValueConversion::IntegralPromotion:
            return c->rank==ConversionRank::Promotion && (from==FundamentalType::Bool || byte_type(source)) &&
                int32(target);
        case ValueConversion::Boolean:
            return c->rank==ConversionRank::Conversion && (from==FundamentalType::Int || from==FundamentalType::UnsignedInt) && to==FundamentalType::Bool;
        case ValueConversion::IntegralConversion:
            return c->rank==ConversionRank::Conversion &&
                   ((from==FundamentalType::Bool && to==FundamentalType::UnsignedInt) ||
                    representable_literal(e,source,target));
        default:return false;
        }
    }
    bool scalar_constant(const Type* type,uint64_t bits) {
        IntegralKind kind{};
        return scalar(type) && checked_type(type) && IntegralKindOf(type,kind) &&
               ConvertIntegral(bits,kind)==bits;
    }
    const ConstantCallProof* witnessed_call(const Expr* e,const FunctionEntity* f) {
        const auto* proof=graph_.constant_call_proof(e);
        if(!proof || !proof->stable || proof->function!=f ||
           !scalar_constant(proof->type,proof->bits) || !value_identity(proof->type,e->facts->type))return nullptr;
        return proof;
    }
    void register_immediate(const FunctionDecl& declaration,const FunctionEntity* f) {
        // Native lowering never emits consteval bodies as runtime functions.
        // Register only a concrete same-TU source definition and scalar
        // signature. The actual successful interpreter result at each
        // selected invocation, not this declaration, is the proof.
        if(!f || !f->is_consteval || f->member || f->templated || f->instantiated ||
           f->explicit_specialization || !f->defined || f->unanalyzed_body || !f->scope || f->scope->entity!=f ||
           !f->body || !f->body->body || f->body->body!=declaration.body.body || f->body->ctor_initializer ||
           f->body->try_block || f->body->reserved_call || f->default_arguments || !binding_identity(declaration.declared) ||
           !f->type || !f->type->canonical || f->type->canonical->kind!=TypeKind::Function) {
            unknown(declaration.location,"immediate declaration outside native concrete scalar definition scope");return;
        }
        const auto* signature=f->type->canonical;
        bool valid=!signature->variadic && scalar(signature->element) && checked_type(signature->element);
        for(uint32_t i=0;i<signature->param_count;++i)
            valid=scalar(signature->params[i]) && checked_type(signature->params[i]) && valid;
        if(!valid) {unknown(declaration.location,"immediate definition has a non-scalar or unproved signature");return;}
        immediate_definitions_.emplace(f,Definition{f->body,declaration.location});
    }
    bool immediate_call(const Expr* e,const CallExpr& call,const FunctionEntity* callee) {
        if(!(e->facts->flags&kDirectCall) || !(e->facts->flags&kImmediateValue) ||
           !bare(call.callee) || bare(call.callee)->kind!=ExprKind::Id ||
           !immediate_definitions_.contains(callee))return false;
        const auto* value=e->facts->immediate;
        const auto* signature=callee->type->canonical;
        if(!value || value->kind!=ValueKind::Integer || value->high!=0 ||
           !scalar_constant(value->type,value->bits) || !value_identity(value->type,signature->element) ||
           !value_identity(value->type,e->facts->type) || call.arguments.size!=signature->param_count)return false;
        const auto* proof=witnessed_call(e,callee);
        if(!proof || !value_identity(proof->type,value->type) || proof->bits!=value->bits)return false;
        for(uint32_t i=0;i<call.arguments.size;++i) {
            const auto* arg=bare(call.arguments[i]);
            if(!arg || !arg->facts || !scalar(arg->facts->type) ||
               !converted_to(call.arguments[i],signature->params[i]) || !check_conversion(arg))return false;
        }
        // This is a materialized, actually evaluated immediate result.
        // Its arguments and body were evaluated by Native, not emitted as
        // arbitrary runtime code by this proof; no runtime call edge.
        ++out_.constant_value_checks;++out_.constant_call_checks;
        ++out_.selected_call_checks;++out_.lookup_identity_checks;
        return true;
    }
    static bool constant_binary(TokenKind op) {
        switch(op) {
        case TokenKind::OP_PLUS:case TokenKind::OP_MINUS:case TokenKind::OP_STAR:
        case TokenKind::OP_DIV:case TokenKind::OP_MOD:case TokenKind::OP_AMP:
        case TokenKind::OP_BOR:case TokenKind::OP_XOR:case TokenKind::OP_LSHIFT:
        case TokenKind::OP_RSHIFT:return true;
        default:return false;
        }
    }
    bool comparison(TokenKind op) {
        switch(op) {
        case TokenKind::OP_EQ:case TokenKind::OP_NE:case TokenKind::OP_LT:case TokenKind::OP_GT:
        case TokenKind::OP_LE:case TokenKind::OP_GE:case TokenKind::OP_LAND:case TokenKind::OP_LOR:
        case TokenKind::OP_COMMA:return true;
        default:return false;
        }
    }
    void expr(const Expr* root,bool assignment_statement=false,const Constant* constant_initializer=nullptr) {
        if(!root) return;
        std::vector<const Expr*> pending{root};
        while(!pending.empty()) {
            auto* e=pending.back();pending.pop_back();
            if(!e) {unknown(root->location,"missing typed operand");continue;}
            if(!step(e->location))return;
            ++out_.expressions;
            // These operations require runtime semantics not witnessed by the
            // current closed scalar/fixed-field source and physical proof.
            if(e->kind==ExprKind::Throw) {
                unknown(e->location,"exception transfer lacks checked Native unwind and cleanup coverage");continue;
            }
            if((e->kind==ExprKind::TypeTrait &&
                static_cast<const TypeTraitExpr&>(*e).keyword==TokenKind::KW_TYPEID) ||
               (e->kind==ExprKind::Cast && static_cast<const CastExpr&>(*e).cast==TokenKind::KW_DYNAMIC_CAST)) {
                unknown(e->location,"RTTI operation lacks checked Native dynamic type and lifetime coverage");continue;
            }
            // The exact enrolled immutable projection is a scalar value
            // consumption of the local owner, not a generic reference/call.
            if(unexpected_enrolled_leaf(e)<2) {
                if(!unexpected_enrolled_read(e))
                    unknown(e->location,"unexpected local projection lacks exact live scalar value identity");
                continue;
            }
            const auto* base=bare(e);
            const bool byte_operand=e->facts && byte_type(e->facts->type) && base &&
                (base->kind==ExprKind::Subscript ||
                 (base->kind==ExprKind::Assign && assignment_statement &&
                  bare(static_cast<const BinaryExpr*>(base)->left) &&
                  bare(static_cast<const BinaryExpr*>(base)->left)->kind==ExprKind::Subscript));
            const bool enum_operand=e->facts&&base&&
                !constant_initializer&&function_&&!function_->is_constexpr&&!function_->is_consteval&&
                !function_->instantiated&&enum_type(e->facts->type)&&
                ((base->kind==ExprKind::Id&&(named(base)==enum_parameter_||enumerator_value(base)))||
                 (base->kind==ExprKind::Member&&wide_record_member(base))||
                 (base->kind==ExprKind::Assign&&assignment_statement&&wide_record_member(bare(static_cast<const BinaryExpr*>(base)->left))));
            if(!e->facts || (!runtime_scalar(e->facts->type,e->kind==ExprKind::Call) && !byte_operand&&!enum_operand) ||
               !checked_type(e->facts->type)) {
                unknown(e->location,"native scalar scope requires a proved direct scalar operand");continue;
            }
            if((wide_unsigned(e->facts->type)||wide_signed(e->facts->type))&&(summaries_||constant_initializer||
               (function_&&(function_->is_constexpr||function_->is_consteval||function_->instantiated)))) {
                unknown(e->location,"LP64 value outside checked same-TU runtime scalar scope");continue;
            }
            // Parentheses share their operand's actual ExprFacts. Check
            // that single sequence at the underlying expression, not at
            // every syntactic wrapper or every overload candidate.
            if(e->kind!=ExprKind::Paren && ((e->facts->flags&kOperatorCall) || !check_conversion(e))) {
                unknown(e->location,"native scalar conversion sequence is not proved safe");continue;
            }
            switch(e->kind) {
            case ExprKind::Literal:case ExprKind::KeywordLiteral:break;
            case ExprKind::TypeTrait:{
                const auto& query=static_cast<const TypeTraitExpr&>(*e);
                // The semantic producer actually computed the noexcept
                // predicate for its typed, unevaluated operand. The Native
                // lowerer materializes this Boolean; it never evaluates the
                // operand or creates a runtime call edge for this query.
                if(query.keyword!=TokenKind::KW_NOEXCEPT || query.type ||
                   !query.operand || !query.operand->facts || !query.operand->facts->type ||
                   !(e->facts->flags&kFolded) || e->facts->entity ||
                   e->facts->category!=ValueCategory::PRValue ||
                   e->facts->type->fundamental!=FundamentalType::Bool || e->facts->value>1) {
                    unknown(e->location,"exception query has no actual typed unevaluated Boolean result");break;
                }
                ++out_.noexcept_expression_checks;
                break;
            }
            case ExprKind::Id:{
                const auto* entity=named(e);
                if(enumerator_value(e)){++out_.lookup_identity_checks;break;}
                if(!summaries_&&type_only_trivial_copy_forward_value(e))break;
                if(numeric_read(e,entity))break;
                if(dispatch_variables_.contains(entity)) {
                    unknown(e->location,"runtime reference to inline tag storage");continue;
                }
                if(namespace_constants_.contains(entity)) {
                    if(!constant_read(e,entity))unknown(e->location,"namespace constant requires an exact scalar value read");
                    break;
                }
                if(tls_.contains(entity)) {
                    if(!checked_tls_access(e,entity,false))
                        unknown(e->location,"private TLS read lacks exact scalar value identity");
                    break;
                }
                if(owner_conflict(entity,e->location,false))break;
                if(!readable(entity))unknown(e->location,"untracked or nonlocal scalar read");
                else {
                    const auto* type=reference(entity->type)?entity->type->element:entity->type;
                    if(!same_type(type,e->facts->type))
                        unknown(e->location,"selected scalar name has no matching canonical type identity");
                    else {
                        ++out_.lookup_identity_checks;
                        if(entity==mutable_bool_parameter_&&e->facts->conversion&&
                           e->facts->conversion->first==LvalueTransform::LvalueToRvalue)
                            ++out_.mutable_bool_read_checks;
                        if(borrow_parameters_.contains(entity) && e->facts->conversion &&
                           e->facts->conversion->first==LvalueTransform::LvalueToRvalue)
                            ++out_.borrow_read_checks;
                    }
                }
                break;
            }
            case ExprKind::Subscript:{
                const auto before=out_.findings.size();
                if(!checked_array_view_read(e) && out_.findings.size()==before && !checked_subscript(e,false) && out_.findings.size()==before)
                    unknown(e->location,"array access lacks exact local scalar storage identity");
                break;
            }
            case ExprKind::Member:{
                const auto before=out_.findings.size();
                if(!checked_member(e,false) && out_.findings.size()==before)
                    unknown(e->location,"member access lacks a checked live scalar-field owner");
                break;
            }
            case ExprKind::Paren:{
                const auto* inner=static_cast<const ParenExpr*>(e)->inner;
                if(!inner || inner->facts!=e->facts)unknown(e->location,"parenthesized operand has no shared typed sequence");
                else pending.push_back(inner);
                break;
            }
            case ExprKind::Cast:{
                const auto& cast=static_cast<const CastExpr&>(*e);
                const auto before=out_.findings.size();
                if(function_&&numeric_methods_.contains(function_)&&static_scalar_members_.contains(function_)&&
                   !constant_initializer&&cast.cast==TokenKind::KW_STATIC_CAST&&
                   same_type(e->facts->type,result_)&&plain_prvalue(e)&&numeric_bound(cast.operand)) {
                    ++out_.constant_value_checks;
                    break;
                }
                if(constant_initializer||!checked_wide_narrowing(cast)) {
                    if(out_.findings.size()==before)
                        unknown(e->location,"cast outside checked direct LP64 narrowing scope");
                }
                break;
            }
            case ExprKind::FunctionalCast:{
                const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
                // P0849: the deduced value must be an actual same-type scalar
                // prvalue. No class construction, pointer decay, reference
                // cast, or conversion guessed from the written auto token.
                const auto elements=cast.braced ? cast.braced->elements : cast.arguments;
                const auto* operand=elements.size==1 ? elements[0] : nullptr;
                if(edition_<23 || cast.type.size!=1 || cast.type[0].keyword!=TokenKind::KW_AUTO ||
                   cast.compound_type || cast.aggregate ||
                   (cast.braced && (cast.braced->has_c_designators || cast.braced->designators)) ||
                   !operand || !operand->facts || !operand->facts->conversion ||
                   e->facts->category!=ValueCategory::PRValue || e->facts->entity ||
                   (e->facts->flags&kReferenceCast) || !value_identity(operand->facts->type,e->facts->type) ||
                   !converted_to(operand,e->facts->type)) {
                    unknown(e->location,"auto decay-copy has no proved scalar value identity");break;
                }
                ++out_.edition_feature_checks;
                pending.push_back(operand);break;
            }
            case ExprKind::Unary:{
                const auto& u=static_cast<const UnaryExpr&>(*e);
                const auto before=out_.findings.size();
                if(wide_signed(arithmetic_operand_type(u.operand))) {
                    if(u.op!=TokenKind::OP_MINUS||!wide_signed(u.facts->type)||!positive_signed_wide_literal(u.operand)||
                       !arithmetic_candidate(&u)) {
                        if(out_.findings.size()==before)unknown(e->location,"signed LP64 unary operation outside representable literal negation");
                    } else {++out_.wide_signed_literal_negations;pending.push_back(u.operand);}
                    break;
                }
                if(wide_unsigned(arithmetic_operand_type(u.operand))) {
                    unknown(e->location,"unsigned LP64 unary operation outside checked runtime distance scope");break;
                }
                if(u.op==TokenKind::OP_LNOT || u.op==TokenKind::OP_PLUS ||
                   (constant_initializer && (u.op==TokenKind::OP_MINUS || u.op==TokenKind::OP_COMPL)) ||
                   builtin_integer_unary(u))pending.push_back(u.operand);
                else if(u.op==TokenKind::OP_STAR && u.operand && u.operand->facts &&
                        u.operand->facts->type && u.operand->facts->type->kind==TypeKind::Pointer)
                    finding(e->location,"CX1003","raw pointer access requires unsafe(pointer_deref)",false);
                else if(out_.findings.size()==before)unknown(e->location,"unproven unary arithmetic or borrow operation");
                break;
            }
            case ExprKind::Assign:{
                const auto& a=static_cast<const BinaryExpr&>(*e);
                if(!assignment_statement || e!=bare(root) || a.op!=TokenKind::OP_ASS) {
                    unknown(e->location,"unproven assignment target or operation");break;
                }
                const auto* lhs=bare(a.left);
                if(lhs && lhs->kind==ExprKind::Subscript) {
                    const auto before=out_.findings.size();
                    const auto* type=checked_subscript(lhs,true);
                    if(!type || lhs!=a.left) {
                        if(out_.findings.size()==before)unknown(e->location,"unproved bounded array assignment target");
                    } else {
                        if(!converted_to(a.right,type))unknown(a.right?a.right->location:e->location,"array assignment result does not match actual element type");
                        ++out_.expressions;
                        pending.push_back(a.right);
                    }
                } else if(lhs && lhs->kind==ExprKind::Member) {
                    const auto before=out_.findings.size();
                    const auto* type=checked_member(lhs,true);
                    if(!type || lhs!=a.left) {
                        if(out_.findings.size()==before)unknown(e->location,"unproven scalar-field assignment target");
                    } else {
                        if(!converted_to(a.right,type))
                            unknown(a.right?a.right->location:e->location,"assignment result does not match actual field type");
                        if(wide_record_member(lhs)&&!wide_record_input(a.right,type))
                            unknown(a.right?a.right->location:e->location,"wide record write requires same enum enumerator or U64 literal");
                        ++out_.expressions;
                        const auto* owner=member_owner(lhs);
                        if(owner && ClassOf(owner->type)->key==TokenKind::KW_UNION) {
                            // [class.union]: the RHS is evaluated in the
                            // previous lifetime, before the assigned scalar
                            // alternative begins lifetime and the old ends.
                            // Nested assignments are not admitted by expr.
                            expr(a.right);
                            if(out_.findings.size()==before && !exhausted_) {
                                active_unions_.at(owner)=static_cast<const VariableEntity*>(lhs->facts->entity)->data_member;
                                ++out_.union_write_checks;
                            }
                        } else pending.push_back(a.right);
                    }
                } else if(tls_.contains(named(a.left))) {
                    const auto* entity=named(a.left);
                    if(lhs!=a.left||!converted_to(a.right,entity->type)||!checked_tls_access(lhs,entity,true))
                        unknown(e->location,"private TLS write lacks exact scalar value identity");
                    else {++out_.expressions;pending.push_back(a.right);}
                } else if(owner_conflict(named(a.left),e->location,true)) {
                    break;
                } else if(!writeable(named(a.left)) || active_indices_.count(named(a.left)))
                    unknown(e->location,"unproven assignment target or operation");
                else {
                    if(!converted_to(a.right,writable_type(named(a.left))))
                        unknown(a.right?a.right->location:e->location,"assignment result does not match actual target type");
                    else if(named(a.left)==mutable_bool_parameter_&&mutable_bool_parameter_)++out_.mutable_bool_write_checks;
                    pending.push_back(a.right);pending.push_back(a.left);
                }
                break;
            }
            case ExprKind::Binary:{
                const auto& x=static_cast<const BinaryExpr&>(*e);
                const auto before=out_.findings.size();
                const auto* left=arithmetic_operand_type(x.left);
                const auto* right=arithmetic_operand_type(x.right);
                if(enum_type(left)||enum_type(right)) {
                    const bool record_read=wide_record_member(bare(x.left));
                    if(constant_initializer||(!record_read&&(!enum_parameter_||named(x.left)!=enum_parameter_))||
                       !enumerator_value(x.right)||!enum_type(left)||!enum_type(right)||!same_type(left,right)||
                       (x.op!=TokenKind::OP_EQ&&x.op!=TokenKind::OP_NE&&(record_read||x.op!=TokenKind::OP_LE))||
                       x.facts->type->fundamental!=FundamentalType::Bool) {
                        unknown(x.location,"enum comparison requires checked parameter or field and supported same-enum enumerator test");break;
                    }
                    if(arithmetic_candidate(&x)) {
                        if(record_read)wide_record_read_operands_.insert(bare(x.left));
                        ++out_.enum_comparison_checks;pending.push_back(x.right);pending.push_back(x.left);
                    }
                    break;
                }
                if(wide_signed(left)||wide_signed(right)||wide_signed(x.facts->type)) {
                    const auto* a=named(x.left);
                    const bool cmp=x.op==TokenKind::OP_LT||x.op==TokenKind::OP_LE||x.op==TokenKind::OP_GT||x.op==TokenKind::OP_GE;
                    if(summaries_||constant_initializer||!cmp||!wide_signed(left)||!wide_signed(right)||!same_type(left,right)||
                       x.facts->type->fundamental!=FundamentalType::Bool||!a||a->kind!=EntityKind::Parameter||
                       !function_||a->owner!=function_->scope||!wide_signed(a->type)||!readable(a)||!signed_wide_literal(x.right)) {
                        unknown(x.location,"signed LP64 comparison requires an actual parameter and representable literal bound");break;
                    }
                    if(arithmetic_candidate(&x)) {++out_.wide_signed_comparisons;pending.push_back(x.right);pending.push_back(x.left);}
                    break;
                }
                if(wide_unsigned(left)||wide_unsigned(right)||wide_unsigned(x.facts->type)) {
                    const bool record_left=wide_record_member(bare(x.left)),record_right=wide_record_member(bare(x.right));
                    if((record_left||record_right)&&(!record_left||record_right||
                       (x.op!=TokenKind::OP_EQ&&x.op!=TokenKind::OP_NE)||!wide_record_input(x.right,left))) {
                        unknown(x.location,"wide record field read requires direct U64 literal equality");break;
                    }
                    const bool cmp=x.op==TokenKind::OP_EQ||x.op==TokenKind::OP_NE||x.op==TokenKind::OP_LT||
                        x.op==TokenKind::OP_LE||x.op==TokenKind::OP_GT||x.op==TokenKind::OP_GE;
                    const bool sub=x.op==TokenKind::OP_MINUS;
                    // Exact distinct LP64 unsigned parameter pair, not
                    // arbitrary computed operands or an allocation pointer.
                    const auto* a=named(x.left);const auto* b=named(x.right);
                    const auto* signature=function_&&function_->type?function_->type->canonical:nullptr;
                    const bool range_signature=signature&&signature->param_count==3&&wide_unsigned(signature->params[0])&&
                        wide_unsigned(signature->params[1])&&wide_unsigned(signature->params[2]);
                    const bool add=x.op==TokenKind::OP_PLUS&&signature&&
                        (signature->param_count==2||range_signature)&&wide_unsigned(signature->element)&&
                        a&&b&&a!=b&&a->kind==EntityKind::Parameter&&b->kind==EntityKind::Parameter&&
                        a->owner==function_->scope&&b->owner==function_->scope&&readable(a)&&readable(b)&&
                        wide_unsigned(a->type)&&wide_unsigned(b->type);
                    if(summaries_||constant_initializer||!wide_unsigned(left)||!wide_unsigned(right)||
                       !value_identity(left,right)||!((cmp&&x.facts->type->fundamental==FundamentalType::Bool)||
                         ((sub||add)&&wide_unsigned(x.facts->type)))) {
                        unknown(x.location,"unsigned LP64 operation outside checked comparison/subtraction/guarded-addition scope");break;
                    }
                    if(arithmetic_candidate(&x)) {
                        if(record_left)wide_record_read_operands_.insert(bare(x.left));
                        if(cmp)++out_.wide_comparisons;else if(sub)++out_.wide_subtractions;else if(range_signature)++out_.wide_range_additions;else ++out_.wide_additions;
                        pending.push_back(x.right);pending.push_back(x.left);
                    }
                    break;
                }
                if(comparison(x.op) || proven_addition(x) || (constant_initializer && constant_binary(x.op)) ||
                   builtin_integer_binary(x)) {pending.push_back(x.right);pending.push_back(x.left);}
                else if(out_.findings.size()==before)unknown(e->location,"unproven arithmetic or other binary operation");
                break;
            }
            case ExprKind::Conditional:{
                const auto& q=static_cast<const ConditionalExpr&>(*e);
                pending.push_back(q.else_expr);pending.push_back(q.then_expr);pending.push_back(q.condition);
                break;
            }
            case ExprKind::Call:{
                const auto& call=static_cast<const CallExpr&>(*e);
                auto* callee=e->facts->entity && e->facts->entity->kind==EntityKind::Function
                    ? static_cast<const FunctionEntity*>(e->facts->entity):nullptr;
                if(callee && callee->is_consteval) {
                    if(!immediate_call(e,call,callee))unknown(e->location,"immediate call lacks an actual proved scalar evaluator result");
                    break;
                }
                const bool direct=(e->facts->flags & kDirectCall) && callee &&
                    bare(call.callee) && bare(call.callee)->kind==ExprKind::Id;
                if(direct&&constant_initializer&&e==bare(root)&&range_.active()&&
                   range_.constant_selection(call,callee,*constant_initializer))break;
                const bool local_target=direct && demanded_definition(callee,e->location);
                const bool external_target=direct && !local_target && !constant_initializer && verified_external(callee);
                if(!local_target && !external_target) {
                    unknown(e->location,summaries_?
                        "call target has no verified same-TU body or earlier in-process summary":
                        "call target is not a concrete direct checked definition in this translation unit");
                } else if(!callee->type || !value_identity(callee->type->canonical->element,e->facts->type)) {
                    unknown(e->location,"selected direct function has no matching canonical result type");
                } else {
                    const auto* signature=callee->type->canonical;
                    bool matched=!signature->variadic && call.arguments.size==signature->param_count;
                    if(!matched)unknown(e->location,"selected direct call lacks a complete actual argument list");
                    else for(uint32_t i=0;i<call.arguments.size;++i) {
                        const auto* formal=signature->params[i];
                        if(reference(formal)) {
                            if(i==0&&readonly_array_signature(callee,signature)) {
                                if(constant_initializer||!local_target||!check_array_view_argument(call.arguments[i],callee,formal)) {
                                    matched=false;unknown(call.arguments[i]?call.arguments[i]->location:e->location,
                                        "readonly byte view requires an initialized direct local four-byte array without a live loan");
                                }
                            } else if(mutable_bool_signature(callee,signature)) {
                                if(constant_initializer||!local_target||!check_mutable_bool_argument(call.arguments[i],callee,formal)) {
                                    matched=false;unknown(call.arguments[i]?call.arguments[i]->location:e->location,
                                        "mutable bool call requires a direct initialized local owner without a live loan");
                                }
                            } else if(constant_initializer || !check_borrow_argument(call.arguments[i],formal)) {
                                matched=false;
                                unknown(call.arguments[i]?call.arguments[i]->location:e->location,
                                    "borrow call requires an active initialized immutable scalar owner or checked readonly parameter");
                            }
                        } else if(enum_type(formal)) {
                            if(!local_target||constant_initializer||!enum_signature(callee,signature)||
                               !enumerator_value(call.arguments[i])||!converted_to(call.arguments[i],formal)) {
                                matched=false;unknown(call.arguments[i]?call.arguments[i]->location:e->location,
                                    "enum argument requires an actual same-enum enumerator and same-TU by-value target");
                            }else ++out_.enum_argument_checks;
                        } else if(!converted_to(call.arguments[i],formal)) {
                            matched=false;
                            unknown(call.arguments[i]?call.arguments[i]->location:e->location,
                                    "selected direct call argument does not match actual parameter type");
                        }
                    }
                    if(matched && constant_initializer) {
                        const auto* proof=callee->is_constexpr?witnessed_call(e,callee):nullptr;
                        if(!proof || (e==bare(root) && (!value_identity(proof->type,constant_initializer->type) ||
                                                       proof->bits!=constant_initializer->bits))) {
                            unknown(e->location,"constexpr initializer call lacks a stable actual selected evaluator value");
                            matched=false;
                        } else ++out_.constant_call_checks;
                    }
                    if(matched) {
                        ++out_.selected_call_checks;
                        if(!constant_initializer) {
                            ++out_.runtime_call_checks;
                            if(summaries_)out_.runtime_edges.push_back({function_,callee,e->location});
                            if(static_scalar_members_.contains(callee)) {
                                out_.static_member_calls.push_back({function_,callee,e->location});
                                ++out_.static_member_runtime_calls;
                            }
                        }
                        if(callee->instantiated)++out_.template_call_checks;
                        if(const auto* predicate=callee->constraint_predicate) {
                            ++out_.constraint_selection_checks;
                            if(predicate->normalization_state==FactState::Done && predicate->normalized)
                                ++out_.normalized_constraint_selection_checks;
                        }
                    }
                    ++out_.lookup_identity_checks;
                    if(local_target)edges_.push_back({function_,callee,e->location});
                    for(uint32_t i=call.arguments.size;i>0;--i)
                        if(i>signature->param_count || !reference(signature->params[i-1]))
                            pending.push_back(call.arguments[i-1]);
                }
                break;
            }
            default:unknown(e->location,"expression outside native scalar scope coverage");break;
            }
        }
    }
    void local_array(const VariableEntity* object,const Initializer* init,uint32_t loc) {
        const auto* type=object->type;
        const auto* value=init?init->expression:nullptr;
        if(!bounded_array_type(type) || object->is_constexpr || object->alignment_request ||
           object->is_mutable || !loops_.empty() || !init || init->array_copy ||
           (init->kind!=InitializerKind::Braced && init->kind!=InitializerKind::Assign) ||
           !value || value->kind!=ExprKind::BracedInit) {
            unknown(loc,"array requires checked fixed scalar local lifetime and full explicit initializer");return;
        }
        const auto& list=static_cast<const BracedInitList&>(*value);
        if(list.designators || list.has_c_designators || list.union_member || list.result_source ||
           list.elements.size!=type->bound || !list.facts || !list.facts->type ||
           !same_type(list.facts->type,type) || list.facts->single_class_element) {
            unknown(loc,"array initializer lacks exact typed element coverage");return;
        }
        uint64_t bytes=0,alignment=0;
        const uint64_t width=FundamentalTypeSize(type->element->fundamental,type->element->target);
        if(!checked_type(type->element)||!analyzer_.object_layout(type,bytes,alignment)||
           (width!=4 && !byte_type(type->element))||alignment!=width||bytes!=width*type->bound) {
            unknown(loc,"array layout lacks exact bounded scalar storage");return;
        }
        ++out_.array_layout_checks;
        const auto before=out_.findings.size();
        for(const auto* item:list.elements) {
            if(!step(loc))return;
            if(!converted_to(item,type->element))unknown(item?item->location:loc,"array initializer lacks actual scalar element conversion");
            expr(item);
        }
        if(exhausted_||out_.findings.size()!=before)return;
        remember(object,{Origin::automatic,true,nullptr,true},loc);
        out_.checked_objects.push_back({function_,object});
        ++out_.array_lifetime_checks;
    }
    void local_object(const VariableEntity* object,const Initializer* init,uint32_t loc) {
        if(unexpected_enrolled_&&object==unexpected_enrolled_->destination) {
            if(!unexpected_enrolled_owner(object,init,loc))
                unknown(loc,"unexpected local destination lacks exact initialized source owner");
            return;
        }
        const auto mixed=mixed_union_shapes_.find(ClassOf(object->type));
        if(mixed!=mixed_union_shapes_.end()){mixed_union_local(object,init,loc,mixed->second);return;}
        const auto* shape=checked_class(object->type);
        const auto* cls=shape ? ClassOf(object->type) : nullptr;
        if(!shape || object->is_constexpr || object->is_mutable || object->alignment_request ||
           !cls || (cls->destructor && (!cls->destructor->trivial || cls->destructor->deleted))) {
            unknown(loc,"object lifetime outside checked fixed scalar-field scope");return;
        }
        const bool wide_record=wide_record_classes_.contains(cls);
        if(wide_record&&(!init||object->type->cv||!loops_.empty())) {
            unknown(loc,"wide record requires a fully initialized mutable lexical owner");return;
        }
        if(cls->key==TokenKind::KW_UNION) {
            // Only a local direct designated scalar initializer with the
            // analyzer's actual selected alternative is covered. No
            // default/positional initialization, union copy or loop state.
            const auto* value=init ? init->expression : nullptr;
            if(edition_<20 || !loops_.empty() || !init ||
               (init->kind!=InitializerKind::Braced && init->kind!=InitializerKind::Assign) ||
               !value || value->kind!=ExprKind::BracedInit || object->constructor) {
                unknown(loc,"union requires a checked designated scalar initializer");return;
            }
            const auto& list=static_cast<const BracedInitList&>(*value);
            const auto* selected=list.union_member;
            if(list.has_c_designators || list.result_source || !list.facts || !list.facts->type ||
               ClassOf(list.facts->type)!=cls || list.facts->single_class_element ||
               list.elements.size!=1 || !selected || selected->ordinal>=shape->size() ||
               (*shape)[selected->ordinal]!=selected || !selected->variable) {
                unknown(loc,"union initializer lacks actual designated alternative identity");return;
            }
            const auto* item=list.elements[0];
            if(!converted_to(item,selected->variable->type)) {
                unknown(loc,"union initializer lacks actual selected scalar conversion");return;
            }
            const auto before=out_.findings.size();
            expr(item);
            if(out_.findings.size()!=before||exhausted_)return;
            remember(object,{Origin::automatic,true,nullptr},loc);
            active_unions_.emplace(object,selected);
            ++out_.union_lifetime_checks;
        } else if(!init) {
            // A fresh trivial object can be default-initialized without
            // field values. Actual CFG must independently prove each read.
            // No repeated uninitialized lifetime without a LowIR reset.
            const auto* ctor=object->constructor;
            if(!loops_.empty() || (object->type->cv&kConst) ||
               (ctor && (ctor!=cls->default_constructor || !ctor->trivial || ctor->deleted))) {
                unknown(loc,"default object lifetime has no checked fresh initialization");return;
            }
        } else {
            const auto* value=init->expression;
            if((init->kind!=InitializerKind::Braced && init->kind!=InitializerKind::Assign) ||
               !value || value->kind!=ExprKind::BracedInit || object->constructor) {
                unknown(loc,"object requires explicit checked aggregate field initialization");return;
            }
            const auto& list=static_cast<const BracedInitList&>(*value);
            if(list.designators || list.has_c_designators || list.union_member || list.result_source ||
               !list.facts || !list.facts->type || ClassOf(list.facts->type)!=cls ||
               list.facts->single_class_element || list.elements.size!=shape->size()) {
                unknown(loc,"aggregate initializer lacks exact typed field coverage");return;
            }
            for(uint32_t i=0;i<list.elements.size;++i) {
                const auto* field=(*shape)[i]->variable;
                const auto* item=list.elements[i];
                if(!converted_to(item,field->type))
                    unknown(item ? item->location : loc,"aggregate element has no actual field type conversion");
                if(wide_record&&!wide_record_input(item,field->type))
                    unknown(item?item->location:loc,"wide record initializer requires same enum enumerator or U64 literal");
                expr(item);
            }
        }
        if(cls->key!=TokenKind::KW_UNION)remember(object,{Origin::automatic,true,nullptr},loc);
        out_.checked_objects.push_back({function_,object,wide_record});
        if(wide_record)++out_.wide_record_lifetime_checks;
        ++out_.object_lifetime_checks;
    }
    void local(const Binding* binding,const Initializer* init,uint32_t loc,const SimpleDecl& s) {
        const auto* entity=binding ? binding->entity : nullptr;
        if(entity && entity->kind==EntityKind::Variable &&
           static_cast<const VariableEntity*>(entity)->is_thread_local) {
            unknown(loc,"thread-local object lacks checked Native per-thread lifetime coverage");return;
        }
        if(!automatic(entity) || entity->kind!=EntityKind::Variable || !binding_identity(binding)) {
            unknown(loc,"untracked or nonautomatic local declaration or canonical type mismatch");return;
        }
        const auto* type=entity->type;
        const auto* value=initializer(init);
        if(type->kind==TypeKind::Array) {
            local_array(static_cast<const VariableEntity*>(entity),init,loc);return;
        }
        if(type->kind==TypeKind::Class) {
            if(alloc_local(static_cast<const VariableEntity*>(entity),init,loc,s))return;
            local_object(static_cast<const VariableEntity*>(entity),init,loc);return;
        }
        if(reference(type)) {
            ++out_.reference_bindings;
            const auto o=origin(value);
            const auto* owner=named(value);
            const auto* owner_type=owner ? owner->type : nullptr;
            const auto* conversion=value && value->facts ? value->facts->conversion : nullptr;
            // Direct lexical borrow of a specific already initialized
            // scalar automatic owner. No reference chains, temporaries,
            // dynamic/field aliases or mutable borrow of an induction index.
            const bool exclusive=type->element && type->element->cv==0;
            const auto owner_state=locals_.find(owner);
            const auto* operand=bare(value);
            const bool shape=type->kind==TypeKind::LValueReference && !type->cv &&
                scalar(type->element) && scalar(owner_type) &&
                value_identity(owner_type,type->element) && (!exclusive || !owner_type->cv) &&
                owner && owner->kind==EntityKind::Variable && owner_state!=locals_.end() &&
                owner_state->second.admitted && owner_state->second.borrow_owner_ready &&
                o==Origin::automatic && enclosing_scope(owner->owner,entity->owner) &&
                operand && operand->facts && operand->kind==ExprKind::Id &&
                operand->facts->category==ValueCategory::LValue &&
                !(operand->facts->flags&(kBitField|kOperatorCall)) &&
                same_type(operand->facts->type,owner_type) &&
                conversion && conversion->form==ConversionForm::Reference &&
                conversion->rank==ConversionRank::Exact && !conversion->temporary &&
                !conversion->constructor && !conversion->argument && !conversion->after &&
                !conversion->ambiguous && !conversion->rvalue_reference && !conversion->qualification &&
                conversion->first==LvalueTransform::None && conversion->second==ValueConversion::None &&
                same_type(conversion->target,type) && same_type(conversion->result,type->element) &&
                (!exclusive || !active_indices_.count(owner)) &&
                (loops_.empty() || (!exclusive && owner_type->cv==kConst));
            bool admitted=shape,conflict=false;
            if(shape) {
                const auto existing=owner_loans_.find(owner);
                if(existing!=owner_loans_.end() &&
                   (existing->second.exclusive || (exclusive && existing->second.shared))) {
                    finding(value?value->location:loc,"CX2001","conflicting live borrow",false);
                    admitted=false;conflict=true;
                }
            }
            remember(entity,{o,admitted,admitted?owner:nullptr,false,exclusive&&admitted},loc);
            if(!admitted) {
                if(!conflict)unknown(loc,"reference binding outside active initialized lexical scalar coverage");
            } else {
                auto& loans=owner_loans_[owner];
                if(exclusive) {
                    loans.exclusive=entity;
                    out_.mutable_references.push_back({function_,static_cast<const VariableEntity*>(entity),
                                                      static_cast<const VariableEntity*>(owner)});
                    ++out_.exclusive_loan_checks;
                } else {++loans.shared;++out_.shared_loan_checks;}
                ++out_.expressions;
            }
            return;
        }
        if(!runtime_scalar(type)||wide_signed(type)||(wide_unsigned(type)&&(summaries_||
            (function_&&(function_->is_constexpr||function_->is_consteval||function_->instantiated))))) {
            unknown(loc,"local declaration outside scalar coverage");return;
        }
        // A physical LowIR slot has no per-lifetime reset event yet.
        // Require an actual initializer on every admitted loop-local
        // scalar declaration, never use an earlier iteration's value as
        // current-lifetime initialization. Outer merge remains CFG proof.
        if(!loops_.empty() && !value) {
            unknown(loc,"loop-local scalar lifetime has no actual initializer");return;
        }
        // No-read/uninitialized declarations are not condemned here.
        // The independent LowIR reaching-initialization proof is mandatory.
        remember(entity,{Origin::automatic,true,nullptr},loc);
        if(init && !value)unknown(loc,"unproven scalar initializer form");
        const auto* variable=static_cast<const VariableEntity*>(entity);
        const Constant* constant_initializer=nullptr;
        if(variable->is_constexpr) {
            // Native lowering consumes this published storable scalar
            // constant. Allow arithmetic in this initializer only with
            // the actual complete evaluator value; runtime bodies retain
            // the earlier conservative arithmetic/borrow/CFG proof.
            if(!value || !(type->cv&kConst) || variable->constant!=ConstantState::Value ||
               !scalar_constant(variable->value.type,variable->value.bits) ||
               !value_identity(variable->value.type,type))
                unknown(loc,"constexpr initializer lacks an actual published scalar constant");
            else {constant_initializer=&variable->value;++out_.constant_value_checks;}
        }
        if(value) {
            if(!converted_to(value,type))unknown(value->location,"initializer result does not match actual destination type");
            expr(value,false,constant_initializer);
            // The lexical variable is visible in its own initializer but
            // cannot be borrowed until that initializer has completed.
            auto it=locals_.find(entity);
            if(it!=locals_.end())it->second.borrow_owner_ready=true;
        }
    }
    void decl(const Decl* d,bool selection_alias=false) {
        if(!d)return;
        if(!step(d->location))return;
        switch(d->kind) {
        case DeclKind::Empty:return;
        case DeclKind::Alias:
            if(selection_alias && edition_<23) {
                unknown(d->location,"selection alias initializer requires C++23");return;
            }
            if(type_alias(static_cast<const AliasDecl&>(*d).declared,d->location) && selection_alias) ++out_.edition_feature_checks;
            return;
        case DeclKind::NamespaceAlias:namespace_alias(static_cast<const NamespaceAliasDecl&>(*d));return;
        case DeclKind::UsingDeclaration:using_declaration(static_cast<const UsingDecl&>(*d));return;
        case DeclKind::Simple:{
            const auto& s=static_cast<const SimpleDecl&>(*d);
            for(const auto& i:s.declarators) {
                if(i.declared && i.declared->kind==BindingKind::TypeAlias && !i.initializer)
                    type_alias(i.declared,d->location);
                else local(i.declared,i.initializer,d->location,s);
            }
            return;
        }
        default:unknown(d->location,"local declaration structure outside native scalar scope");return;
        }
    }
    void condition(const Condition& c,uint32_t loc) {
        if(c.declaration || !c.expression)
            unknown(c.declaration && c.declaration->initializer ? c.declaration->initializer->location : loc,
                    "condition declaration is outside the initial native scalar proof");
        else expr(c.expression);
    }
    void returned(const ValueStmt& s) {
        ++out_.returns;
        if(reference(result_)) {
            const auto o=origin(s.value);
            if(o==Origin::automatic || o==Origin::temporary)
                finding(s.value ? s.value->location : s.location,"CX2004",
                        "returning a reference to a local or temporary object",false);
            else unknown(s.value ? s.value->location : s.location,
                         "reference return origin outside native lexical coverage");
            return;
        }
        if(s.value && !converted_to(s.value,result_))
            unknown(s.value->location,"return result does not match actual function result type");
        expr(s.value);
    }
    bool false_condition(const Expr* operand) {
        const auto* value=bare(operand);
        return value && value->kind==ExprKind::KeywordLiteral && value->facts &&
            static_cast<const KeywordLiteralExpr&>(*value).keyword==TokenKind::KW_FALSE &&
            value->facts->type && value->facts->type->fundamental==FundamentalType::Bool &&
            scalar(value->facts->type) && value->facts->category==ValueCategory::PRValue &&
            value->facts->value==0;
    }
    bool enter_loop(const Stmt* stmt,const Entity* index,std::size_t bound) {
        // Charge the statically bounded nesting work once per source loop;
        // use at least one for unreachable bodies, which remain checked.
        // This bounds the intraprocedural proof slice, not elapsed execution.
        const auto factor=bound ? bound : 1;
        if(factor>loop_work_remaining_/loop_multiplier_) {
            unknown(stmt->location,"native bounded-loop work limit exceeded");return false;
        }
        const auto prior=loop_multiplier_;
        loop_multiplier_*=factor;
        loop_work_remaining_-=loop_multiplier_;
        loops_.push_back({stmt,index,prior});
        active_loops_.insert(stmt);
        if(index)active_indices_.insert(index);
        ++out_.loop_proof_checks;
        return true;
    }
    void leave_loop() {
        const auto frame=loops_.back();
        active_loops_.erase(frame.statement);
        if(frame.index)active_indices_.erase(frame.index);
        loop_multiplier_=frame.prior_multiplier;
        loops_.pop_back();
    }
    bool counted_loop(const ForStmt& loop,const Entity*& index,uint64_t& bound) {
        // Actual typed int32 induction variable with exact zero initializer,
        // same-entity < and built-in prefix increment. No general signed
        // arithmetic admission, no guessed source name/range.
        if(loop.init_expression || !loop.init_declaration ||
           loop.init_declaration->kind!=DeclKind::Simple || !loop.condition ||
           loop.condition->declaration || !loop.condition->expression || !loop.iteration)return false;
        const auto& init=static_cast<const SimpleDecl&>(*loop.init_declaration);
        if(init.decomposition || init.declarators.size!=1)return false;
        const auto& declarator=init.declarators[0];
        index=declarator.declared ? declarator.declared->entity : nullptr;
        const auto* test=bare(loop.condition->expression);
        const auto* increment=bare(loop.iteration);
        uint64_t zero=1;
        if(!index || index->kind!=EntityKind::Variable || !automatic(index) ||
           !int32(index->type) || index->type->cv || active_indices_.count(index) ||
           !literal_int32(initializer(declarator.initializer),zero) || zero!=0 ||
           !test || test->kind!=ExprKind::Binary || !test->facts ||
           !scalar(test->facts->type) || test->facts->type->fundamental!=FundamentalType::Bool ||
           (test->facts->flags&kOperatorCall) ||
           !increment || increment->kind!=ExprKind::Unary || !increment->facts ||
           !int32(increment->facts->type) || (increment->facts->flags&kOperatorCall))return false;
        const auto& binary=static_cast<const BinaryExpr&>(*test);
        const auto& unary=static_cast<const UnaryExpr&>(*increment);
        return binary.op==TokenKind::OP_LT && named(binary.left)==index &&
            literal_int32(binary.right,bound) && bound<=loop_work_limit &&
            converted_to(binary.left,index->type) && converted_to(binary.right,index->type) &&
            unary.op==TokenKind::OP_INC && named(unary.operand)==index &&
            unary.operand->facts && unary.operand->facts->category==ValueCategory::LValue &&
            same_type(unary.operand->facts->type,index->type) &&
            same_type(increment->facts->type,index->type);
    }
    bool control_transfer(const Stmt& stmt) {
        const auto& jump=static_cast<const JumpStmt&>(stmt);
        if(loops_.empty())return false;
        // The actual semantic target identity comes from P3568 binding.
        // Unnamed control selects the innermost supported loop; named
        // targets must be active and cannot name an out-of-scope label.
        if(jump.label) {
            if(edition_<29 || !jump.target || !active_loops_.count(jump.target))return false;
        } else if(jump.target) return false;
        ++out_.control_transfer_checks;
        return true;
    }
    void body(const CompoundStmt* root) {
        if(!root)return;
        enum class Action : uint8_t { Visit,Enter,Leave,LeaveLoop,UnionElse,UnionJoin };
        struct Work {const Stmt* stmt;Action action;bool selection_alias=false;};
        std::vector<Work> pending{{root,Action::Visit}};
        std::vector<UnionBranch> union_branches;
        auto charge_union_states=[&](std::size_t n,uint32_t loc) {
            if(n>budget_) {unknown(loc,"union alternative state budget exhausted");exhausted_=true;return false;}
            budget_-=n;return true;
        };
        // Every explicit compound and implicit if-substatement block is
        // independently active. Queue exit markers so the traversal stays
        // iterative and declarations cannot survive sibling or inner scope.
        auto branch=[&](const Stmt* stmt) {
            if(!stmt)return;
            pending.push_back({nullptr,Action::Leave});
            pending.push_back({stmt,Action::Visit});
            pending.push_back({nullptr,Action::Enter});
        };
        while(!pending.empty()) {
            auto work=pending.back();pending.pop_back();
            if(work.action==Action::Enter){scopes_.emplace_back();continue;}
            if(work.action==Action::Leave){leave();continue;}
            if(work.action==Action::LeaveLoop){leave_loop();continue;}
            if(work.action==Action::UnionElse) {
                auto& frame=union_branches.back();
                if(!charge_union_states(active_unions_.size(),frame.location))return;
                frame.then_state=std::move(active_unions_);
                active_unions_=frame.entry;
                continue;
            }
            if(work.action==Action::UnionJoin) {
                auto& frame=union_branches.back();
                if(!charge_union_states(active_unions_.size(),frame.location))return;
                if(active_unions_.size()!=frame.then_state.size()) {
                    unknown(frame.location,"union branch scopes differ at join");return;
                }
                for(auto& [entity,state]:active_unions_) {
                    const auto prior=frame.then_state.find(entity);
                    if(prior==frame.then_state.end()) {
                        unknown(frame.location,"union branch owner identity differs at join");return;
                    }
                    if(state!=prior->second)state=nullptr;
                    ++out_.union_merge_checks;
                }
                union_branches.pop_back();continue;
            }
            const auto* s=work.stmt;
            if(!s)continue;
            if(!step(s->location))return;
            ++out_.statements;
            switch(s->kind) {
            case StmtKind::Compound:{
                const auto& b=static_cast<const CompoundStmt&>(*s);
                scopes_.emplace_back();pending.push_back({nullptr,Action::Leave});
                for(uint32_t i=b.items.size;i>0;--i)pending.push_back({b.items[i-1],Action::Visit,b.selection_init && i==1});
                break;
            }
            case StmtKind::Declaration:decl(static_cast<const DeclarationStmt*>(s)->declaration,work.selection_alias);break;
            case StmtKind::Expression:expr(static_cast<const ExpressionStmt*>(s)->expression,true);break;
            case StmtKind::Return:returned(static_cast<const ValueStmt&>(*s));break;
            case StmtKind::Throw:case StmtKind::Try:
                unknown(s->location,"exception transfer lacks checked Native unwind and cleanup coverage");break;
            case StmtKind::While:{
                const auto& loop=static_cast<const ConditionalLoopStmt&>(*s);
                if(loop.condition.declaration || !false_condition(loop.condition.expression)) {
                    unknown(s->location,"while loop has no proved finite false condition");break;
                }
                condition(loop.condition,s->location);
                if(enter_loop(s,nullptr,0)) {
                    pending.push_back({nullptr,Action::LeaveLoop});
                    branch(loop.body);
                }
                break;
            }
            case StmtKind::Do:{
                const auto& loop=static_cast<const DoStmt&>(*s);
                if(!false_condition(loop.condition)) {
                    unknown(s->location,"do loop has no proved single-trip condition");break;
                }
                expr(loop.condition);
                if(enter_loop(s,nullptr,1)) {
                    pending.push_back({nullptr,Action::LeaveLoop});
                    branch(loop.body);
                }
                break;
            }
            case StmtKind::For:{
                const auto& loop=static_cast<const ForStmt&>(*s);
                const Entity* index=nullptr;uint64_t bound=0;
                if(!counted_loop(loop,index,bound)) {
                    unknown(s->location,"for loop has no proved bounded scalar induction");break;
                }
                scopes_.emplace_back();
                decl(loop.init_declaration);
                const auto* increment=bare(loop.iteration);
                if(!writeable(index) || !check_conversion(increment)) {
                    unknown(s->location,"loop induction state is not a proved writable automatic scalar");
                    leave();break;
                }
                condition(*loop.condition,s->location);
                // The one permitted ++ is independently proved to remain
                // representable: 0..bound, with bound <= 2^20. The index
                // cannot be mutated/rebound anywhere in the loop body.
                ++out_.expressions;
                expr(static_cast<const UnaryExpr&>(*increment).operand);
                if(enter_loop(s,index,static_cast<std::size_t>(bound))) {
                    pending.push_back({nullptr,Action::Leave});
                    pending.push_back({nullptr,Action::LeaveLoop});
                    branch(loop.body);
                } else leave();
                break;
            }
            case StmtKind::Labeled:{
                const auto& label=static_cast<const LabeledStmt&>(*s);
                // No arbitrary goto. Admit only genuine labels on loops;
                // semantic named-transfer identity is tested independently.
                if(!label.body || (label.body->kind!=StmtKind::For && label.body->kind!=StmtKind::While &&
                                  label.body->kind!=StmtKind::Do && label.body->kind!=StmtKind::Labeled))
                    unknown(s->location,"label outside the bounded loop scope");
                else pending.push_back({label.body,Action::Visit});
                break;
            }
            case StmtKind::Break:case StmtKind::Continue:
                if(!control_transfer(*s))unknown(s->location,"control transfer has no checked active loop target");
                break;
            case StmtKind::If:{
                const auto& q=static_cast<const IfStmt&>(*s);
                if(q.consteval_kind!=IfStmt::Consteval::None) {
                    if(edition_<23) {unknown(s->location,"consteval-if requires C++23");break;}
                    // Both arms were typed, but native runtime lowering
                    // selects exactly the non-immediate arm. Any executed
                    // immediate arm needs the real constant evaluator proof
                    // at its call/constant use (S07); never execute it here.
                    ++out_.edition_feature_checks;
                    branch(RuntimeElse(q));branch(RuntimeThen(q));break;
                }
                if(q.is_constexpr) {
                    unknown(s->location,"constant selection is outside the native lexical proof");break;
                }
                condition(q.condition,s->location);
                if(active_unions_.empty()) {
                    branch(q.else_branch);branch(q.then_branch);
                } else {
                    // Lexical branches cannot lend each other their
                    // alternative states. Conservative intersection even
                    // for early returns (no unproved reachability pruning).
                    if(!charge_union_states(active_unions_.size(),s->location))return;
                    union_branches.push_back({active_unions_,{},s->location});
                    pending.push_back({nullptr,Action::UnionJoin});
                    branch(q.else_branch);
                    pending.push_back({nullptr,Action::UnionElse});
                    branch(q.then_branch);
                }
                break;
            }
            default:unknown(s->location,"statement outside native lexical scope coverage");break;
            }
        }
    }
    bool explicit_abi_supported(const FunctionEntity* f) {
        if(!f)return false;
        // Same-TU typed source identity is not an interposition or alias
        // proof. The actual explicit source attributes are different from
        // normal implicit weak COMDAT template emission, which stays valid.
        const auto* attributes=graph_.symbol_attributes(f);
        return !f->naked && !f->noreturn && !graph_.asm_label(f) &&
            (!attributes || !attributes->weak) &&
            graph_.object_alias_index.find(f)==PointerMap::kMissing;
    }
    void collect(const TranslationUnit& tree) {
        struct Item {const Decl* declaration;const Scope* lexical;};
        std::vector<Item> pending;
        const TemplateDecl* fresh_prototype=nullptr;
        for(uint32_t i=tree.declarations.size;i>0;--i)pending.push_back({tree.declarations[i-1],graph_.global});
        while(!pending.empty()) {
            const auto* previous=fresh_prototype;
            fresh_prototype=nullptr;
            const auto item=pending.back();pending.pop_back();
            const auto* d=item.declaration;
            if(!d || !step(d->location))return;
            if(builtin_begin_!=0 && d->location>=builtin_begin_ && d->location<builtin_end_) {
                ++out_.builtin_declarations_skipped;
                continue;
            }
            switch(d->kind) {
            case DeclKind::Enum:{
                const auto& en=static_cast<const EnumDecl&>(*d);
                if(!algorithm_modes(en,item.lexical)&&!inert_int_enum(en,item.lexical)&&!inert_alignment(en,item.lexical)&&
                   !constant_choice(en,item.lexical))enum_declaration(en);
                break;
            }
            case DeclKind::Class:
                observe_completed_class(static_cast<const ClassDecl&>(*d),item.lexical);
                observe_string_member(static_cast<const ClassDecl&>(*d),item.lexical);
                if(!string_access_decl(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !sc_declaration(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !exception_record(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !slot_class(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !emit_record(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !interfaces_.declaration(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !range_.comparator(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !multibyte_forward(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !inert_opaque_forward(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !completed_class_forward(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !algorithm_object(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !access_object(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !tag_class(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !tiny_class(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !inert_type_tag(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !float_record(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !inert_byte_record(static_cast<const ClassDecl&>(*d))&&
                   !inline_class(static_cast<const ClassDecl&>(*d),item.lexical)&&
                   !static_scalar_class(static_cast<const ClassDecl&>(*d)) &&
                   !static_byte_class(static_cast<const ClassDecl&>(*d)))class_declaration(static_cast<const ClassDecl&>(*d));
                break;
            case DeclKind::Namespace:{
                const auto& n=static_cast<const NamespaceDecl&>(*d);
                const Scope* lexical=nullptr;
                // Resolve only a direct named namespace, not using-directives,
                // aliases, anonymous or ambiguous scopes. Other rules keep
                // their existing traversal even when no opaque proof is possible.
                if(item.lexical&&n.name) {
                    const auto* entry=graph_.names.find(item.lexical,n.name);
                    const auto* b=entry?entry->type:nullptr;
                    if(b&&b->kind==BindingKind::Namespace&&b->entity&&b->entity->kind==EntityKind::Namespace&&
                       b->declared_in==item.lexical&&b->entity->owner==item.lexical&&b->entity->name==n.name) {
                        const auto* ns=static_cast<const NamespaceEntity*>(b->entity);
                        if(ns->scope&&ns->scope->kind==ScopeKind::Namespace&&ns->scope->entity==ns&&
                           ns->scope->parent==item.lexical)lexical=ns->scope;
                    }
                }
                for(uint32_t i=n.declarations.size;i>0;--i)pending.push_back({n.declarations[i-1],lexical});
                break;
            }
            case DeclKind::Linkage:{
                const auto& n=static_cast<const LinkageDecl&>(*d);
                if(exception_abi(n,item.lexical))break;
                for(uint32_t i=n.declarations.size;i>0;--i)pending.push_back({n.declarations[i-1],item.lexical});
                break;
            }
            case DeclKind::Function:{
                const auto& f=static_cast<const FunctionDecl&>(*d);
                observe_allocation_role(f.declared,f.declarator);
                const auto* entity=function(f.declared);
                if(entity&&entity->noreturn&&throw_helper(f,entity,item.lexical))break;
                if(entity && !explicit_abi_supported(entity)) {
                    unknown(d->location,"explicit function ABI/interposition contract outside closed Native scope");break;
                }
                if(!f.body.body && !f.body.try_block) {
                    if(!f.body.ctor_initializer)observe_expected_provider_alias_prototype(f.declared,item.lexical);
                    break;
                }
                if(exception_bridge(f,entity,item.lexical)||byte_bridge(f,entity)||enum_bit_operation(f,entity,item.lexical)||
                   dormant_search(f,entity,item.lexical)||dormant_text(f,entity,item.lexical)||
                   query_forward(f,entity,item.lexical)||
                   dormant_predicate(f,entity,item.lexical)||table_lookup(f,entity,item.lexical)||
                   dormant_new(f,entity,item.lexical)||view_projection(f,entity,item.lexical)||
                   string_operator_root(f,entity,item.lexical)||
                   string_parse_root(f,entity,item.lexical)||
                   string_fp_root(f,entity,item.lexical)||string_access_root(f,entity,item.lexical)||
                   fold_wrapper(f,entity,item.lexical)||
                   float_function(f,entity,item.lexical)||
                   rounding_root(f,entity,item.lexical)||
                   expansion_root(f,entity,item.lexical)||
                   decimal_root(f,entity,item.lexical)||
                   writer_root(f,entity,item.lexical))break;
                if(entity && entity->is_consteval) {register_immediate(f,entity);break;}
                if(!entity || !entity->defined || entity->member || entity->templated || !f.body.body ||
                    f.body.try_block || f.body.ctor_initializer || !binding_identity(f.declared) || !entity->type ||
                    !entity->type->canonical || entity->type->canonical->kind!=TypeKind::Function) {
                    unknown(d->location,"function definition outside native scalar scope");break;
                }
                if(!f.attributes&&entity->is_constexpr&&entity->is_inline&&entity->owner==item.lexical&&
                   !f.declared->introduced_by_using&&!f.declared->hidden&&!f.declared->invisible&&
                   f.declared->declared_in==item.lexical&&f.declared->entity==entity)
                    selector_declarations_.insert(entity);
                if(entity==parser_helper_)parser_helper_decl_=&f;
                if(entity==parser_entry_)parser_entry_decl_=&f;
                if(parser_forward_.enabled&&!entity->is_inline) {
                    if(parser_forward_.decl)unknown(d->location,"duplicate forwarding definition");
                    parser_forward_.decl=&f;
                }
                if(definitions_.emplace(entity,Definition{&f.body,d->location}).second)order_.push_back(entity);
                break;
            }
            case DeclKind::Simple:{
                const auto& s=static_cast<const SimpleDecl&>(*d);
                if(multibyte_record(s,item.lexical))break;
                for(const auto& i:s.declarators) {
                    observe_allocation_role(i.declared,i.declarator);
                    if(deleted_new(s,i,item.lexical))continue;
                    if(!i.initializer&&!s.attributes&&i.declarator)
                        observe_expected_provider_alias_prototype(i.declared,item.lexical);
                    if(i.declared && i.declared->kind==BindingKind::TypeAlias && !i.initializer)
                        type_alias(i.declared,d->location);
                    else if(i.initializer && i.initializer->kind==InitializerKind::Delete &&
                            i.initializer->expression) {
                        const auto* entity=function(i.declared);
                        const auto* reason=i.initializer->expression;
                        const auto* sig=entity && entity->type ? entity->type->canonical : nullptr;
                        bool valid=edition_>=26 && entity && entity->deleted && entity->deletion_diagnostic &&
                            !entity->member && !entity->templated && binding_identity(i.declared) &&
                            reason->kind==ExprKind::Literal &&
                            sig && sig->kind==TypeKind::Function && !sig->variadic &&
                            scalar(sig->element,true) && checked_type(sig->element);
                        if(valid) for(uint32_t j=0;j<sig->param_count;++j)
                            valid=scalar(sig->params[j]) && checked_type(sig->params[j]) && valid;
                        if(!valid)unknown(d->location,"deleted-reason declaration has no proved inert scalar identity");
                        else ++out_.edition_feature_checks;
                    } else if(i.declared && i.declared->entity && i.declared->entity->kind==EntityKind::Variable &&
                              static_cast<const VariableEntity*>(i.declared->entity)->is_thread_local)
                        tls_declaration(i.declared,i.initializer,d->location);
                    else if(i.initializer || !function(i.declared)) {
                        if(!algorithm_value(s,item.lexical)&&!access_variable(s,item.lexical)&&!tag_variable(s,item.lexical)&&!namespace_constant(s,i,item.lexical)&&!private_mask(s,i)&&
                           !table_declaration(s,i,item.lexical)&&!tiny_variable(s,item.lexical)&&
                           !expected_provider_layout_declaration(s,i,item.lexical))
                            unknown(d->location,"global object outside native scalar scope");
                    }
                    else if(!explicit_abi_supported(function(i.declared))&&!unused_terminator(s,i,item.lexical))
                        unknown(d->location,"explicit function ABI/interposition contract outside closed Native scope");
                }
                break;
            }
            case DeclKind::Template:case DeclKind::ConstrainedTemplate:{
                const auto& td=static_cast<const TemplateDecl&>(*d);
                if(!sh_declaration(td,item.lexical)&&!up_declaration(td,item.lexical)&&!exception_factory(td,item.lexical)&&!grouped_expected_storage_template(td,item.lexical)&&
                    !unexpected_enrolled_template(td,item.lexical)&&
                    !expected_provider_unexpected_template(td,item.lexical)&&
                    !expected_provider_primary_template(td,item.lexical)&&
                    !expected_provider_void_forward_template(td,item.lexical)&&
                    !fold_pattern(td,item.lexical)&&
                    !projection_specialization(td,item.lexical)&&
                    !callable_declaration(td,item.lexical)&&
                    !algorithm_declaration(td,item.lexical)&&
                    !access_declaration(td,item.lexical)&&
                    !dormant_concept(td,item.lexical)&&
                    !sequence_declaration(td,item.lexical)&&
                    !tag_template(td,item.lexical)&&
                    !callback_declaration(td,item.lexical)&&
                    !slot_template(td,item.lexical)&&
                    !alloc_declaration(td,item.lexical)&&
                    !opt_declaration(td,item.lexical)&&
                    !element_declaration(td,item.lexical)&&
                    !cursor_declaration(td,item.lexical)&&
                    !vec_declaration(td,item.lexical)&&
                    !string_operator_template(td,item.lexical)&&
                    !string_parse_template(td,item.lexical)&&
                    !wide_string_template(td,item.lexical)&&
                    !string_template(td,item.lexical)&&
                    !stream_template(td,item.lexical)&&
                    !stream_projection_definition(td,item.lexical)&&
                    !forwards_.declaration(td,item.lexical)&&
                    !unit_template(td,item.lexical)&&
                    !view_template(td,item.lexical)&&
                    !formatter_template(td,item.lexical)&&
                    !writer_template(td,item.lexical)&&
                    !decimal_template(td,item.lexical)&&
                    !binary_template(td,item.lexical)&&
                    !rounding_template(td,item.lexical)&&
                    !expansion_template(td,item.lexical)&&
                    !numeric_template(td,item.lexical)&&
                    !borrowed_range(td,item.lexical)&&
                    !invocation_declaration(td,item.lexical)&&
                    !unsigned_mapping(td,item.lexical)&&
                    !inert_shape_predicate(td,item.lexical)&&
                    !integral_guard_declaration(td,item.lexical)&&
                    !deleted_view(td,item.lexical)&&
                    !inert_function_template(td,item.lexical)&&
                    !lists_.declaration(td,item.lexical)&&
                    !range_.declaration(td,item.lexical)&&
                    !inert_template_record(td,item.lexical)&&
                    !record_guide(td,item.lexical)&&
                    !iterator_traits_declaration(td,item.lexical)&&
                    !inert_default_probe(td,item.lexical,previous))template_pattern(td,fresh_prototype);
                break;}
            case DeclKind::Alias:{const auto& a=static_cast<const AliasDecl&>(*d);
                if(!summaries_) {
                    fixed_storage_use(a,item.lexical);
                    if(!sequence_concrete_alias(a,item.lexical)&&
                       !formatter_alias(a,item.lexical)&&
                       !decimal_alias(a,item.lexical)&&
                       !wide_string_alias(a,item.lexical)&&
                       !string_alias(a,item.lexical)&&!stream_alias(a,item.lexical)&&!view_alias(a,item.lexical)&&!forwards_.policy_alias(a,item.lexical)&&!new_type_alias(a,item.lexical)&&
                       !alloc_alias(a,item.lexical)&&
                       !type_only_cv_result_alias(a)&&!type_only_remove_pointer_result_alias(a)&&
                       !expected_provider_declaration_alias(a,item.lexical))type_alias(a.declared,d->location);
                } else if(grouped_observation_&&(type_only_cv_result_alias(a)||type_only_remove_pointer_result_alias(a)))
                    ++grouped_observation_->inert_aliases;
                else if(!expected_provider_declaration_alias(a,item.lexical))type_alias(a.declared,d->location);
                break;}
            case DeclKind::StaticAssert:
                if(!string_layout_assertion(static_cast<const StaticAssertDecl&>(*d),item.lexical)&&
                   !position_assertion(static_cast<const StaticAssertDecl&>(*d),item.lexical)&&
                   !sc_assertion(static_cast<const StaticAssertDecl&>(*d),item.lexical)&&
                   !expected_provider_identity_assertion(static_cast<const StaticAssertDecl&>(*d),item.lexical)&&
                   !projection_assertion(static_cast<const StaticAssertDecl&>(*d),item.lexical)&&
                   !float_assertion(static_cast<const StaticAssertDecl&>(*d),item.lexical)&&
                   !abi_constant_assertion(static_cast<const StaticAssertDecl&>(*d),item.lexical))
                    unknown(d->location,"declaration outside native scalar scope");
                break;
            case DeclKind::UsingDirective:
                if(pending.empty()||pending.back().lexical!=item.lexical||
                   !enum_import(static_cast<const UsingDecl&>(*d),item.lexical,pending.back().declaration))
                    unknown(d->location,"namespace directive outside checked parameter lookup");
                else if(parser_forward_.enabled) {
                    if(parser_forward_.imported)unknown(d->location,"duplicate forwarding import");
                    parser_forward_.imported=static_cast<const SimpleDecl*>(pending.back().declaration);
                }
                break;
            case DeclKind::SpecialMember:
                if(!interfaces_.adapter_definition(static_cast<const SpecialMemberDecl&>(*d),item.lexical))
                    unknown(d->location,"out-of-line special member outside checked exception adapters");
                break;
            case DeclKind::NamespaceAlias:namespace_alias(static_cast<const NamespaceAliasDecl&>(*d));break;
            case DeclKind::UsingDeclaration:using_declaration(static_cast<const UsingDecl&>(*d));break;
            case DeclKind::Empty:break;
            default:unknown(d->location,"declaration outside native scalar scope");break;
            }
        }
    }
    // Sufficient structural return-coverage proof for this slice. We
    // deliberately decline more complex path/termination arguments rather
    // than infer safety from an arbitrary trailing CFG block.
    bool guaranteed_return(const Stmt* root) {
        std::vector<const Stmt*> pending{root};
        while(!pending.empty()) {
            const auto* s=pending.back();pending.pop_back();
            if(!s || !step(s->location))return false;
            switch(s->kind) {
            case StmtKind::Return:break;
            case StmtKind::Compound:{
                const auto& block=static_cast<const CompoundStmt&>(*s);
                if(block.items.empty())return false;
                pending.push_back(block.items[block.items.size-1]);break;
            }
            case StmtKind::If:{
                const auto& branch=static_cast<const IfStmt&>(*s);
                if(branch.consteval_kind!=IfStmt::Consteval::None) {
                    const auto* runtime=branch.consteval_kind==IfStmt::Consteval::Positive ? RuntimeElse(branch) : RuntimeThen(branch);
                    pending.push_back(runtime);
                } else {
                    pending.push_back(branch.else_branch);pending.push_back(branch.then_branch);
                }
                break;
            }
            default:return false;
            }
        }
        return true;
    }
    bool global_main(const FunctionEntity* function) {
        return function->owner && function->owner->kind==ScopeKind::Namespace &&
               !function->owner->parent && function->name &&
               std::string_view(function->name->spelling,function->name->length)=="main";
    }
    void deny_cycles() {
        std::unordered_map<const FunctionEntity*,std::size_t> incoming;
        std::unordered_map<const FunctionEntity*,std::vector<const FunctionEntity*>> targets;
        for(auto* f:order_)incoming[f]=0;
        for(const auto& e:edges_){++incoming[e.to];targets[e.from].push_back(e.to);}
        // Record a single effect-free enum test with no source calls to
        // this inline function. Every statement was checked above. The
        // driver must independently prove that no symbol was requested,
        // and that this exact expression is the sole matching candidate.
        if(!summaries_)for(auto& p:out_.enum_parameters) {
            const auto* f=p.function;
            if(!f->is_inline||f->used||f->definition_demanded||f->internal_linkage||f->denotes||
               !f->body||!f->body->body||!incoming.contains(f)||incoming.at(f)!=0||
               f->body->body->items.size!=1)continue;
            const auto* stmt=f->body->body->items[0];
            if(!stmt||stmt->kind!=StmtKind::Return)continue;
            const auto* e=bare(static_cast<const ValueStmt*>(stmt)->value);
            if(!e||e->kind!=ExprKind::Binary||!e->facts||!plain_prvalue(e))continue;
            const auto& op=static_cast<const BinaryExpr&>(*e);
            if((op.op==TokenKind::OP_EQ||op.op==TokenKind::OP_NE||op.op==TokenKind::OP_LE)&&
               named(op.left)==p.parameter&&enumerator_value(op.right)&&
               same_type(p.parameter->type,arithmetic_operand_type(op.right)))p.undemanded_test=e;
        }
        std::vector<const FunctionEntity*> work;
        for(auto* f:order_)if(incoming[f]==0)work.push_back(f);
        while(!work.empty()){
            auto* f=work.back();work.pop_back();
            for(auto* to:targets[f])if(--incoming[to]==0)work.push_back(to);
        }
        for(const auto& e:edges_)if(incoming[e.from] && incoming[e.to]){
            unknown(e.loc,"recursive call graph outside native scalar scope");break;
        }
    }
    // The typed whole-source plan, all actual declaration reconciliations,
    // and the independently audited live semantic demand closure must all
    // agree before the existing specialized body checker can cover a group
    // provider. Do not turn a generic scalar refusal into acceptance.
    void prepare_grouped_provider_runtime() {
        if(!summaries_||!grouped_observation_||!grouped_expected_||!grouped_expected_->provider)return;
        auto& role=grouped_observation_->provider_source;
        role.status=NativeStrictGroupedSourceStatus::Refused;
        role.failure="provider-declarations-refused";
        if(exhausted_||!out_.findings.empty())return;
        role.failure="provider-declarations-incomplete";
        if(!expected_provider_primary_[0]||!expected_provider_primary_[1]||
           !expected_provider_unexpected_||!expected_provider_layout_object_||
           !expected_provider_task_alias_||!expected_provider_result_alias_||
           !expected_provider_alias_prototypes_[0]||!expected_provider_alias_prototypes_[1]||
           grouped_observation_->enum_declarations!=1||grouped_observation_->enumerators!=2||
           grouped_observation_->record_declarations!=1||grouped_observation_->record_fields!=2||
           grouped_observation_->provider_storage_declarations!=1||grouped_observation_->provider_storage_members!=2||
           out_.expected_provider_unexpected_primaries!=1||out_.expected_provider_unexpected_guides!=1||
           out_.expected_provider_unexpected_selections!=2||out_.expected_provider_primary_declarations!=1||
           out_.expected_provider_primary_constraints!=2||out_.expected_provider_void_forward_observed!=1||
           out_.expected_provider_void_forward_declarations!=1||out_.expected_provider_declaration_aliases!=2||
           out_.expected_provider_alias_prototypes!=2||out_.expected_provider_identity_assertions!=1||
           out_.expected_provider_layout_objects!=1||out_.expected_provider_layout_queries!=6||
           !(expected_provider_plan_==grouped_expected_->provider_plan))return;
        const auto runtime=observe_grouped_expected_runtime(graph_,analyzer_,order_,&expected_provider_plan_,nullptr);
        role.definitions=runtime.source_definitions;role.roles=runtime.roles;role.external_providers=runtime.external_providers;
        role.root_demands=runtime.root_demands;role.member_demands=runtime.member_demands;
        role.distinct_demands=runtime.distinct_demands;role.lists=runtime.lists;role.guard_trap_edges=runtime.guard_trap_edges;
        role.demand_observed=runtime.observed();
        if(!runtime.observed()) {
            role.failure=runtime.error?runtime.error:"provider-runtime-demand-refused";
            unknown(grouped_expected_->location,role.failure);
            return;
        }
        grouped_provider_runtime_ready_=true;
        role.failure="provider-body-reconciliation";
    }
    void finish_grouped_provider_runtime() {
        if(!grouped_provider_runtime_ready_)return;
        auto& role=grouped_observation_->provider_source;
        if(exhausted_||!out_.findings.empty()||expected_provider_function_mask_!=7||
           out_.expected_provider_source_functions!=3||out_.expected_provider_source_returns!=3||
           out_.expected_provider_source_errors!=2||out_.expected_provider_source_values!=1||
           order_.size()!=3||definitions_.size()!=3)return;
        role.functions=out_.expected_provider_source_functions;role.returns=out_.expected_provider_source_returns;
        role.errors=out_.expected_provider_source_errors;role.values=out_.expected_provider_source_values;
        role.status=NativeStrictGroupedSourceStatus::VerifiedPending;role.failure=nullptr;
        const auto before=out_.findings.size();
        unknown(grouped_expected_->location,"grouped expected provider whole-source role verified; physical, ABI, initialization and full Program proof remain unsupported");
        role.mark_pending(NativeStrictGroupedProviderPending::WholeRole,before,out_.findings.size());
        if(grouped_candidate_)
            grouped_candidate_->provider={expected_provider_plan_,expected_provider_layout_object_,
                expected_provider_layout_values_,expected_provider_layout_location_};
    }
    void prepare_grouped_caller_runtime() {
        if(!summaries_||!grouped_observation_||!grouped_expected_||grouped_expected_->provider)return;
        auto& role=grouped_observation_->caller_source;
        role.status=NativeStrictGroupedSourceStatus::Refused;role.failure="caller-declarations-refused";
        if(exhausted_||!out_.findings.empty())return;
        role.failure="caller-declarations-incomplete";
        if(!expected_provider_primary_[0]||!expected_provider_primary_[1]||!expected_caller_unexpected_primary_||
           !expected_provider_task_alias_||!expected_provider_result_alias_||
           !expected_provider_alias_prototypes_[0]||!expected_provider_alias_prototypes_[1]||
           grouped_observation_->enum_declarations!=1||grouped_observation_->enumerators!=2||
           grouped_observation_->record_declarations!=1||grouped_observation_->record_fields!=2||
           grouped_observation_->caller_storage_declarations!=1||grouped_observation_->caller_storage_members!=2||
           out_.expected_provider_unexpected_primaries!=1||out_.expected_provider_unexpected_guides!=1||
           out_.expected_provider_unexpected_selections||out_.expected_provider_primary_declarations!=1||
           out_.expected_provider_primary_constraints!=2||out_.expected_provider_void_forward_observed!=1||
           out_.expected_provider_void_forward_declarations!=1||out_.expected_provider_declaration_aliases!=2||
           out_.expected_provider_alias_prototypes!=2)return;
        const auto runtime=observe_grouped_expected_runtime(graph_,analyzer_,order_,nullptr,&grouped_expected_->caller_plan);
        role.definitions=runtime.source_definitions;role.roles=runtime.roles;role.external_providers=runtime.external_providers;
        role.root_demands=runtime.root_demands;role.member_demands=runtime.member_demands;role.distinct_demands=runtime.distinct_demands;
        role.lists=runtime.lists;role.guard_trap_edges=runtime.guard_trap_edges;role.demand_observed=runtime.observed();
        if(!runtime.observed()) {
            role.failure=runtime.error?runtime.error:"caller-runtime-demand-refused";
            unknown(grouped_expected_->location,role.failure);return;
        }
        grouped_caller_runtime_ready_=true;role.failure="caller-body-reconciliation";
    }
    bool grouped_caller_function_source(const FunctionEntity* f,const Definition& d) {
        if(!grouped_caller_runtime_ready_||grouped_caller_body_checked_||!f||!global_main(f)||
           order_.size()!=1||definitions_.size()!=1||f!=order_[0]||
           f->owner!=graph_.global||!f->defined||f->member||f->templated||f->instantiated||
           f->is_consteval||f->is_constexpr||f->deleted||f->internal_linkage||!f->scope||f->scope->entity!=f||
           !f->body||d.body!=f->body||!f->body->body||f->body->body->items.size!=9||
           !f->type||!f->type->canonical)return false;
        const auto* sig=f->type->canonical;
        if(sig->kind!=TypeKind::Function||sig->param_count||sig->variadic||
           !expected_provider_int32(sig->element)||!checked_type(sig))return false;
        const auto& rows=grouped_expected_->caller_plan.reads;
        unsigned owners=0;
        for(const auto& row:rows) {
            if(row.function!=f||row.lexical_ordinal>=4||!row.owner||!row.leaf||
               !row.lexical_initializer||!row.lexical_scope||row.lexical_scope->parent!=f->scope)return false;
            owners|=1u<<row.lexical_ordinal;
        }
        if(owners!=15)return false;
        // Existing exact whole ProjectionPlan checked all nine actual body
        // statements, lexical owner/guard associations and selected read
        // leaves; the independent live demand audit covered selected calls.
        grouped_caller_body_checked_=true;return true;
    }
    void finish_grouped_caller_runtime() {
        if(!grouped_caller_runtime_ready_)return;
        auto& role=grouped_observation_->caller_source;
        if(exhausted_||!out_.findings.empty()||!grouped_caller_body_checked_||order_.size()!=1||definitions_.size()!=1)return;
        const auto& reads=grouped_expected_->caller_plan.reads;
        unsigned seen=0;
        for(const auto& row:reads) {
            const auto bit=1u<<row.lexical_ordinal;
            if(!(seen&bit)){seen|=bit;++role.owners;}
        }
        role.functions=order_.size();role.guards=(order_[0]->body->body->items.size-1)/2;
        role.reads=reads.size();role.returns=role.guards+1;
        role.status=NativeStrictGroupedSourceStatus::VerifiedPending;role.failure=nullptr;
        const auto before=out_.findings.size();
        unknown(grouped_expected_->location,"grouped expected caller whole-source role verified; physical, ABI, initialization and full Program proof remain unsupported");
        role.mark_pending(NativeStrictGroupedCallerPending::WholeRole,before,out_.findings.size());
    }
public:
    explicit Check(const SemanticGraph& graph,unsigned edition,Analyzer& analyzer,const NativeStrictSummarySet* summaries,
        const NativeAllocationRoleSource* allocation_role,const NativeStrictUnexpectedPlan* unexpected=nullptr,bool observe_lowir=false,
        const NativeStrictExpectedProviderSource* expected_provider_witness=nullptr,
        const GroupedExpectedDeclarationWitness* grouped_expected=nullptr,
        NativeStrictGroupedDeclarationObservation* grouped_observation=nullptr,NativeStrictGroupedCandidateSource* grouped_candidate=nullptr)
        :graph_(graph),edition_(edition),analyzer_(analyzer),summaries_(summaries),
         grouped_expected_(grouped_expected),grouped_observation_(grouped_observation),grouped_candidate_(grouped_candidate),allocation_role_(allocation_role),
         unexpected_enrolled_(unexpected),unexpected_observe_lowir_(observe_lowir),
         expected_provider_witness_(expected_provider_witness){}
    NativeStrictScopeResult run(const TranslationUnit& tree,uint32_t builtin_begin,uint32_t builtin_end,
                                bool forwarding=false) {
        parser_forward_.enabled=forwarding;
        builtin_begin_=builtin_begin;builtin_end_=builtin_end;
        // Independent origin and exact selected consumption evidence.
        // No runtime declaration admission follows from any row.
        for(const auto& x:graph_.expected_primary_constraint_observations.rows()) {
            if(!x.owner)continue;
            ++out_.expected_primary_constraint_observations;
            if(x.ordinal)++out_.expected_primary_constraint_error_sites;
            else ++out_.expected_primary_constraint_value_sites;
            out_.expected_primary_constraint_complete_suffixes+=x.complete_suffix;
            out_.expected_primary_constraint_new_demands+=x.new_demands;
            out_.expected_primary_constraint_consumed+=x.consumed;
            out_.expected_primary_constraint_remaining+=x.new_demands-x.consumed;
            if(x.ordinal)out_.expected_primary_constraint_error_consumed+=x.consumed;
            else out_.expected_primary_constraint_value_consumed+=x.consumed;
            out_.expected_primary_constraint_prior_demands+=x.prior_demands;
            out_.expected_primary_constraint_prior_storage_reads+=x.prior_storage_read;
            for(const auto* v:x.suffix) {
                if(v==x.selected) {
                    ++out_.expected_primary_constraint_new_selected;
                    if(x.ordinal)++out_.expected_primary_constraint_error_new_selected;
                    else ++out_.expected_primary_constraint_value_new_selected;
                }else ++out_.expected_primary_constraint_new_other;
            }
            bool final=false;for(const auto* v:analyzer_.demanded_variables())if(v==x.selected)final=true;
            out_.expected_primary_constraint_final_demands+=final;
            out_.expected_primary_constraint_final_storage_reads+=analyzer_.read_through_storage(x.selected);
            if(x.ordinal)out_.expected_primary_constraint_error_final_demands+=final;
            else out_.expected_primary_constraint_value_final_demands+=final;
        }
        // Exact observed value demand consumption is not a runtime
        // declaration/body permission; any retained demand is refused.
        for(const auto& x:graph_.unexpected_constraint_observations.rows()) {
            if(!x.owner)continue;
            ++out_.unexpected_constraint_observations;
            out_.unexpected_constraint_complete_suffixes+=x.complete_suffix;
            out_.unexpected_constraint_new_demands+=x.new_demands;
            out_.unexpected_constraint_consumed+=x.consumed;
            out_.unexpected_constraint_remaining+=x.new_demands-x.consumed;
            out_.unexpected_constraint_prior_demands+=x.prior_demands;
            out_.unexpected_constraint_prior_storage_reads+=x.prior_storage_read;
            for(const auto* v:x.suffix) {
                if(v==x.selected)++out_.unexpected_constraint_new_selected;
                else ++out_.unexpected_constraint_new_other;
            }
            bool final=false;
            for(const auto* v:analyzer_.demanded_variables())if(v==x.selected)final=true;
            out_.unexpected_constraint_final_demands+=final;
            out_.unexpected_constraint_final_storage_reads+=analyzer_.read_through_storage(x.selected);
            if(x.prior_expected_primary) {
                const auto* prior=graph_.expected_primary_constraint_observations.find(x.prior_expected_primary);
                if(prior&&prior->selected==x.selected&&prior->alternative==x.alternative&&prior->argument==x.argument) {
                    ++out_.expected_primary_constraint_linked_unexpected_prior;
                    if(prior->ordinal)++out_.expected_primary_constraint_linked_unexpected_error;
                }
            }
            if(!x.complete_suffix||x.new_demands!=x.consumed||x.prior_demands||final||
               analyzer_.read_through_storage(x.selected))
                unknown(x.concrete->location,"unexpected constraint retains actual static storage demand");
        }
        prepare_expected_provider_unexpected(tree);
        collect(tree);
        finish_class_completions();
        if(expected_provider_unexpected_&&(out_.expected_provider_unexpected_primaries!=1||
           out_.expected_provider_unexpected_guides!=1||out_.expected_provider_unexpected_selections!=2))
            unknown(UINT32_MAX,"expected provider unexpected declaration reconciliation failed");
        if(expected_caller_unexpected_primary_&&(out_.expected_provider_unexpected_primaries!=1||
           out_.expected_provider_unexpected_guides!=1||out_.expected_provider_unexpected_selections))
            unknown(UINT32_MAX,"expected caller inert unexpected declaration reconciliation failed");
        if(expected_provider_primary_[0]&&(out_.expected_provider_primary_declarations!=1||
           out_.expected_provider_primary_constraints!=2))
            unknown(UINT32_MAX,"expected provider primary declaration reconciliation failed");
        if(out_.expected_provider_void_forward_declarations==1&&
           (out_.expected_provider_declaration_aliases!=2||out_.expected_provider_alias_prototypes!=2||
            !expected_provider_task_alias_||!expected_provider_result_alias_||
            !expected_provider_alias_prototypes_[0]||!expected_provider_alias_prototypes_[1]))
            unknown(UINT32_MAX,"expected provider declaration-only aliases/prototypes reconciliation failed");
        observe_unexpected_local_source();
        if(allocation_role_) {
            if(summaries_||allocation_declarations_!=1||release_declarations_!=1||
               !allocation_provider_||!release_provider_)
                unknown(UINT32_MAX,"provisional allocation requires exact unique pinned selected role declarations");
            else out_.provisional_allocation_role_declarations=2;
        }
        prepare_grouped_provider_runtime();
        prepare_grouped_caller_runtime();
        if(!audit_table())
            unknown(UINT32_MAX,"external table access has no closed dormant lookup proof");
        if(!string_graph())unknown(UINT32_MAX,"unmatched owning string body graph");
        if(!prepare_parser())
            unknown(UINT32_MAX,"counted text matcher is not closed");
        if(!parser_prepare_forward())unknown(UINT32_MAX,"forwarded reference arguments or parser import differ");
        if(!prepare_inline_closure())
            unknown(UINT32_MAX,"inline storage has an external, unbounded or unresolved demand");
        if(!prepare_view_closure())
            unknown(UINT32_MAX,"view specialization outside a closed, non-emitted body graph");
        prepare_integral_graph();
        prepare_selectors();
        prepare_byte_graph();
        for(std::size_t index=0;index<order_.size();++index) {
            if(exhausted_)break;
            const auto* f=order_[index];
            if(selectors_.contains(f)||inline_closure_.contains(f))continue;
            function_=f;locals_.clear();active_unions_.clear();wide_record_read_operands_.clear();owner_loans_.clear();arithmetic_in_function_=false;borrow_parameters_.clear();mutable_bool_parameter_=nullptr;array_view_parameter_=nullptr;enum_parameter_=nullptr;scopes_.clear();
            loops_.clear();active_loops_.clear();active_indices_.clear();
            loop_work_remaining_=loop_work_limit;loop_multiplier_=1;
            const auto* type=f->type->canonical;result_=type->element;
            // Copy the small descriptor: visiting calls can append to the
            // worklist and rehash the Entity-keyed definitions map.
            const auto definition=definitions_.at(f);
            const auto before=out_.findings.size();
            ++out_.functions;
            ++out_.runtime_function_checks;
            // A written noexcept contract is not a proof of its body.
            // This observes only an already-resolved concrete semantic
            // exception specification; the whole body and all selected
            // runtime callees below still need independent safety checks.
            if(f->exception_spec) {
                if(f->noexcept_pending || graph_.throw_specification(f))
                    unknown(definition.loc,"function exception specification is not a checked concrete Native contract");
                else if(f->nothrow)++out_.noexcept_function_checks;
            }
            out_.checked_functions.push_back(f);
            if(parser_active_&&(f==parser_.parse||f==parser_.matches))continue;
            if(parser_forward_.active&&f==parser_forward_.forward)continue;
            if(static_scalar_members_.contains(f)) {
                out_.checked_static_members.push_back(f);++out_.static_member_body_checks;
            }
            if(!explicit_abi_supported(f))
                unknown(definition.loc,"explicit function ABI/interposition contract outside closed Native scope");
            if(f->instantiated)++out_.template_instance_checks;
            if(f->explicit_specialization)++out_.specialization_checks;
            if((!summaries_||grouped_provider_runtime_ready_)&&out_.findings.empty()&&expected_provider_function_source(f,definition)) {
                // Exact independent whole-body source checker covers this
                // one actual Return. No runtime/ABI or machine permission:
                // required source-pending and physical data findings below.
                continue;
            }
            if(out_.findings.empty()&&grouped_caller_function_source(f,definition))continue;
            if(out_.bytes.record) {
                if(!byte_body(f,definition))
                    unknown(definition.loc,"byte record graph lacks a complete typed source body");
                continue;
            }
            if(out_.integral.record&&!f->is_inline) {
                if(!integral_body(f,definition))
                    unknown(definition.loc,"integral graph lacks a complete typed body and exclusive output proof");
                continue;
            }
            if(!summaries_&&!pair_records_.empty()&&type->param_count) {
                if(const auto* cls=pair_record(type->params[0])) {
                    if(!pair_body(f,definition,cls))
                        unknown(definition.loc,"by-value record body lacks closed parameter, field, call or return proof");
                    else out_.checked_pair_functions.push_back(f);
                    continue;
                }
            }
            const auto admitted_value=[&](const Type* t,bool allow_void=false) {
                return scalar(t,allow_void)||(!summaries_&&!f->is_constexpr&&!f->is_consteval&&!f->instantiated&&(wide_unsigned(t)||wide_signed(t)));
            };
            if(!admitted_value(result_,true) || wide_signed(result_) || !checked_type(result_) || type->variadic)
                unknown(definition.loc,"function result/arity outside native scalar scope");
            bool has_borrow=false;
            const bool mutable_bool=mutable_bool_signature(f,type);
            const bool array_view=readonly_array_signature(f,type);
            const bool enum_value=enum_signature(f,type);
            if(enum_value)check_enum_parameter(f,type,definition.loc);
            for(uint32_t i=0;i<type->param_count;++i) {
                if((mutable_bool||array_view||enum_value)&&i==0)continue;
                if(readonly_reference(type->params[i]))has_borrow=true;
                else if(!admitted_value(type->params[i]) || !checked_type(type->params[i]))
                    unknown(definition.loc,"parameter outside native scalar scope");
            }
            if(allocation_role_&&allocation_provider_&&release_provider_&&out_.findings.size()==before) {
                const auto proof=check_native_allocation_source(graph_,f,*definition.body,allocation_provider_,release_provider_);
                if(proof.function) {
                    if(out_.provisional_allocation.function)
                        unknown(definition.loc,"provisional allocation permits one exact lexical lifecycle");
                    else out_.provisional_allocation=proof;
                    // The actual exact specialized checker covers every
                    // statement and expression of this body. All other
                    // bodies retain ordinary Strict checks below.
                    continue;
                }
            }
            if(has_borrow)check_borrow_parameters(f,type,definition.loc);
            if(mutable_bool)check_mutable_bool_parameter(f,type,definition.loc);
            if(array_view)check_array_view_parameter(f,type,definition.loc);
            body(definition.body->body);
            if(result_ && !IsVoid(result_) && !global_main(f) &&
               !guaranteed_return(definition.body->body))
                unknown(definition.loc,"nonvoid function return coverage not proved in native scalar scope");
            if(has_borrow && !borrow_parameters_.empty() && !exhausted_ &&
               out_.findings.size()==before && scalar(result_,true))
                ++out_.borrow_summary_functions;
        }
        for(const auto& tls:out_.checked_tls)if(!tls.reads&&!tls.writes)
            unknown(UINT32_MAX,"private TLS declaration lacks a direct checked access");
        check_inert_demands();
        if(!parser_finish())unknown(UINT32_MAX,"counted text parser is not a closed read-only unit");
        if(!parser_finish_forward())unknown(UINT32_MAX,"parser forwarding graph is not closed");
        if((parser_forward_.active||parser_active_)&&!parser_interface())
            unknown(UINT32_MAX,"incomplete counted text reference interface");
        if(!complete_tiny_objects())unknown(UINT32_MAX,"constant object has an unresolved construction or comparison");
        if(!audit_terminators())
            unknown(UINT32_MAX,"termination hook demand requires an interposition and runtime proof");
        if(out_.findings.empty()&&!audit_exception_handle())
            unknown(UINT32_MAX,"incomplete or externally demanded exception handle requires a lifetime proof");
        if(out_.findings.empty()&&!sc_complete())
            unknown(UINT32_MAX,"unconfirmed shared control, atomic or callback demand");
        if(out_.findings.empty()&&!sh_complete())
            unknown(UINT32_MAX,"incomplete shared control or dependent ownership request");
        if(out_.findings.empty()&&!up_complete())
            unknown(UINT32_MAX,"unconfirmed unique owner declaration, instantiation or lifetime demand");
        if(out_.findings.empty()&&!opt_complete())unknown(UINT32_MAX,"engaged owner requires independent storage and lifetime proof");
        if(out_.findings.empty()&&!alloc_complete())unknown(UINT32_MAX,"unproved allocation or incomplete allocator declaration family");
        if(out_.findings.empty()&&!complete_slot())unknown(UINT32_MAX,"inline storage demand or incomplete declaration-only slot");
        if(!audit_dormant_predicates())
            unknown(UINT32_MAX,"classification predicate has external demand without a runtime proof");
        finish_byte_graph();
        deny_cycles();
        finish_grouped_provider_runtime();
        finish_grouped_caller_runtime();
        if(unexpected_enrolled_) {
            if(out_.unexpected_local_plans.size()!=1||
               !(out_.unexpected_local_plans[0]==*unexpected_enrolled_)||
               out_.unexpected_source_rule_primaries!=1||out_.unexpected_source_rule_guides!=1||
               out_.unexpected_source_rule_aliases!=2||unexpected_alias_mask_!=3||
               out_.unexpected_source_rule_owners!=1||out_.unexpected_source_rule_reads!=2||unexpected_read_mask_!=3)
                unknown(UINT32_MAX,"unexpected local source rule reconciliation failed");
            // Only the explicitly selected internal driver witness may
            // advance a fully reconciled source without findings. This is
            // never final admission; the driver must stop before machine.
            if(unexpected_observe_lowir_&&out_.findings.empty())out_.unexpected_lowir_pending=true;
            else unknown(unexpected_enrolled_->initializer->location,
                "unexpected local source rules checked; physical and ABI proof remain unsupported");
        }
        // Only a fresh explicitly selected source observation may carry
        // these actual obligations as pending instead of creating the
        // diagnostic here. All ordinary source findings remain unchanged.
        if(!summaries_&&expected_provider_function_mask_==7&&out_.findings.empty()&&
           out_.expected_provider_source_functions==3&&out_.expected_provider_source_returns==3&&
           out_.expected_provider_source_errors==2&&out_.expected_provider_source_values==1&&
           out_.expected_provider_layout_objects==1&&out_.expected_provider_layout_queries==6&&expected_provider_layout_object_)
            out_.expected_provider_source={expected_provider_plan_,expected_provider_layout_object_,
                expected_provider_layout_values_,expected_provider_layout_location_};
        const bool provider_witness=expected_provider_witness_&&out_.expected_provider_source.layout&&
            out_.expected_provider_source==*expected_provider_witness_;
        uint8_t provider_pending_mask=0;
        if(expected_provider_layout_object_&&!provider_witness) {
            const auto before=out_.findings.size();
            unknown(expected_provider_layout_location_,"expected provider layout object source checked; physical data/ABI proof remains unsupported");
            if(grouped_observation_)
                grouped_observation_->provider_source.mark_pending(NativeStrictGroupedProviderPending::Layout,before,out_.findings.size());
        }
        if(allocation_role_&&!out_.provisional_allocation.function)
            unknown(UINT32_MAX,"no complete provisional allocation source transaction");
        // Independent actual per-TU source enrollment: no diagnostic
        // deletion, type admission, cross-TU summary or physical permission.
        // The same pointer-identity checker supplies requested ordinary
        // typed facts, but Strict never consumes those JSON rows.
        if(!summaries_&&!graph_.expected_primary_constraint_observations.rows().empty()) {
            NativeExpectedPointerVisitor observer(graph_,builtin_begin_,builtin_end_);
            const auto walked=WalkEditorFacts(tree,observer,{131072});
            if(!walked.complete||observer.truncated())
                unknown(UINT32_MAX,"expected source observation incomplete");
            else {
                for(const auto& row:observer.returns()) {
                    ++out_.expected_return_source_rows;
                    if(!row.constructor_body||!row.outer_ctor||!row.active_member||!row.source_parameter) {
                        unknown(row.point,"expected return source enrollment not established");continue;
                    }
                    ++out_.expected_return_source_enrollments;
                    if(row.error)++out_.expected_return_source_errors;
                    else ++out_.expected_return_source_values;
                    ++out_.expected_source_pending;
                    bool pending=false;
                    if(provider_witness)for(unsigned i=0;i<expected_provider_plan_.returns.size();++i) {
                        const auto& p=expected_provider_plan_.returns[i];const uint8_t bit=uint8_t(1u<<i);
                        if(p.statement&&p.statement->location==row.point&&row.expected_class==p.result&&
                           row.outer_ctor==p.outer&&row.error==bool(p.enumerator)&&!(provider_pending_mask&bit)) {
                            provider_pending_mask|=bit;pending=true;break;
                        }
                    }
                    if(!pending)unknown(row.point,"expected return source enrolled; lifetime, physical and ABI proof remain unsupported");
                }
                for(const auto& row:observer.callers()) {
                    ++out_.expected_caller_source_rows;
                    if(!row.verified||!row.destination||!row.callee||!row.active_getter||!row.active_member) {
                        unknown(row.point,"expected caller source enrollment not established");continue;
                    }
                    ++out_.expected_caller_source_enrollments;
                    out_.expected_caller_source_reads+=row.read_count;
                    ++out_.expected_source_pending;
                    unknown(row.point,"expected caller source enrolled; lifetime, physical and ABI proof remain unsupported");
                }
            }
        }
        if(!summaries_&&expected_provider_function_mask_&&
           (expected_provider_function_mask_!=7||out_.expected_provider_source_functions!=3||
            out_.expected_provider_source_returns!=3||out_.expected_provider_source_errors!=2||
            out_.expected_provider_source_values!=1||out_.expected_return_source_enrollments!=3||
            out_.expected_source_pending!=3||out_.expected_provider_layout_objects!=1||!expected_provider_layout_object_))
            unknown(UINT32_MAX,"expected provider function source reconciliation failed");
        if(expected_provider_witness_) {
            if(provider_witness&&provider_pending_mask==7&&out_.findings.empty()&&
               out_.expected_source_pending==3&&out_.expected_return_source_enrollments==3&&
               out_.expected_caller_source_rows==0&&out_.functions==3)
                out_.expected_provider_lowir_pending=true;
            else unknown(UINT32_MAX,"expected provider pending source witness reconciliation failed");
        }
        if(out_.functions==0 && out_.findings.empty()) {
            // No source declarations survived preprocessing. A declaration
            // with no lowered definition is intentionally a different case.
            if(!summaries_&&!allocation_role_&&!grouped_expected_&&
               tree.declarations.size==out_.builtin_declarations_skipped)
                out_.empty_translation_unit=true;
            else unknown(UINT32_MAX,"no checked native scalar definitions");
        }
        return std::move(out_);
    }
};
}
bool MayObserveUnexpectedLocalSource(const syntax::TranslationUnit& tree,const SemanticGraph& graph) {
    // Cheap same-site shape filter, based only on actual selected type
    // identities. Unrelated ordinary units run no Strict source pass.
    const auto& observations=graph.unexpected_constraint_observations.rows();
    if(observations.size()!=1||!observations[0].owner||!observations[0].consumed)return false;
    for(const auto* d:tree.declarations) {
        if(!d||d->kind!=syntax::DeclKind::Function)continue;
        const auto& f=static_cast<const syntax::FunctionDecl&>(*d);
        if(!f.body.body||f.body.body->items.size!=5)continue;
        const auto* stmt=f.body.body->items[1];
        if(!stmt||stmt->kind!=syntax::StmtKind::Declaration)continue;
        const auto* local=static_cast<const syntax::DeclarationStmt*>(stmt)->declaration;
        if(!local||local->kind!=syntax::DeclKind::Simple)continue;
        const auto& decl=static_cast<const syntax::SimpleDecl&>(*local);
        if(decl.declarators.size!=1||!decl.declarators[0].declared)continue;
        const auto* e=decl.declarators[0].declared->entity;
        if(e&&e->kind==EntityKind::Variable&&e->type&&e->type->cv==kConst&&
           ClassOf(e->type)==observations[0].owner)return true;
    }
    return false;
}
NativeStrictScopeResult CheckNativeStrictScope(const syntax::TranslationUnit& tree,uint32_t builtin_begin,uint32_t builtin_end,const SemanticGraph& graph,unsigned edition,Analyzer& analyzer,const NativeStrictSummarySet* summaries,const NativeAllocationRoleSource* allocation_role,bool byte_pipeline,bool parser_forward) {
    auto result=Check(graph,edition,analyzer,summaries,allocation_role).run(tree,builtin_begin,builtin_end,
        byte_pipeline&&parser_forward);
    if(parser_forward&&(!byte_pipeline||!result.parser_forward.forward)&&result.findings.empty())
        result.findings.push_back({"CXN0001","missing parser forward proof",UINT32_MAX,true});
    if(result.parser.parse&&!byte_pipeline&&result.findings.empty())
        result.findings.push_back({"CXN0001","counted parser source checked; physical proof required",UINT32_MAX,true});
    if(result.bytes.record&&!byte_pipeline&&result.findings.empty())
        result.findings.push_back({"CXN0001","byte record source checked; physical proof required",UINT32_MAX,true});
    return result;
}
NativeStrictScopeResult CheckNativeStrictGroupedDeclarations(const syntax::TranslationUnit& tree,
    uint32_t builtin_begin,uint32_t builtin_end,const SemanticGraph& graph,unsigned edition,Analyzer& analyzer,
    const NativeStrictSummarySet& summaries,NativeStrictGroupedDeclarationObservation& observation,NativeStrictGroupedCandidateSource* candidate) {
    observation={};if(candidate)*candidate={};
    const auto witness=grouped_expected_declaration_witness(tree,graph,analyzer,builtin_begin,builtin_end);
    const bool expected=witness.enumeration&&witness.record;
    if(expected) {
        if(witness.provider)++observation.provider_witnesses;else ++observation.caller_witnesses;
    }
    auto result=Check(graph,edition,analyzer,&summaries,nullptr,nullptr,false,nullptr,expected?&witness:nullptr,&observation,candidate)
        .run(tree,builtin_begin,builtin_end);
    if(witness.provider)observation.provider_unexpected_primaries=result.expected_provider_unexpected_primaries;else observation.caller_unexpected_primaries=result.expected_provider_unexpected_primaries;result.expected_provider_unexpected_primaries=0;
    if(witness.provider)observation.provider_unexpected_guides=result.expected_provider_unexpected_guides;else observation.caller_unexpected_guides=result.expected_provider_unexpected_guides;result.expected_provider_unexpected_guides=0;
    if(witness.provider)observation.provider_unexpected_selections=result.expected_provider_unexpected_selections;else observation.caller_unexpected_selections=result.expected_provider_unexpected_selections;result.expected_provider_unexpected_selections=0;
    if(witness.provider)observation.provider_primary_declarations=result.expected_provider_primary_declarations;else observation.caller_primary_declarations=result.expected_provider_primary_declarations;result.expected_provider_primary_declarations=0;
    if(witness.provider)observation.provider_primary_constraints=result.expected_provider_primary_constraints;else observation.caller_primary_constraints=result.expected_provider_primary_constraints;result.expected_provider_primary_constraints=0;
    if(witness.provider)observation.provider_void_forward_observed=result.expected_provider_void_forward_observed;else observation.caller_void_forward_observed=result.expected_provider_void_forward_observed;result.expected_provider_void_forward_observed=0;
    if(witness.provider)observation.provider_void_forward_declarations=result.expected_provider_void_forward_declarations;else observation.caller_void_forward_declarations=result.expected_provider_void_forward_declarations;result.expected_provider_void_forward_declarations=0;
    if(witness.provider)observation.provider_declaration_aliases=result.expected_provider_declaration_aliases;else observation.caller_declaration_aliases=result.expected_provider_declaration_aliases;result.expected_provider_declaration_aliases=0;
    if(witness.provider)observation.provider_alias_prototypes=result.expected_provider_alias_prototypes;else observation.caller_alias_prototypes=result.expected_provider_alias_prototypes;result.expected_provider_alias_prototypes=0;
    observation.provider_identity_assertions=result.expected_provider_identity_assertions;result.expected_provider_identity_assertions=0;
    observation.provider_layout_objects=result.expected_provider_layout_objects;result.expected_provider_layout_objects=0;
    observation.provider_layout_queries=result.expected_provider_layout_queries;result.expected_provider_layout_queries=0;
    // Never publish the old single-provider body/lowir counters or witness
    // on a grouped source-only observation.
    result.expected_provider_source_functions=0;result.expected_provider_source_returns=0;
    result.expected_provider_source_errors=0;result.expected_provider_source_values=0;
    if(expected) {
        const auto before=result.findings.size();
        result.findings.push_back({"CXN0001","grouped expected declaration-only observation; runtime and full Program proof remain unsupported",
            witness.location,true});
        observation.provider_source.mark_pending(NativeStrictGroupedProviderPending::ExpectedDeclarations,before,result.findings.size());
        observation.caller_source.mark_pending(NativeStrictGroupedCallerPending::ExpectedDeclarations,before,result.findings.size());
    }
    if(observation.independent_records||observation.inert_templates||observation.inert_aliases) {
        const auto before=result.findings.size();
        result.findings.push_back({"CXN0001","grouped inert declaration-only observation; runtime and full Program proof remain unsupported",
            UINT32_MAX,true});
        observation.provider_source.mark_pending(NativeStrictGroupedProviderPending::InertDeclarations,before,result.findings.size());
        observation.caller_source.mark_pending(NativeStrictGroupedCallerPending::InertDeclarations,before,result.findings.size());
    }
    if(candidate) {
        if(witness.provider&&observation.provider_source.pending_only(result.findings.size())&&candidate->provider.layout)
            candidate->provider_ready=true;
        else if(!witness.provider&&expected&&observation.caller_source.pending_only(result.findings.size())) {
            candidate->caller=witness.caller_plan;candidate->caller_ready=true;
        }else *candidate={};
    }
    return result;
}
NativeStrictScopeResult CheckNativeStrictUnexpectedSourceRules(const syntax::TranslationUnit& tree,
    uint32_t builtin_begin,uint32_t builtin_end,const SemanticGraph& graph,unsigned edition,Analyzer& analyzer,
    const NativeStrictUnexpectedPlan& exact,bool observe_lowir) {
    return Check(graph,edition,analyzer,nullptr,nullptr,&exact,observe_lowir).run(tree,builtin_begin,builtin_end);
}
NativeStrictScopeResult CheckNativeStrictExpectedProviderSourceRules(const syntax::TranslationUnit& tree,
    uint32_t builtin_begin,uint32_t builtin_end,const SemanticGraph& graph,unsigned edition,Analyzer& analyzer,
    const NativeStrictExpectedProviderSource& exact) {
    return Check(graph,edition,analyzer,nullptr,nullptr,nullptr,false,&exact).run(tree,builtin_begin,builtin_end);
}
}
