#include "sema/editor_facts_dump.h"

#include <cstdint>
#include <map>
#include <ostream>
#include <set>
#include <sstream>
#include <utility>
#include <vector>

#include "sema/editor_entities.h"
#include "sema/editor_location.h"
#include "sema/editor_type_identity.h"
#include "sema/editor_type_kind_name.hpp"
#include "sema/editor_type_attributes.hpp"
#include "sema/editor_type_spelling.h"
#include "sema/editor_exception_facts.h"
#include "sema/editor_walk.h"
#include "sema/expression_facts.h"
#include "sema/editor_lint_facts.h"
#include "sema/editor_result_contract.h"
#include "sema/editor_call_context.h"
#include "sema/editor_constraint_observations.h"
#include "gpu_compile/native_editor_scope_report.hpp"
#include "gpu_compile/type_shape_equal.hpp"
#include "sema/editor_lifetime_facts.h"
#include "sema/editor_reference_contract.h"
#include "sema/editor_inlay_facts.h"
#include "sema/editor_shadow.h"
#include "sema/semantic_graph.h"
#include "lex/identifier_table.h"
#include "preprocess/source/source_stack.h"

namespace sema {
namespace editor_dump_detail {

void WriteString(std::ostream& out, const std::string& value)
{
    static const char hex[] = "0123456789abcdef";
    out.put('"');
    for (unsigned char c : value) {
        switch (c) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (c < 0x20) {
                out << "\\u00";
                out.put(hex[c >> 4]);
                out.put(hex[c & 15]);
            } else {
                out.put(static_cast<char>(c));
            }
        }
    }
    out.put('"');
}

const Type* ExpectedType(const ExprFacts& facts)
{
    return facts.conversion ? facts.conversion->target : nullptr;
}

} // namespace editor_dump_detail
namespace {

class FactsCollector : public EditorWalkVisitor
{
public:
    std::vector<EditorObservation> observations;
    std::set<const syntax::Expr*> discardedCalls;
    std::map<const syntax::Expr*,EditorLocalReferenceReturn> danglingReturns;
    std::vector<EditorInlayObservation> inlayObservations;
    std::set<uint32_t> noexceptThrows;
    std::map<const syntax::Expr*, std::pair<const Type*, EditorExpectedContext>> contextualTypes;
    void contextual_type(const syntax::Expr& expr, const Type& type, EditorExpectedContext context) override {
        auto inserted=contextualTypes.emplace(&expr,std::make_pair(&type,context));
        if(!inserted.second && inserted.first->second.first!=&type) inserted.first->second.first=nullptr;
    }
    void escaping_noexcept_throw(uint32_t location) override { noexceptThrows.insert(location); }

    void return_statement(const syntax::ValueStmt& statement) override {
        auto result=ObserveEditorLocalReferenceReturn(statement);
        if(result.known()) danglingReturns.emplace(statement.value,result);
    }
    void deduced_binding(const Binding& binding,uint32_t location) override {
        if(binding.kind==BindingKind::Variable && !binding.dependent && binding.type)
            inlayObservations.push_back({EditorInlayKind::AutoDeclaration,location,&binding,nullptr});
    }

    void expression_statement(const syntax::ExpressionStmt& statement) override
    {
        if (const auto* call = DiscardedDirectNonvoidCall(statement)) discardedCalls.insert(call);
    }

    void expression(const syntax::Expr& expr) override
    {
        EditorObservation observation;
        observation.kind = EditorObservationKind::Reference;
        observation.location = expr.location;
        observation.expression = expr.facts;
        observation.source_expression = &expr;
		const syntax::Name* name = nullptr;
		if (expr.kind == syntax::ExprKind::Id)
			name = static_cast<const syntax::IdExpr&>(expr).name;
		else if (expr.kind == syntax::ExprKind::Member)
			name = static_cast<const syntax::MemberExpr&>(expr).member;
		if (name && name->components.size && name->last().kind == syntax::NameComponentKind::Identifier) {
			observation.location = name->last().location;
			observation.written_identifier = name->last().identifier;
		}
        observation.discardedNonvoidCall = discardedCalls.count(&expr) != 0;
        if(const auto found=danglingReturns.find(&expr);found!=danglingReturns.end()) {
            observation.danglingReturnObject=found->second.origin;
            observation.danglingReturnType=found->second.result_type;
        }
        observations.push_back(observation);
    }

