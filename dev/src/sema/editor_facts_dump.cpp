#include "sema/editor_facts_dump.h"
#include "sema/editor_json_bytes.h"

#include <cstdint>
#include <map>
#include <set>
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
using cxc::support::byte_output::write_report;
namespace editor_dump_detail {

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

bool WriteTypeId(cxc::support::DumpOutput& out, EditorTypeTable& types, const Type* type)
{
    const uint32_t id = types.intern(type);
    if (id) {if(!write_report(out,std::to_string(id)))return false;}
    else {if(!write_report(out,"null"))return false;}
    return true;
}

bool WriteLocation(cxc::support::DumpOutput& out, const EditorLocation& location)
{
    {if(!write_report(out,"\"file\":"))return false;}
    {if(!editor_dump_detail::WriteString(out, location.file))return false;}
    {if(!write_report(out,",\"line\":", std::to_string(location.line), ",\"column\":", std::to_string(location.column)))return false;}
	if (location.extent == EditorExtent::ByteRange) {
		{if(!write_report(out,",\"extent\":\"byte-range\",\"range\":{\"file\":"))return false;}
		{if(!editor_dump_detail::WriteString(out, location.source.file))return false;}
		{if(!write_report(out,",\"beginByte\":", location.source.beginByte, ",\"endByte\":", location.source.endByte, '}'))return false;}
	} else {if(!write_report(out,",\"extent\":\"point\""))return false;}
    return true;
}

} // namespace

