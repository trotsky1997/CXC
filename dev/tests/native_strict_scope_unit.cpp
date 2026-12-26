// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/native_strict_scope.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

int main(int argc,char** argv) {
    if(argc!=3)return 2;
    struct Case { const char* name; const char* code; uint64_t line; };
    const Case cases[]={{"positive",nullptr,0},
                         {"sdk-s16-header-safe",nullptr,0},
                         {"sdk-s16-header-wide","CXN0001",3},{"sdk-s16-header-size","CXN0001",3},
                         {"sdk-s16-header-pointer-call","CXN0001",3},{"sdk-s16-header-pointer-alias","CXN0001",3},
                         {"runtime-noexcept-call",nullptr,0},{"runtime-noexcept-query",nullptr,0},
                         {"runtime-noexcept-throw","CXN0001",2},{"runtime-unproved-catch","CXN0001",2},
                         {"runtime-thread-local","CXN0001",2},{"runtime-thread-global","CXN0001",1},
                         {"runtime-noexcept-extern","CXN0001",3},{"runtime-rtti","CXN0001",3},
                         {"abi-stack-args",nullptr,0},{"abi-return-width",nullptr,0},{"abi-sysv-explicit",nullptr,0},
                         {"abi-unknown-extern","CXN0001",2},{"abi-variadic","CXN0001",1},
                         {"abi-pointer","CXN0001",1},{"abi-weak","CXN0001",1},
                         {"abi-asm-label","CXN0001",1},{"abi-noreturn","CXN0001",1},
                         {"object-field-value",nullptr,0},{"object-partial-init",nullptr,0},
                         {"object-const-read",nullptr,0},{"object-loop-init",nullptr,0},
                         {"object-uninitialized-field",nullptr,0},{"object-branch-field",nullptr,0},
                         {"object-copy","CXN0001",4},{"object-member-escape","CX2004",4},
                         {"object-member-borrow","CXN0001",4},{"object-first-byte-union","CXN0001",2},
                         {"union-mixed-width","CXN0001",1},{"union-active-switch",nullptr,0},
                         {"union-active-join",nullptr,0},{"union-inactive-read","CXN1004",2},
                         {"union-unknown-join","CXN0001",2},{"union-rhs-before-lifetime","CXN1004",2},
                         {"array-fixed-read-write",nullptr,0},{"array-negative","CX3001",2},
                         {"array-upper-bound","CX3001",2},{"array-dynamic-index","CX3003",2},
                         {"array-partial-init","CXN0001",2},{"array-local-escape","CX2004",2},
                         {"array-capacity","CXN0001",2},
                         {"byte-fixed-read-write",nullptr,0},{"byte-fixed-large",nullptr,0},
                         {"byte-oob","CX3001",2},{"byte-negative","CX3001",2},
                         {"byte-dynamic","CX3003",2},{"byte-partial","CXN0001",2},
                         {"byte-narrow","CXN0001",2},{"byte-narrow-runtime","CXN0001",2},
                         {"byte-escape","CX2004",2},
                         {"object-bitfield","CXN0001",1},{"object-unknown-ctor","CXN0001",1},
                         {"object-unknown-dtor","CXN0001",1},{"object-virtual-dispatch","CXN0001",1},
                         {"object-slicing","CXN0001",2},{"object-loop-uninit","CXN0001",4},
                         {"object-incomplete-brace","CXN0001",3},
                         {"cfg-loop-local-init",nullptr,0},{"cfg-loop-local-uninit","CXN0001",4},{"cfg-counted",nullptr,0},{"cfg-do-init",nullptr,0},{"cfg-named-jumps",nullptr,0},
                         {"cfg-zero-uninit",nullptr,0},{"cfg-break-uninit",nullptr,0},{"cfg-named-uninit",nullptr,0},
                         {"cfg-loop-mutated","CXN0001",3},{"cfg-loop-unknown-bound","CXN0001",2},
                         {"cfg-loop-budget","CXN0001",3},{"cfg-loop-unsafe-arithmetic","CXN0001",4},
                         {"cfg-loop-guard-alias","CXN0001",3},{"cfg-unproved-while","CXN0001",3},{"cfg-goto","CXN0001",2},
                         {"edition-delete-reason",nullptr,0},{"edition-auto-copy",nullptr,0},{"edition-alias-init",nullptr,0},
                         {"edition-if-consteval",nullptr,0},{"edition-if-not-consteval",nullptr,0},
                         {"edition-auto-uninit",nullptr,0},{"edition-auto-unsafe",nullptr,0},
                         {"edition-alias-unsupported","CXN0001",2},{"edition-if-runtime-uninit",nullptr,0},
                         {"edition-if-runtime-unsafe","CXN0001",3},{"edition-if-fallthrough","CXN0001",1},
                         {"constexpr-value",nullptr,0},{"constexpr-call",nullptr,0},{"constexpr-reuse",nullptr,0},
                         {"consteval-call",nullptr,0},{"consteval-nested",nullptr,0},{"constexpr-negative-value",nullptr,0},
                         {"constexpr-runtime",nullptr,0},{"constexpr-body-unsafe","CXN0001",3},
                         {"consteval-signature","CXN0001",2},
                         {"constrained-type",nullptr,0},{"constrained-head",nullptr,0},{"constrained-trailing",nullptr,0},
                         {"constraint-subsumption",nullptr,0},{"explicit-specialization",nullptr,0},
                         {"constrained-specialization",nullptr,0},{"constraint-unsafe-body",nullptr,0},
                         {"specialization-unsafe",nullptr,0},{"constraint-escape","CX2004",5},
                         {"constraint-unsupported-arg","CXN0001",6},
                         {"template-identity",nullptr,0},{"template-reuse",nullptr,0},
                         {"template-two-types",nullptr,0},{"template-transitive",nullptr,0},
                         {"template-readonly",nullptr,0},{"template-uninit",nullptr,0},
                         {"template-unsafe-arithmetic",nullptr,0},{"template-escape","CX2004",4},
                         {"template-recursion","CXN0001",3},{"template-pointer-argument","CXN0001",5},
                         {"template-generic-only","CXN0001",0},
                         {"conversion-literals",nullptr,0},{"conversion-bool",nullptr,0},
                         {"overload-exact",nullptr,0},{"overload-converted-literal",nullptr,0},
                         {"conversion-unwrapped",nullptr,0},{"conversion-wrapped",nullptr,0},
                         {"narrow-constant","CXN0001",3},{"unknown-sign","CXN0001",4},
                         {"negative-to-unsigned","CXN0001",3},{"runtime-call-conversion","CXN0001",3},
                         {"runtime-return-conversion","CXN0001",2},{"pointer-conversion","CXN0001",4},
                         {"assignment-conversion","CXN0001",5},{"named-alias",nullptr,0},{"typedef-using",nullptr,0},
                         {"qualified-readonly",nullptr,0},{"repeated-same-alias",nullptr,0},
                         {"shadow-uninitialized",nullptr,0},{"volatile-alias","CXN0001",3},
                         {"pointer-alias","CXN0001",2},{"wrong-name-global","CXN0001",6},
                         {"first-byte-safe",nullptr,0},{"first-byte-class",nullptr,0},
                         {"no-definition","CXN0001",0},{"branch-initialized",nullptr,0},
                         {"direct-call",nullptr,0},{"safe-unary",nullptr,0},{"safe-addition",nullptr,0},{"readonly-local",nullptr,0},
                         {"scoped-readonly",nullptr,0},{"lexical-shadow",nullptr,0},{"branch-readonly",nullptr,0},
                         {"local-escape","CX2004",4},{"alias-escape","CX2004",5},
                         {"temp-escape","CX2004",3},{"param-escape","CX2004",3},
                         {"nested-escape","CX2004",6},{"unknown-reference","CXN0001",3},
                         {"mutable-owner","CX2008",5},{"mutable-reference","CX2001",6},
                         {"alias-chain","CXN0001",5},{"temporary-binding","CXN0001",3},
                         {"arithmetic",nullptr,0},{"external","CXN0001",4},
                         {"recurse","CXN0001",3},{"fallthrough","CXN0001",2},
                         {"spoof-builtin","CXN0001",17},{"loop-unsupported",nullptr,0},
                         {"global-read","CXN0001",2},{"unsequenced","CXN0001",4},
                         {"arithmetic-hazards","CXN0001",2},
                         // CFG initialization is independently required.
                         {"uninitialized",nullptr,0},{"branch-uninitialized",nullptr,0},{"borrow-uninitialized",nullptr,0}};
    std::size_t plain_conversion_checks=0;
    for(const auto& c:cases) {
        const auto path=std::string(argv[1])+"/"+c.name+".cpp";
        PreprocessorOptions options;options.cxx_edition=std::string(c.name)=="edition-delete-reason" ? 26 : (std::string(c.name)=="cfg-named-jumps" || std::string(c.name)=="cfg-named-uninit" ? 29 : 23);options.strict=true;
        // The native driver enables the parser's legacy extended grammar
        // bit for C++20 designated initializers. No host frontend,
        // predefines or system paths are supplied to this direct unit.
        if(std::string(c.name).starts_with("union-"))options.hosted=true;
        options.literals=ReadLanguageMode(options.cxx_edition==29 ? "c++29" : (options.cxx_edition==26 ? "c++26" : "c++23")).literals;
        if(std::string(c.name).starts_with("sdk-s16-"))options.include_paths.push_back(argv[2]);
        syntax::SyntaxUnit unit(options,path);
        if(!unit.parse()){std::cerr<<c.name<<": "<<unit.error()<<'\n';return 1;}
        sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
        graph.names.reserve(unit.counters().bindings);
        sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
        analyzer.set_hosted(options.hosted);analyzer.set_source_language(options);analyzer.set_number_dialect(options.literals);
        analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
        analyzer.set_source_positions(&unit.positions());
        try { analyzer.analyze(unit.tree()); }
        catch(const sema::SemanticError& e) {std::cerr<<c.name<<": "<<unit.describe(e.location(),e.what())<<'\n';return 1;}
        const auto result=sema::CheckNativeStrictScope(unit.tree(),unit.builtin_begin(),unit.builtin_end(),graph,options.cxx_edition,analyzer);
        bool observed=false;
        for(const auto& finding:result.findings){
            const auto line=finding.location==UINT32_MAX ? 0 : unit.positions().line_of(finding.location);
            std::cout<<c.name<<" "<<finding.code<<" "<<line<<" "<<finding.message<<"\n";
            if(c.code && finding.code==c.code && line==c.line) observed=true;
            if(std::string(c.name)=="no-definition" || std::string(c.name)=="template-generic-only")assert(finding.location==UINT32_MAX);
        }
        if(std::string(c.name)=="no-definition" || std::string(c.name)=="template-generic-only")assert(result.functions==0);
        else assert(result.functions>0 && result.statements>0 && result.returns>0);
        if(c.code)assert(observed);
        else {assert(result.findings.empty());assert(result.type_identity_checks>0);}
        if(std::string(c.name)=="named-alias" || std::string(c.name)=="typedef-using" ||
           std::string(c.name)=="qualified-readonly" || std::string(c.name)=="repeated-same-alias")
            assert(result.lookup_identity_checks>0 && result.type_identity_checks>result.lookup_identity_checks);
        if(std::string(c.name)=="arithmetic-hazards") {
            for(uint64_t line:{2u,3u,10u}) {
                bool hit=false;
                for(const auto& item:result.findings)
                    if(item.code==(line==10?"CX3009":"CXN0001") && item.unsupported==(line!=10) &&
                       unit.positions().line_of(item.location)==line)hit=true;
                assert(hit);
            }
            // Other dynamic operations now require the actual physical
            // integer proof, tested independently without source failures
            // preempting it in native_language_rules_cli.
            assert(result.arithmetic_functions.size()==6);
        }
        if(std::string(c.name)=="arithmetic" || std::string(c.name)=="template-unsafe-arithmetic" || std::string(c.name)=="edition-auto-unsafe")
            assert(result.arithmetic_functions.size()==1);
        if(std::string(c.name)=="object-field-value")assert(result.object_layout_checks==1 && result.object_lifetime_checks==2 && result.member_access_checks==6 && result.checked_objects.size()==2);
        if(std::string(c.name)=="object-partial-init" || std::string(c.name)=="object-uninitialized-field" ||
           std::string(c.name)=="object-const-read" || std::string(c.name)=="object-branch-field")
            assert(result.object_layout_checks==1 && result.object_lifetime_checks==1 && result.member_access_checks==2 && result.checked_objects.size()==1);
        if(std::string(c.name)=="object-loop-init" || std::string(c.name)=="first-byte-class")
            assert(result.object_layout_checks==1 && result.object_lifetime_checks==1 && result.member_access_checks==1 && result.checked_objects.size()==1);
        if(std::string(c.name)=="object-first-byte-union")
            assert(result.object_layout_checks==1 && result.union_layout_checks==1 && result.checked_objects.empty());
        if(std::string(c.name)=="object-virtual-dispatch")
            assert(result.object_layout_checks==0 && result.checked_objects.empty());
        if(std::string(c.name)=="union-active-switch")
            assert(result.union_layout_checks==1 && result.union_lifetime_checks==1 && result.union_write_checks==1 && result.union_read_checks==2);
        if(std::string(c.name)=="union-active-join")
            assert(result.union_layout_checks==1 && result.union_lifetime_checks==1 && result.union_write_checks==2 && result.union_merge_checks==1 && result.union_read_checks==1);
        if(std::string(c.name)=="union-mixed-width")
            assert(result.union_layout_checks==0 && result.checked_objects.empty());
        if(std::string(c.name)=="array-fixed-read-write")
            assert(result.array_alias_checks==1 && result.array_layout_checks==1 &&
                   result.array_lifetime_checks==1 && result.array_bounds_checks==3 &&
                   result.array_read_checks==2 && result.array_write_checks==1 && result.checked_objects.size()==1);
        if(std::string(c.name)=="byte-fixed-read-write")
            assert(result.array_alias_checks==1 && result.array_layout_checks==1 &&
                   result.array_lifetime_checks==1 && result.array_bounds_checks==6 &&
                   result.array_read_checks==4 && result.array_write_checks==2 &&
                   result.byte_read_checks==4 && result.byte_write_checks==2 && result.checked_objects.size()==1);
        if(std::string(c.name)=="byte-fixed-large")
            assert(result.byte_read_checks==2 && result.byte_write_checks==1 && result.checked_objects.size()==1);
        assert(result.object_call_checks==0);
        if(std::string(c.name)=="cfg-counted" || std::string(c.name)=="cfg-do-init" ||
           std::string(c.name)=="cfg-break-uninit")assert(result.loop_proof_checks==1 && result.control_transfer_checks==1);
        if(std::string(c.name)=="cfg-named-jumps")assert(result.loop_proof_checks==2 && result.control_transfer_checks==2);
        if(std::string(c.name)=="cfg-named-uninit")assert(result.loop_proof_checks==2 && result.control_transfer_checks==1);
        if(std::string(c.name)=="loop-unsupported" || std::string(c.name)=="cfg-zero-uninit")
            assert(result.loop_proof_checks==1 && result.control_transfer_checks==0);
        if(std::string(c.name)=="cfg-unproved-while" || std::string(c.name)=="cfg-loop-unknown-bound")
            assert(result.loop_proof_checks==0);
        if(std::string(c.name)=="edition-auto-copy")assert(result.edition_feature_checks==2);
        if(std::string(c.name)=="edition-delete-reason" || std::string(c.name)=="edition-alias-init" || std::string(c.name)=="edition-if-consteval" ||
           std::string(c.name)=="edition-if-not-consteval" || std::string(c.name)=="edition-auto-uninit" ||
           std::string(c.name)=="edition-if-runtime-uninit")assert(result.edition_feature_checks==1);
        if(std::string(c.name)=="edition-alias-unsupported")assert(result.edition_feature_checks==0);
        if(std::string(c.name)=="constexpr-value" || std::string(c.name)=="constexpr-negative-value")
            assert(result.constant_value_checks==1 && result.constant_call_checks==0);
        if(std::string(c.name)=="constexpr-call" || std::string(c.name)=="consteval-call")
            assert(result.constant_value_checks==1 && result.constant_call_checks==1);
        if(std::string(c.name)=="constexpr-reuse")assert(result.constant_value_checks==2 && result.constant_call_checks==2);
        if(std::string(c.name)=="sdk-s16-header-safe")
            assert(result.sdk_inert_type_alias_checks>0 && result.runtime_call_checks==1 &&
                result.noexcept_function_checks==1);
        if(std::string(c.name)=="sdk-s16-header-wide" || std::string(c.name)=="sdk-s16-header-size")
            assert(result.sdk_inert_type_alias_checks>0);
        if(std::string(c.name)=="runtime-noexcept-call")
            assert(result.runtime_function_checks==2 && result.runtime_call_checks==1 &&
                result.noexcept_function_checks==1 && result.noexcept_expression_checks==1);
        if(std::string(c.name)=="runtime-noexcept-query")
            assert(result.runtime_function_checks==1 && result.runtime_call_checks==0 &&
                result.noexcept_function_checks==0 && result.noexcept_expression_checks==2);
        if(std::string(c.name)=="consteval-nested")assert(result.constant_value_checks==2 && result.constant_call_checks==1);
        if(std::string(c.name)=="constexpr-runtime")assert(result.constant_value_checks==0 && result.constant_call_checks==0);
        if(std::string(c.name)=="constrained-type")assert(result.constraint_selection_checks==2 && result.template_instance_checks==1 && result.template_instance_reuses==1);
        if(std::string(c.name)=="constrained-head" || std::string(c.name)=="constrained-trailing" || std::string(c.name)=="constraint-unsafe-body")
            assert(result.constraint_selection_checks==1 && result.template_instance_checks==1);
        if(std::string(c.name)=="constraint-subsumption")assert(result.constraint_selection_checks==1 && result.normalized_constraint_selection_checks==1 && result.template_instance_checks==1);
        if(std::string(c.name)=="explicit-specialization")assert(result.specialization_checks==1 && result.template_instance_checks==1);
        if(std::string(c.name)=="constrained-specialization")assert(result.specialization_checks==1 && result.constraint_selection_checks==1 && result.template_instance_checks==0);
        if(std::string(c.name)=="specialization-unsafe")assert(result.specialization_checks==1 && result.template_instance_checks==0);
        if(std::string(c.name)=="constraint-escape")assert(result.template_instance_checks==1);
        if(std::string(c.name)=="constraint-unsupported-arg")assert(result.template_instance_checks==0);
        if(std::string(c.name)=="template-identity" || std::string(c.name)=="template-readonly" || std::string(c.name)=="template-uninit")
            assert(result.template_instance_checks==1 && result.template_call_checks==1 && result.template_instance_reuses==0);
        if(std::string(c.name)=="template-reuse")assert(result.template_instance_checks==1 && result.template_call_checks==3 && result.template_instance_reuses==2);
        if(std::string(c.name)=="template-two-types" || std::string(c.name)=="template-transitive")
            assert(result.template_instance_checks==2 && result.template_call_checks==2 && result.template_instance_reuses==0);
        if(std::string(c.name)=="template-unsafe-arithmetic" || std::string(c.name)=="template-escape" || std::string(c.name)=="template-recursion")
            assert(result.template_instance_checks==1);
        if(std::string(c.name)=="template-pointer-argument" || std::string(c.name)=="template-generic-only")assert(result.template_instance_checks==0);
        if(std::string(c.name)=="conversion-unwrapped")plain_conversion_checks=result.conversion_checks;
        if(std::string(c.name)=="conversion-wrapped")assert(plain_conversion_checks>0 && result.conversion_checks==plain_conversion_checks);
        if(std::string(c.name)=="overload-exact")assert(result.selected_call_checks==3 && result.conversion_checks>0);
        if(std::string(c.name)=="overload-converted-literal")assert(result.selected_call_checks==1 && result.conversion_checks>0);
        if(std::string(c.name)=="runtime-call-conversion")assert(result.selected_call_checks==1 && result.conversion_checks>0);
        if(std::string(c.name)=="readonly-local" || std::string(c.name)=="scoped-readonly")assert(result.reference_bindings==1);
        if(std::string(c.name)=="lexical-shadow" || std::string(c.name)=="branch-readonly")assert(result.reference_bindings==2);
        if(std::string(c.name)=="direct-call" || std::string(c.name)=="branch-initialized")assert(result.functions==2);
        std::cout<<c.name<<" functions="<<result.functions<<" statements="<<result.statements
                 <<" expressions="<<result.expressions<<" refs="<<result.reference_bindings<<" sequences="<<result.conversion_checks<<" selectedCalls="<<result.selected_call_checks<<" instances="<<result.template_instance_checks<<" templateCalls="<<result.template_call_checks<<" reuses="<<result.template_instance_reuses<<" constraintSelections="<<result.constraint_selection_checks<<" normalized="<<result.normalized_constraint_selection_checks<<" specializations="<<result.specialization_checks<<" constantValues="<<result.constant_value_checks<<" constantCalls="<<result.constant_call_checks<<" editionFeatures="<<result.edition_feature_checks<<" loopProofs="<<result.loop_proof_checks<<" transfers="<<result.control_transfer_checks<<" objectLayouts="<<result.object_layout_checks<<" objectLifetimes="<<result.object_lifetime_checks<<" memberAccess="<<result.member_access_checks<<" objectCalls="<<result.object_call_checks<<" sdkInertAliases="<<result.sdk_inert_type_alias_checks<<" PASS\n";
    }
    for(const auto* name:{"abi-ms-abi","abi-gnu-convention","abi-clang-convention"}) {
        const auto path=std::string(argv[1])+"/"+name+".cpp";
        PreprocessorOptions options;options.cxx_edition=23;options.strict=true;
        options.literals=ReadLanguageMode("c++23").literals;
        syntax::SyntaxUnit unit(options,path);
        assert(!unit.parse());
        assert(unit.error().find("unsupported Native calling convention")!=std::string::npos);
        std::cout<<name<<" "<<unit.error()<<" PASS\n";
    }
    // Independent rejection by the real Native typed lookup producer, before
    // Strict admission. Conflicting aliases and unresolved qualified names
    // must not be relabelled as a proved source or evaluated.
    struct FrontendCase { const char* name; uint64_t line; uint64_t column=0; const char* message=nullptr; };
    for(const auto& c:{FrontendCase{"duplicate-type",3},FrontendCase{"unknown-name",4},FrontendCase{"list-narrowing",3},FrontendCase{"ambiguous-overload",4},FrontendCase{"template-wrong-arg",3},FrontendCase{"template-deduced-mismatch",3},FrontendCase{"constraint-unsatisfied",4},FrontendCase{"constraint-ambiguous",6},
                       FrontendCase{"consteval-runtime-invalid",5,12,"an immediate invocation is not a constant expression"},
                       FrontendCase{"constexpr-overflow",3,25,"an arithmetic operation with an undefined result"},
                       FrontendCase{"constexpr-div-zero",3,25,"an arithmetic operation with an undefined result"},
                       FrontendCase{"constexpr-uninitialized",4,12,"a read of an object that is not initialized"},
                       FrontendCase{"consteval-recursion",3,21,"an immediate invocation is not a constant expression"},
                       FrontendCase{"constexpr-runtime-initializer",4,23,"a variable is not usable in a constant expression"},
                       FrontendCase{"edition-if-immediate-unsafe",2,27,"an arithmetic operation with an undefined result"}}) {
        const auto path=std::string(argv[1])+"/"+c.name+".cpp";
        PreprocessorOptions options;options.cxx_edition=23;options.strict=true;
        options.literals=ReadLanguageMode("c++23").literals;
        syntax::SyntaxUnit unit(options,path);
        assert(unit.parse());
        sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
        graph.names.reserve(unit.counters().bindings);
        sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
        analyzer.set_hosted(options.hosted);analyzer.set_source_language(options);analyzer.set_number_dialect(options.literals);
        analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
        analyzer.set_source_positions(&unit.positions());
        bool rejected=false;
        try { analyzer.analyze(unit.tree()); }
        catch(const sema::SemanticError& e) {
            assert(unit.positions().line_of(e.location())==c.line);
            if(c.column)assert(unit.positions().column_of(e.location())==c.column);
            if(c.message)assert(std::string(e.what()).find(c.message)!=std::string::npos);
            std::cout<<c.name<<" Native lookup rejection "<<unit.describe(e.location(),e.what())<<" PASS\n";
            rejected=true;
        }
        assert(rejected);
    }
}