    void binding(const Binding& binding, uint32_t location) override
    {
        EditorObservation observation;
        observation.kind = EditorObservationKind::Declaration;
        observation.location = location;
        observation.binding = &binding;
        observations.push_back(observation);
    }
	void named_binding(const Binding& binding, const Identifier& name, uint32_t location) override
	{
		EditorObservation observation;
		observation.kind = EditorObservationKind::Declaration;
		observation.location = location;
		observation.binding = &binding;
		observation.written_identifier = &name;
		observations.push_back(observation);
	}
};

void WriteTypeId(std::ostream& out, EditorTypeTable& types, const Type* type)
{
    const uint32_t id = types.intern(type);
    if (id) out << std::to_string(id);
    else out << "null";
}

void WriteLocation(std::ostream& out, const EditorLocation& location)
{
    out << "\"file\":";
    editor_dump_detail::WriteString(out, location.file);
    out << ",\"line\":" << std::to_string(location.line)
        << ",\"column\":" << std::to_string(location.column);
	if (location.extent == EditorExtent::ByteRange) {
		out << ",\"extent\":\"byte-range\",\"range\":{\"file\":";
		editor_dump_detail::WriteString(out, location.source.file);
		out << ",\"beginByte\":" << location.source.beginByte
			<< ",\"endByte\":" << location.source.endByte << '}';
	} else out << ",\"extent\":\"point\"";
}

} // namespace