bool PrintEditorFacts(const syntax::TranslationUnit& unit,
                      const SourcePositions& positions,
                      const std::string& unit_id, cxc::support::DumpOutput& out, const SemanticGraph* graph,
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
    {if(!write_report(out,"{\"format\":\"cxc.editor-facts.v1\",\"unit\":"))return false;}
    {if(!editor_dump_detail::WriteString(out, unit_id))return false;}
    if (lexical_usage) {
        const auto cpu = lexical_usage->cpu_files;
        const auto gpu = lexical_usage->gpu_files;
        {if(!write_report(out,",\"lexicalAnalysis\":{\"requested\":"))return false;}
        {if(!editor_dump_detail::WriteString(out, device))return false;}
        {if(!write_report(out,",\"status\":"))return false;}
        {if(!editor_dump_detail::WriteString(out, cpu || gpu ? "computed" : "empty"))return false;}
        {if(!write_report(out,",\"device\":"))return false;}
        {if(!editor_dump_detail::WriteString(out, cpu && gpu ? "mixed" : gpu ? "gpu" : cpu ? "cpu" : "none"))return false;}
        {if(!write_report(out,",\"cpuFiles\":", cpu, ",\"gpuFiles\":", gpu, '}'))return false;}
    }
    {if(!write_report(out,",\"columnUnit\":\"byte\",\"observations\":["))return false;}
    bool first = true;
    for (const EditorObservation& observation : collector.observations) {
        const EditorLocation location = observation.written_identifier ?
			editor_identifier_location(positions, observation.location,
				std::string(observation.written_identifier->spelling, observation.written_identifier->length)) :
			editor_location(positions, observation.location);
        if (!location.hasPoint) continue;
        if (!first) {if(!write_report(out,','))return false;}
        first = false;
        {if(!write_report(out,'{'))return false;}
        {if(!WriteLocation(out, location))return false;}
        const bool declaration = observation.kind == EditorObservationKind::Declaration;
        const ExprFacts* expr = observation.expression;
        {if(!write_report(out,",\"computed\":"))return false;}
        {if(!WriteTypeId(out, types, expr ? expr->type : nullptr))return false;}
        {if(!write_report(out,",\"declared\":"))return false;}
        const Type* declared_type=observation.binding ? observation.binding->type : nullptr;
        if(!declared_type && expr && expr->entity && observation.source_expression &&
            (observation.source_expression->kind==syntax::ExprKind::Id ||
             observation.source_expression->kind==syntax::ExprKind::Member))
            declared_type=expr->entity->type;
        {if(!WriteTypeId(out, types, declared_type))return false;}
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
        {if(!write_report(out,",\"expected\":"))return false;}
        {if(!WriteTypeId(out, types, expected_type))return false;}
        if (expr && expr->type && shape_queries.size() < 4096) {
            const auto source_id = types.intern(expr->type);
            if (declared_type && shape_queries.size() < 4096)
                shape_queries.push_back({observation.location,source_id,types.intern(declared_type),"computed-declared"});
            if (expected_type && shape_queries.size() < 4096)
                shape_queries.push_back({observation.location,source_id,types.intern(expected_type),"computed-expected"});
        }
        if(expected_context) {
            {if(!write_report(out,",\"expectedContext\":"))return false;}
            {if(!editor_dump_detail::WriteString(out,expected_context))return false;}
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
                    {if(!write_report(out,",\"optionalValueAccess\":{\"state\":"))return false;}
                    {if(!editor_dump_detail::WriteString(out,
                        optional_access.state==EditorOptionalState::DisengagedTemporary ?
                        "disengaged-temporary" : "unknown"))return false;}
                    {if(!write_report(out,",\"receiverTypeId\":"))return false;}
                    {if(!WriteTypeId(out,types,optional_access.receiver_type))return false;}
                    {if(!write_report(out,",\"member\":{"))return false;}
                    {if(!WriteLocation(out,point))return false;}
                    {if(!write_report(out,"}}"))return false;}
                }
            }
        }
        EditorConversionLint conversion_kind;
        if (expr && ClassifyEditorConversion(*expr, conversion_kind)) {
            const char* kind = conversion_kind == EditorConversionLint::IntegerRangeExclusion ? "integer-range-exclusion" :
                conversion_kind == EditorConversionLint::FloatWidthReduction ? "float-width-reduction" : "float-to-int-domain";
            {if(!write_report(out,",\"conversion\":{\"kind\":"))return false;}
            {if(!editor_dump_detail::WriteString(out, kind))return false;}
            {if(!write_report(out,",\"destination\":"))return false;}
            {if(!WriteTypeId(out, types, expr->conversion->result))return false;}
            {if(!write_report(out,"}"))return false;}
        }
        if(declaration && observation.binding && observation.binding->entity &&
           observation.binding->entity->kind==EntityKind::Function){
            const auto& function=*static_cast<const FunctionEntity*>(observation.binding->entity);
            const auto exception=GetEditorExceptionFacts(function);
            if(exception.noexcept_value!=EditorNoexcept::Unknown)
                {if(!write_report(out,",\"declaredNoexcept\":", (exception.noexcept_value==EditorNoexcept::NonThrowing?"true":"false")))return false;}
        }
        if (declaration && observation.binding) {
            if (const auto* hidden=EditorShadowedBinding(*observation.binding)) {
                const auto* name=observation.binding->name;
                const auto* old=hidden->name;
                if(name && old) {
                    {if(!write_report(out,",\"localShadow\":{\"name\":"))return false;}
                    {if(!editor_dump_detail::WriteString(out,std::string(name->spelling,name->length)))return false;}
                    {if(!write_report(out,",\"hiddenDeclaration\":"))return false;}
                    {if(!editor_dump_detail::WriteString(out,std::string(old->spelling,old->length)))return false;}
                    const bool same_scope=hidden->declared_in==observation.binding->declared_in;
                    {if(!write_report(out,",\"sameScope\":", (same_scope?"true":"false"), ",\"nestedScope\":", (same_scope?"false":"true"), ",\"distinctSemanticIdentity\":true}"))return false;}
                }
            }
        }
        if (observation.danglingReturnObject) {
            {if(!write_report(out,",\"danglingReferenceReturn\":{\"returnsReference\":true,\"refersToLocalStorage\":true,\"storageDiesAtReturn\":true,\"objectName\":"))return false;}
            const auto* name=observation.danglingReturnObject->name;
            {if(!editor_dump_detail::WriteString(out,name?std::string(name->spelling,name->length):std::string()))return false;}
            const auto owner=entity_identity.find(observation.danglingReturnObject);
            if(owner!=entity_identity.end()){if(!write_report(out,",\"ownerEntityId\":", owner->second))return false;}
            if(observation.danglingReturnType) {
                {if(!write_report(out,",\"referenceKind\":"))return false;}
                {if(!editor_dump_detail::WriteString(out,observation.danglingReturnType->kind==TypeKind::LValueReference?"lvalue":"rvalue"))return false;}
                {if(!write_report(out,",\"referenceType\":", types.intern(observation.danglingReturnType)))return false;}
            }
            const auto declaration=declaration_locations.find(observation.danglingReturnObject);
            if(declaration!=declaration_locations.end()) {
                const auto owner_point=editor_location(positions,declaration->second);
                if(owner_point.hasPoint){{if(!write_report(out,",\"ownerLocation\":{"))return false;}{if(!WriteLocation(out,owner_point))return false;}{if(!write_report(out,'}'))return false;}}
            }
            {if(!write_report(out,'}'))return false;}
        }
        if (observation.discardedNonvoidCall) {
            {if(!write_report(out,",\"ignoredResult\":{\"nonvoid\":true,\"nodiscard\":", (expr && HasEditorNodiscardContract(expr->entity) ? "true" : "false"), ",\"standaloneExpressionStatement\":true"))return false;}
            if (expr) if (const auto reason=EditorNodiscardReason(expr->entity)) {
                {if(!write_report(out,",\"reason\":"))return false;}
                {if(!editor_dump_detail::WriteString(out,*reason))return false;}
            }
            {if(!write_report(out,'}'))return false;}
        }
        if (expr) {
            const auto call = DescribeEditorCall(*expr, types);
            if (call.available) {
                {if(!write_report(out,",\"callContext\":{\"returnType\":", call.return_type, ",\"arityKnown\":", (call.arity_known ? "true" : "false"), ",\"variadic\":", (call.variadic ? "true" : "false"), ",\"parameters\":["))return false;}
                for (std::size_t index = 0; index < call.parameters.size(); ++index) {
                    if (index) {if(!write_report(out,','))return false;}
                    const auto& parameter = call.parameters[index];
                    {if(!write_report(out,"{\"position\":", parameter.position, ",\"type\":", parameter.type, ",\"name\":"))return false;}
                    {if(!editor_dump_detail::WriteString(out, parameter.name))return false;}
                    {if(!write_report(out,'}'))return false;}
                }
                {if(!write_report(out,"]}"))return false;}
            }
        }
        const auto* observed_entity = observation.binding ? observation.binding->entity : expr ? expr->entity : nullptr;
        const auto constraints = SummarizeEditorConstraintObservations(observed_entity);
        if (constraints.template_head_known || constraints.predicate_known) {
            {if(!write_report(out,",\"constraintContext\":{\"templateHeadKnown\":", (constraints.template_head_known?"true":"false"), ",\"parameterCount\":", constraints.parameter_count, ",\"predicateKnown\":", (constraints.predicate_known?"true":"false"), ",\"hasDefinition\":", (constraints.has_definition?"true":"false"), ",\"hasTrailing\":", (constraints.has_trailing?"true":"false"), ",\"typeConstraintCount\":", constraints.type_constraint_count, ",\"normalizationState\":", unsigned(constraints.normalization_state), ",\"parameters\":["))return false;}
            for(std::size_t index=0;index<constraints.parameters.size();++index) {
                if(index){if(!write_report(out,','))return false;}
                const auto& parameter=constraints.parameters[index];
                {if(!write_report(out,"{\"position\":", parameter.index, ",\"depth\":", parameter.depth, ",\"kind\":"))return false;}
                {if(!editor_dump_detail::WriteString(out,parameter.template_template?"template":parameter.non_type?"value":"type"))return false;}
                {if(!write_report(out,",\"pack\":", (parameter.pack?"true":"false"), ",\"hasValueType\":", (parameter.has_value_type?"true":"false"), '}'))return false;}
            }
            {if(!write_report(out,"]}"))return false;}
        }
        const auto found = entity_at.find(OccurrenceKey(observation.kind, observation.location));
        if (found != entity_at.end() && found->second)
            {if(!write_report(out,",\"entity\":", std::to_string(found->second)))return false;}
        {if(!write_report(out,",\"kind\":\"", (declaration ? "declaration" : "expression"), "\"}"))return false;}
    }

    {if(!write_report(out,"],\"types\":["))return false;}
    first = true;
    for (const EditorTypeRow& row : types.rows()) {
        if (!first) {if(!write_report(out,','))return false;}
        first = false;
        {if(!write_report(out,"{\"id\":", std::to_string(row.id), ",\"spelling\":"))return false;}
        {if(!editor_dump_detail::WriteString(out, row.spelling))return false;}
        {if(!write_report(out,",\"kind\":", std::to_string(static_cast<unsigned>(row.kind)), ",\"cv\":", static_cast<unsigned>(row.cv), ",\"refQualifier\":", static_cast<unsigned>(row.ref), ",\"element\":", row.element_id, ",\"variadic\":", (row.variadic?"true":"false"), ",\"parameters\":["))return false;}
        for(std::size_t i=0;i<row.parameter_ids.size();++i){if(i){if(!write_report(out,','))return false;}{if(!write_report(out,row.parameter_ids[i]))return false;}}
        {if(!write_report(out,']'))return false;}
        if(row.kind==TypeKind::MemberPointer){if(!write_report(out,",\"owner\":", row.owner_id))return false;}
        {if(!write_report(out,",\"typeKindName\":"))return false;}
        {if(!editor_dump_detail::WriteString(out,std::string(editor_type_kind_name(row.kind))))return false;}
        {if(!write_report(out,",\"typeAttributes\":", editor_type_attributes_json(*row.type)))return false;}
        const auto display=SpellEditorType(row.type);
        if(display.status==EditorTypeSpellingStatus::Supported){{if(!write_report(out,",\"cppSpelling\":"))return false;}{if(!editor_dump_detail::WriteString(out,display.spelling))return false;}}
        {if(!write_report(out,'}'))return false;}
    }
    {if(!write_report(out,"],\"entities\":["))return false;}
    first = true;
    for (const EditorEntityRow& row : entities.entities) {
        if (!first) {if(!write_report(out,','))return false;}
        first = false;
        {if(!write_report(out,"{\"id\":", std::to_string(row.id), ",\"kind\":", std::to_string(static_cast<unsigned>(row.kind)), ",\"storageFlags\":", static_cast<unsigned>(row.storage), ",\"isVariable\":", (row.is_variable ? "true" : "false"), ",\"isFunction\":", (row.is_function ? "true" : "false"), ",\"constexprState\":", static_cast<unsigned>(row.constexpr_state), ",\"noexceptState\":", static_cast<unsigned>(row.noexcept_state)))return false;}
        if (!row.name.empty()) {
            {if(!write_report(out,",\"name\":"))return false;}
            {if(!editor_dump_detail::WriteString(out, row.name))return false;}
        }
        {if(!write_report(out,'}'))return false;}
    }
    EditorInlayCollector inlays(unit_id);
    const auto inlayFacts=inlays.collect(collector.inlayObservations,
        [](const Identifier* name){return std::string(name->spelling,name->length);});
    {if(!write_report(out,"],\"inlayObservations\":["))return false;}
    first=true;
    for(const auto& fact:inlayFacts.facts) {
        const auto location=editor_location(positions,fact.location);
        if(!location.hasPoint || fact.typeSpelling.empty())continue;
        if(!first){if(!write_report(out,','))return false;}
        first=false;{if(!write_report(out,'{'))return false;}
        {if(!WriteLocation(out,location))return false;}
        {if(!write_report(out,",\"kind\":\"auto\",\"type\":"))return false;}
        {if(!editor_dump_detail::WriteString(out,fact.typeSpelling))return false;}
        {if(!write_report(out,",\"name\":"))return false;}
        {if(!editor_dump_detail::WriteString(out,fact.name))return false;}{if(!write_report(out,'}'))return false;}
    }
    {if(!write_report(out,"],\"noexceptThrows\":["))return false;}
    first=true;
    for(const auto point:collector.noexceptThrows){
        const auto location=editor_location(positions,point);
        if(!location.hasPoint)continue;
        if(!first){if(!write_report(out,','))return false;}
        first=false;{if(!write_report(out,'{'))return false;}{if(!WriteLocation(out,location))return false;}
        {if(!write_report(out,",\"nonthrowing\":true,\"escapesBoundary\":true}"))return false;}
    }
    {if(!write_report(out,']'))return false;}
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
        {if(!write_report(out,",\"scopeLookups\":{\"requested\":"))return false;} {if(!editor_dump_detail::WriteString(out,batch.requested))return false;}
        {if(!write_report(out,",\"device\":"))return false;} {if(!editor_dump_detail::WriteString(out,batch.used))return false;}
        {if(!write_report(out,",\"status\":"))return false;} {if(!editor_dump_detail::WriteString(out,batch.status))return false;}
        if (!batch.error.empty()) { {if(!write_report(out,",\"error\":"))return false;} {if(!editor_dump_detail::WriteString(out,batch.error))return false;} }
        {if(!write_report(out,",\"rows\":["))return false;}
        bool first_row = true;
        for (const auto& row : batch.rows) {
            const auto location = editor_location(positions, row.point.location);
            if (!location.hasPoint) continue;
            if (!first_row) {if(!write_report(out,','))return false;}
            first_row = false;
            {if(!write_report(out,'{'))return false;} {if(!WriteLocation(out,location))return false;}
            {if(!write_report(out,",\"scopeId\":", row.point.scope, ",\"name\":"))return false;}
            {if(!editor_dump_detail::WriteString(out,row.point.name))return false;}
            {if(!write_report(out,",\"state\":"))return false;} {if(!editor_dump_detail::WriteString(out,row.state))return false;}
            {if(!write_report(out,",\"resolvedScopeId\":", row.resolved_scope, ",\"matchCount\":", row.matches, ",\"unsupportedFlags\":", row.unsupported, '}'))return false;}
        }
        {if(!write_report(out,"]}"))return false;}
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
        {if(!write_report(out,",\"typeShapeQueries\":{\"requested\":"))return false;} {if(!editor_dump_detail::WriteString(out,device))return false;}
        {if(!write_report(out,",\"device\":"))return false;} {if(!editor_dump_detail::WriteString(out,result.used==Device::gpu?"gpu":"cpu"))return false;}
        {if(!write_report(out,",\"status\":"))return false;} {if(!editor_dump_detail::WriteString(out,result?"computed":"unavailable"))return false;}
        if(!result) {{if(!write_report(out,",\"error\":"))return false;}{if(!editor_dump_detail::WriteString(out,result.error))return false;}}
        {if(!write_report(out,",\"rows\":["))return false;}
        bool first_shape=true;
        if(result) for(std::size_t i=0;i<shape_queries.size() && i<result.value.size();++i) {
            const auto& query=shape_queries[i];
            const auto location=editor_location(positions,query.location);
            if(!location.hasPoint)continue;
            if(!first_shape){if(!write_report(out,','))return false;}first_shape=false;
            {if(!write_report(out,'{'))return false;}{if(!WriteLocation(out,location))return false;}
            {if(!write_report(out,",\"sourceTypeId\":", query.source, ",\"targetTypeId\":", query.target, ",\"context\":"))return false;}
            {if(!editor_dump_detail::WriteString(out,query.context))return false;}
            {if(!write_report(out,",\"shapeEquality\":"))return false;}
            const auto answer=result.value[i];
            {if(!editor_dump_detail::WriteString(out,answer==TypeShapeEquality::equal?"equal":answer==TypeShapeEquality::different?"different":"unknown"))return false;}
            {if(!write_report(out,'}'))return false;}
        }
        {if(!write_report(out,"]}"))return false;}
    }
    {if(!write_report(out,'}'))return false;}
    return cxc::support::byte_output::good(out);
}

} // namespace sema