void PrintEditorFacts(const syntax::TranslationUnit& unit,
                      const SourcePositions& positions,
                      const std::string& unit_id, std::ostream& out, const SemanticGraph* graph,
                      const std::string& device, const SourceLexicalUsage* lexical_usage)
{
    FactsCollector collector;
    WalkEditorFacts(unit, collector);

    EditorTypeTable types;
    EditorEntityTable entities;
    BuildEditorEntityTable(unit_id, collector.observations,
        [](const Identifier* name) { return std::string(name->spelling, name->length); }, entities);

    typedef std::pair<EditorObservationKind, uint32_t> OccurrenceKey;
    std::map<OccurrenceKey, EditorEntityId> entity_at;
    for (const EditorOccurrenceRow& occurrence : entities.occurrences)
        entity_at[OccurrenceKey(occurrence.kind, occurrence.location)] = occurrence.entity;

    std::map<const Entity*,EditorEntityId> entity_identity;
    std::map<const Entity*,uint32_t> declaration_locations;
    for(const auto& observation:collector.observations) {
        const auto* entity=observation.binding?observation.binding->entity:
            observation.expression?observation.expression->entity:nullptr;
        if(!entity)continue;
        const auto found=entity_at.find(OccurrenceKey(observation.kind,observation.location));
        if(found!=entity_at.end())entity_identity.emplace(entity,found->second);
        if(observation.binding && observation.location)declaration_locations.emplace(entity,observation.location);
    }
    struct ShapeQuery { uint32_t location, source, target; const char* context; };
    std::vector<ShapeQuery> shape_queries;
    std::ostringstream observations;
    bool first = true;
    for (const EditorObservation& observation : collector.observations) {
        const EditorLocation location = observation.written_identifier ?
			editor_identifier_location(positions, observation.location,
				std::string(observation.written_identifier->spelling, observation.written_identifier->length)) :
			editor_location(positions, observation.location);
        if (!location.hasPoint) continue;
        if (!first) observations << ',';
        first = false;
        observations << '{';
        WriteLocation(observations, location);
        const bool declaration = observation.kind == EditorObservationKind::Declaration;
        const ExprFacts* expr = observation.expression;
        observations << ",\"computed\":";
        WriteTypeId(observations, types, expr ? expr->type : nullptr);
        observations << ",\"declared\":";
        const Type* declared_type=observation.binding ? observation.binding->type : nullptr;
        if(!declared_type && expr && expr->entity && observation.source_expression &&
            (observation.source_expression->kind==syntax::ExprKind::Id ||
             observation.source_expression->kind==syntax::ExprKind::Member))
            declared_type=expr->entity->type;
        WriteTypeId(observations, types, declared_type);
        const Type* expected_type=expr ? editor_dump_detail::ExpectedType(*expr) : nullptr;
        const char* expected_context=expected_type ? "conversion" : nullptr;
        const auto context=collector.contextualTypes.find(observation.source_expression);
        if(context!=collector.contextualTypes.end() && context->second.first) {
            expected_type=context->second.first;
            switch(context->second.second) {
            case EditorExpectedContext::initializer: expected_context="initializer"; break;
            case EditorExpectedContext::call_argument: expected_context="call-argument"; break;
            case EditorExpectedContext::return_value: expected_context="return-value"; break;
            }
        }
        observations << ",\"expected\":";
        WriteTypeId(observations, types, expected_type);
        if (expr && expr->type && shape_queries.size() < 4096) {
            const auto source_id = types.intern(expr->type);
            if (declared_type && shape_queries.size() < 4096)
                shape_queries.push_back({observation.location,source_id,types.intern(declared_type),"computed-declared"});
            if (expected_type && shape_queries.size() < 4096)
                shape_queries.push_back({observation.location,source_id,types.intern(expected_type),"computed-expected"});
        }
        if(expected_context) {
            observations << ",\"expectedContext\":";
            editor_dump_detail::WriteString(observations,expected_context);
        }
        EditorOptionalValueAccess optional_access;
        if (observation.source_expression &&
            ObserveEditorOptionalValueAccess(*observation.source_expression, optional_access)) {
            const auto& member = *static_cast<const syntax::MemberExpr*>(optional_access.member);
            if (member.member && member.member->components.size) {
                const auto& last = member.member->components[member.member->components.size-1];
                if (last.kind == syntax::NameComponentKind::Identifier && last.identifier) {
                    const auto point = editor_identifier_location(positions, last.location,
                        std::string(last.identifier->spelling,last.identifier->length));
                    observations << ",\"optionalValueAccess\":{\"state\":";
                    editor_dump_detail::WriteString(observations,
                        optional_access.state==EditorOptionalState::DisengagedTemporary ?
                        "disengaged-temporary" : "unknown");
                    observations << ",\"receiverTypeId\":";
                    WriteTypeId(observations,types,optional_access.receiver_type);
                    observations << ",\"member\":{";
                    WriteLocation(observations,point);
                    observations << "}}";
                }
            }
        }
        EditorConversionLint conversion_kind;
        if (expr && ClassifyEditorConversion(*expr, conversion_kind)) {
            const char* kind = conversion_kind == EditorConversionLint::IntegerRangeExclusion ? "integer-range-exclusion" :
                conversion_kind == EditorConversionLint::FloatWidthReduction ? "float-width-reduction" : "float-to-int-domain";
            observations << ",\"conversion\":{\"kind\":";
            editor_dump_detail::WriteString(observations, kind);
            observations << ",\"destination\":";
            WriteTypeId(observations, types, expr->conversion->result);
            observations << "}";
        }
        if(declaration && observation.binding && observation.binding->entity &&
           observation.binding->entity->kind==EntityKind::Function){
            const auto& function=*static_cast<const FunctionEntity*>(observation.binding->entity);
            const auto exception=GetEditorExceptionFacts(function);
            if(exception.noexcept_value!=EditorNoexcept::Unknown)
                observations<<",\"declaredNoexcept\":"<<(exception.noexcept_value==EditorNoexcept::NonThrowing?"true":"false");
        }
        if (declaration && observation.binding) {
            if (const auto* hidden=EditorShadowedBinding(*observation.binding)) {
                const auto* name=observation.binding->name;
                const auto* old=hidden->name;
                if(name && old) {
                    observations << ",\"localShadow\":{\"name\":";
                    editor_dump_detail::WriteString(observations,std::string(name->spelling,name->length));
                    observations << ",\"hiddenDeclaration\":";
                    editor_dump_detail::WriteString(observations,std::string(old->spelling,old->length));
                    const bool same_scope=hidden->declared_in==observation.binding->declared_in;
                    observations << ",\"sameScope\":"<<(same_scope?"true":"false")
                        <<",\"nestedScope\":"<<(same_scope?"false":"true")<<",\"distinctSemanticIdentity\":true}";
                }
            }
        }
        if (observation.danglingReturnObject) {
            observations << ",\"danglingReferenceReturn\":{\"returnsReference\":true,\"refersToLocalStorage\":true,\"storageDiesAtReturn\":true,\"objectName\":";
            const auto* name=observation.danglingReturnObject->name;
            editor_dump_detail::WriteString(observations,name?std::string(name->spelling,name->length):std::string());
            const auto owner=entity_identity.find(observation.danglingReturnObject);
            if(owner!=entity_identity.end())observations<<",\"ownerEntityId\":"<<owner->second;
            if(observation.danglingReturnType) {
                observations<<",\"referenceKind\":";
                editor_dump_detail::WriteString(observations,observation.danglingReturnType->kind==TypeKind::LValueReference?"lvalue":"rvalue");
                observations<<",\"referenceType\":"<<types.intern(observation.danglingReturnType);
            }
            const auto declaration=declaration_locations.find(observation.danglingReturnObject);
            if(declaration!=declaration_locations.end()) {
                const auto owner_point=editor_location(positions,declaration->second);
                if(owner_point.hasPoint){observations<<",\"ownerLocation\":{";WriteLocation(observations,owner_point);observations<<'}';}
            }
            observations << '}';
        }
        if (observation.discardedNonvoidCall) {
            observations << ",\"ignoredResult\":{\"nonvoid\":true,\"nodiscard\":"
                << (expr && HasEditorNodiscardContract(expr->entity) ? "true" : "false")
                << ",\"standaloneExpressionStatement\":true";
            if (expr) if (const auto reason=EditorNodiscardReason(expr->entity)) {
                observations << ",\"reason\":";
                editor_dump_detail::WriteString(observations,*reason);
            }
            observations << '}';
        }
        if (expr) {
            const auto call = DescribeEditorCall(*expr, types);
            if (call.available) {
                observations << ",\"callContext\":{\"returnType\":" << call.return_type
                    << ",\"arityKnown\":" << (call.arity_known ? "true" : "false")
                    << ",\"variadic\":" << (call.variadic ? "true" : "false") << ",\"parameters\":[";
                for (std::size_t index = 0; index < call.parameters.size(); ++index) {
                    if (index) observations << ',';
                    const auto& parameter = call.parameters[index];
                    observations << "{\"position\":" << parameter.position << ",\"type\":" << parameter.type
                        << ",\"name\":";
                    editor_dump_detail::WriteString(observations, parameter.name);
                    observations << '}';
                }
                observations << "]}";
            }
        }
        const auto* observed_entity = observation.binding ? observation.binding->entity : expr ? expr->entity : nullptr;
        const auto constraints = SummarizeEditorConstraintObservations(observed_entity);
        if (constraints.template_head_known || constraints.predicate_known) {
            observations << ",\"constraintContext\":{\"templateHeadKnown\":" << (constraints.template_head_known?"true":"false")
                << ",\"parameterCount\":" << constraints.parameter_count
                << ",\"predicateKnown\":" << (constraints.predicate_known?"true":"false")
                << ",\"hasDefinition\":" << (constraints.has_definition?"true":"false")
                << ",\"hasTrailing\":" << (constraints.has_trailing?"true":"false")
                << ",\"typeConstraintCount\":" << constraints.type_constraint_count
                << ",\"normalizationState\":" << unsigned(constraints.normalization_state)
                << ",\"parameters\":[";
            for(std::size_t index=0;index<constraints.parameters.size();++index) {
                if(index)observations<<',';
                const auto& parameter=constraints.parameters[index];
                observations<<"{\"position\":"<<parameter.index<<",\"depth\":"<<parameter.depth<<",\"kind\":";
                editor_dump_detail::WriteString(observations,parameter.template_template?"template":parameter.non_type?"value":"type");
                observations<<",\"pack\":"<<(parameter.pack?"true":"false")
                    <<",\"hasValueType\":"<<(parameter.has_value_type?"true":"false")<<'}';
            }
            observations<<"]}";
        }
        const auto found = entity_at.find(OccurrenceKey(observation.kind, observation.location));
        if (found != entity_at.end() && found->second)
            observations << ",\"entity\":" << std::to_string(found->second);
        observations << ",\"kind\":\"" << (declaration ? "declaration" : "expression") << "\"}";
    }

    out << "{\"format\":\"cxc.editor-facts.v1\",\"unit\":";
    editor_dump_detail::WriteString(out, unit_id);
    if (lexical_usage) {
        const auto cpu = lexical_usage->cpu_files;
        const auto gpu = lexical_usage->gpu_files;
        out << ",\"lexicalAnalysis\":{\"requested\":";
        editor_dump_detail::WriteString(out, device);
        out << ",\"status\":";
        editor_dump_detail::WriteString(out, cpu || gpu ? "computed" : "empty");
        out << ",\"device\":";
        editor_dump_detail::WriteString(out, cpu && gpu ? "mixed" : gpu ? "gpu" : cpu ? "cpu" : "none");
        out << ",\"cpuFiles\":" << cpu << ",\"gpuFiles\":" << gpu << '}';
    }
    out << ",\"columnUnit\":\"byte\",\"observations\":[" << observations.str() << "],\"types\":[";
    first = true;
    for (const EditorTypeRow& row : types.rows()) {
        if (!first) out << ',';
        first = false;
        out << "{\"id\":" << std::to_string(row.id) << ",\"spelling\":";
        editor_dump_detail::WriteString(out, row.spelling);
        out<<",\"kind\":"<<std::to_string(static_cast<unsigned>(row.kind))
           <<",\"cv\":"<<static_cast<unsigned>(row.cv)
           <<",\"refQualifier\":"<<static_cast<unsigned>(row.ref)
           <<",\"element\":"<<row.element_id<<",\"variadic\":"<<(row.variadic?"true":"false")
           <<",\"parameters\":[";
        for(std::size_t i=0;i<row.parameter_ids.size();++i){if(i)out<<',';out<<row.parameter_ids[i];}
        out<<']';
        if(row.kind==TypeKind::MemberPointer)out<<",\"owner\":"<<row.owner_id;
        out<<",\"typeKindName\":";
        editor_dump_detail::WriteString(out,std::string(editor_type_kind_name(row.kind)));
        out<<",\"typeAttributes\":"<<editor_type_attributes_json(*row.type);
        const auto display=SpellEditorType(row.type);
        if(display.status==EditorTypeSpellingStatus::Supported){out<<",\"cppSpelling\":";editor_dump_detail::WriteString(out,display.spelling);}
        out<<'}';
    }
    out << "],\"entities\":[";
    first = true;
    for (const EditorEntityRow& row : entities.entities) {
        if (!first) out << ',';
        first = false;
        out << "{\"id\":" << std::to_string(row.id)
            << ",\"kind\":" << std::to_string(static_cast<unsigned>(row.kind))
            << ",\"storageFlags\":" << static_cast<unsigned>(row.storage)
            << ",\"isVariable\":" << (row.is_variable ? "true" : "false")
            << ",\"isFunction\":" << (row.is_function ? "true" : "false")
            << ",\"constexprState\":" << static_cast<unsigned>(row.constexpr_state)
            << ",\"noexceptState\":" << static_cast<unsigned>(row.noexcept_state);
        if (!row.name.empty()) {
            out << ",\"name\":";
            editor_dump_detail::WriteString(out, row.name);
        }
        out << '}';
    }
    EditorInlayCollector inlays(unit_id);
    const auto inlayFacts=inlays.collect(collector.inlayObservations,
        [](const Identifier* name){return std::string(name->spelling,name->length);});
    out << "],\"inlayObservations\":[";
    first=true;
    for(const auto& fact:inlayFacts.facts) {
        const auto location=editor_location(positions,fact.location);
        if(!location.hasPoint || fact.typeSpelling.empty())continue;
        if(!first)out<<',';
        first=false;out<<'{';
        WriteLocation(out,location);
        out<<",\"kind\":\"auto\",\"type\":";
        editor_dump_detail::WriteString(out,fact.typeSpelling);
        out<<",\"name\":";
        editor_dump_detail::WriteString(out,fact.name);out<<'}';
    }
    out << "],\"noexceptThrows\":[";
    first=true;
    for(const auto point:collector.noexceptThrows){
        const auto location=editor_location(positions,point);
        if(!location.hasPoint)continue;
        if(!first)out<<',';
        first=false;out<<'{';WriteLocation(out,location);
        out<<",\"nonthrowing\":true,\"escapesBoundary\":true}";
    }
    out << ']';
    if (graph) {
        using namespace cxc::gpu_compile;
        std::vector<EditorScopeBatchPoint> points;
        for (const auto& observation : collector.observations) {
            if (points.size() == 4096) break;
            const auto* binding = observation.binding;
            if (!binding || !binding->declared_in || !binding->entity || !binding->entity->name) continue;
            const auto* name = binding->entity->name;
            points.push_back({observation.location, binding->declared_in->id,
                std::string(name->spelling,name->length)});
        }
        const auto batch = describe_editor_scope_batch(*graph, points, device);
        out << ",\"scopeLookups\":{\"requested\":"; editor_dump_detail::WriteString(out,batch.requested);
        out << ",\"device\":"; editor_dump_detail::WriteString(out,batch.used);
        out << ",\"status\":"; editor_dump_detail::WriteString(out,batch.status);
        if (!batch.error.empty()) { out << ",\"error\":"; editor_dump_detail::WriteString(out,batch.error); }
        out << ",\"rows\":[";
        bool first_row = true;
        for (const auto& row : batch.rows) {
            const auto location = editor_location(positions, row.point.location);
            if (!location.hasPoint) continue;
            if (!first_row) out << ',';
            first_row = false;
            out << '{'; WriteLocation(out,location);
            out << ",\"scopeId\":" << row.point.scope << ",\"name\":";
            editor_dump_detail::WriteString(out,row.point.name);
            out << ",\"state\":"; editor_dump_detail::WriteString(out,row.state);
            out << ",\"resolvedScopeId\":" << row.resolved_scope << ",\"matchCount\":" << row.matches
                << ",\"unsupportedFlags\":" << row.unsupported << '}';
        }
        out << "]}";
    }
    if (!shape_queries.empty()) {
        using namespace cxc::gpu_compile;
        TypeShapeBatch material;
        material.snapshot_id = 1; // All rows belong to this one compiler report.
        std::map<const Type*,std::uint64_t> leaf_ids;
        const auto index = [](uint32_t id) { return id ? id - 1 : type_shape_no_row; };
        for (const auto& row : types.rows()) {
            TypeShapeRow shape;
            const auto* type = row.type;
            if (!type) { material.rows.push_back(shape); continue; }
            shape.kind = static_cast<uint32_t>(type->kind);
            shape.cv = static_cast<uint32_t>(type->cv) | (static_cast<uint32_t>(type->function_cv) << 8);
            shape.ref = static_cast<uint32_t>(type->ref);
            switch (type->kind) {
            case TypeKind::Fundamental:
            case TypeKind::Class:
            case TypeKind::Enum:
                if (type->unqualified) {
                    const auto found = leaf_ids.emplace(type->unqualified,leaf_ids.size() + 1);
                    shape.leaf_id = found.first->second;
                    shape.form = TypeShapeForm::leaf;
                }
                break;
            case TypeKind::Pointer:
            case TypeKind::LValueReference:
            case TypeKind::RValueReference:
                shape.form = TypeShapeForm::element;
                shape.element = index(row.element_id);
                break;
            case TypeKind::Function:
                // Dependent or explicit noexcept/old-style signatures require
                // native semantic comparison outside this structural subset.
                if (type->owner || type->bound) break;
                shape.form = TypeShapeForm::function;
                shape.kind |= type->variadic ? 0x10000u : 0u;
                shape.element = index(row.element_id);
                shape.parameter_begin = static_cast<uint32_t>(material.parameter_rows.size());
                shape.parameter_count = static_cast<uint32_t>(row.parameter_ids.size());
                for(const auto id : row.parameter_ids) material.parameter_rows.push_back(index(id));
                break;
            default:
                break;
            }
            material.rows.push_back(shape);
        }
        for (const auto& query : shape_queries) material.pairs.push_back({index(query.source),index(query.target)});
        const auto requested = device=="gpu" ? Device::gpu : device=="auto" ? Device::automatic : Device::cpu;
        auto result = type_shape_equal(material,requested);
        out << ",\"typeShapeQueries\":{\"requested\":"; editor_dump_detail::WriteString(out,device);
        out << ",\"device\":"; editor_dump_detail::WriteString(out,result.used==Device::gpu?"gpu":"cpu");
        out << ",\"status\":"; editor_dump_detail::WriteString(out,result?"computed":"unavailable");
        if(!result) {out<<",\"error\":";editor_dump_detail::WriteString(out,result.error);}
        out << ",\"rows\":[";
        bool first_shape=true;
        if(result) for(std::size_t i=0;i<shape_queries.size() && i<result.value.size();++i) {
            const auto& query=shape_queries[i];
            const auto location=editor_location(positions,query.location);
            if(!location.hasPoint)continue;
            if(!first_shape)out<<',';first_shape=false;
            out<<'{';WriteLocation(out,location);
            out<<",\"sourceTypeId\":"<<query.source<<",\"targetTypeId\":"<<query.target<<",\"context\":";
            editor_dump_detail::WriteString(out,query.context);
            out<<",\"shapeEquality\":";
            const auto answer=result.value[i];
            editor_dump_detail::WriteString(out,answer==TypeShapeEquality::equal?"equal":answer==TypeShapeEquality::different?"different":"unknown");
            out<<'}';
        }
        out<<"]}";
    }
    out << '}';
}

} // namespace sema
