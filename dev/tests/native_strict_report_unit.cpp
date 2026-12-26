// SPDX-License-Identifier: Apache-2.0
#include "driver/native_strict_report.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <sstream>

int main(int argc, char** argv) {
    assert(argc == 2);
    driver::NativeStrictReport report;
    assert(!report.accepted());
    report.functions = 2;
    report.cxx_edition = 26;
    report.edition_feature_checks = 3;
    report.source_functions_checked = 3;
    report.constant_only_functions = 1;
    report.initialized_functions = 1;
    assert(!report.accepted());
    report.initialized_functions = 2;
    report.initialization_partitions = 2;
    report.conversion_checks = 7;
    report.selected_call_checks = 3;
    report.template_instance_checks = 2;
    report.template_call_checks = 5;
    report.template_instance_reuses = 3;
    report.constraint_selection_checks = 2;
    report.specialization_checks = 1;
    report.normalized_constraint_selection_checks = 1;
    report.constant_value_checks = 3;
    report.constant_call_checks = 2;
    assert(!report.accepted());
    report.validated_lowir = true;
    report.cfg_nodes = 8;
    report.cfg_edges = 7;
    report.cfg_work_steps = 24;
    report.cfg_edge_work_steps = 21;
    report.cfg_rounds = 3;
    report.cfg_schedule_node_steps = 15;
    report.cfg_schedule_edge_steps = 12;
    report.cfg_blocks = 4;
    report.cfg_instructions = 6;
    assert(report.source_accepted() && !report.accepted());
    report.validated_machine=true;report.validated_object=true;
    report.machine_functions=2;report.machine_instructions=8;report.machine_code_bytes=24;
    report.machine_branch_checks=2;report.machine_relocation_checks=1;report.machine_section_checks=3;
    report.machine_symbol_checks=4;report.machine_mir_instructions=7;report.object_bytes=400;
    assert(!report.accepted());
    report.validated_abi=true;report.abi_functions=2;report.abi_return_checks=2;
    report.abi_calls=1;report.abi_parameter_checks=8;report.abi_register_arguments=6;
    report.abi_stack_arguments=2;report.abi_stack_argument_bytes=16;
    report.abi_symbol_checks=2;report.abi_mangled_symbols=1;report.abi_c_linkage_symbols=1;
    report.loop_proof_checks = 1;
    report.control_transfer_checks = 2;
    assert(report.accepted());
    --report.cfg_work_steps;
    assert(report.accepted());
    report.cfg_work_steps = 7;
    assert(!report.accepted());
    report.cfg_work_steps = 24;
    report.object_memory_regions=2;
    assert(!report.accepted());
    report.object_layout_checks=1;
    report.object_lifetime_checks=1;
    report.member_access_checks=2;
    report.object_field_reads=1;
    report.object_field_writes=1;
    assert(report.accepted());
    // Exact accounting: a verified empty selector primary is not an alias.
    // Missing, excess, underflow and unrelated partial counts remain refused.
    report.type_only_template_checks=4;report.type_only_template_alias_checks=3;
    report.type_only_template_partial_checks=2;
    assert(!report.accepted());
    report.type_only_selector_empty_primary_checks=1;
    assert(report.accepted());
    report.type_only_selector_empty_primary_checks=2;
    assert(!report.accepted());
    report.type_only_selector_empty_primary_checks=1;
    report.type_only_template_alias_checks=5;
    assert(!report.accepted());
    report.type_only_template_alias_checks=3;
    report.type_only_template_partial_checks=5;
    assert(!report.accepted());
    report.type_only_template_partial_checks=2;
    assert(report.accepted());
    report.same_type_primary_checks=1;
    report.same_type_concrete_checks=6;
    report.same_type_value_checks=6;
    assert(!report.accepted()); // no verified matching partial
    report.same_type_partial_checks=1;
    assert(report.accepted());
    report.same_type_value_checks=5;
    assert(!report.accepted()); // missing inherited value proof
    report.same_type_value_checks=6;
    report.same_type_partial_checks=2;
    assert(!report.accepted()); // more partials than primary identities
    report.same_type_partial_checks=1;
    assert(report.accepted());
    report.cv_composition_forward_checks=2;
    assert(!report.accepted());
    report.cv_composition_pattern_checks=2;
    report.cv_composition_concrete_checks=10;
    report.cv_composition_result_checks=11;
    assert(!report.accepted());
    report.cv_composition_result_checks=10;
    assert(report.accepted());
    report.unary_type_primary_checks=3;report.unary_type_partial_checks=2;
    assert(!report.accepted());
    report.unary_type_partial_checks=3;report.unary_type_concrete_checks=15;report.unary_type_value_checks=14;
    assert(!report.accepted());
    report.unary_type_value_checks=15;report.unary_const_checks=7;report.unary_lvalue_checks=4;report.unary_rvalue_checks=3;
    assert(!report.accepted());
    report.unary_rvalue_checks=4;assert(report.accepted());
    report.unary_const_checks=16;assert(!report.accepted());
    report.unary_const_checks=7;assert(report.accepted());
    report.reference_or_concrete_checks=10;report.reference_or_operand_checks=20;report.reference_or_value_checks=10;
    assert(!report.accepted());
    report.reference_or_pattern_checks=1;assert(report.accepted());
    report.reference_or_operand_checks=19;assert(!report.accepted());
    report.reference_or_operand_checks=21;assert(!report.accepted());
    report.reference_or_operand_checks=20;report.reference_or_value_checks=9;assert(!report.accepted());
    report.reference_or_value_checks=10;assert(report.accepted());
    std::ostringstream out;
    assert(report.write(out));
    assert(out.str().find("\"typeOnlySelectorEmptyPrimaryChecks\":1")!=std::string::npos);
    assert(out.str().find("\"sameTypeValueChecks\":6")!=std::string::npos);
    assert(out.str().find("\"sourceFunctionsChecked\":3") != std::string::npos);
    assert(out.str().find("\"constantOnlyFunctions\":1") != std::string::npos);
    assert(out.str().find("\"cxxEdition\":26") != std::string::npos);
    assert(out.str().find("\"editionFeatureChecks\":3") != std::string::npos);
    assert(out.str().find("\"validatedLowIR\":true") != std::string::npos);
    assert(out.str().find("\"cfgWorkSteps\":24") != std::string::npos);
    assert(out.str().find("\"cfgEdgeWorkSteps\":21") != std::string::npos);
    assert(out.str().find("\"cfgScheduleNodeSteps\":15") != std::string::npos);
    assert(out.str().find("\"cfgScheduleEdgeSteps\":12") != std::string::npos);
    assert(out.str().find("\"loopProofChecks\":1") != std::string::npos);
    assert(out.str().find("\"controlTransferChecks\":2") != std::string::npos);
    assert(out.str().find("\"objectMemoryRegions\":2") != std::string::npos);
    assert(out.str().find("\"objectFieldReads\":1") != std::string::npos);
    assert(out.str().find("\"validatedMachine\":true") != std::string::npos);
    assert(out.str().find("\"validatedObject\":true") != std::string::npos);
    assert(out.str().find("\"objectBytes\":400") != std::string::npos);
    assert(out.str().find("\"validatedABI\":true") != std::string::npos);
    assert(out.str().find("\"abiStackArgumentBytes\":16") != std::string::npos);
    assert(out.str().find("\"accepted\":true") != std::string::npos);
    assert(out.str().find("\"frontend\":\"CXCfronted\"") != std::string::npos);
    assert(out.str().find("\"scope\":\"native-runtime-scope-v1\"") != std::string::npos);
    assert(out.str().find("\"fullStrict\":false") != std::string::npos);
    assert(out.str().find("\"conversionChecks\":7") != std::string::npos);
    assert(out.str().find("\"selectedCallChecks\":3") != std::string::npos);
    assert(out.str().find("\"templateInstanceChecks\":2") != std::string::npos);
    assert(out.str().find("\"templateCallChecks\":5") != std::string::npos);
    assert(out.str().find("\"templateInstanceReuses\":3") != std::string::npos);
    assert(out.str().find("\"constraintSelectionChecks\":2") != std::string::npos);
    assert(out.str().find("\"specializationChecks\":1") != std::string::npos);
    assert(out.str().find("\"normalizedConstraintSelectionChecks\":1") != std::string::npos);
    assert(out.str().find("\"constantValueChecks\":3") != std::string::npos);
    assert(out.str().find("\"constantCallChecks\":2") != std::string::npos);
    report.findings.push_back({"CXN0001","unknown \"quoted\"\nfield","x\\name.cpp",5,9,true});
    assert(!report.accepted());
    const auto path = std::filesystem::path(argv[1]) / "strict.jsonl";
    assert(report.publish(path.string()));
    std::ifstream input(path);
    std::string all{std::istreambuf_iterator<char>(input),{}};
    assert(all.find("\"unsupported\":true") != std::string::npos);
    assert(all.find("unknown \\\"quoted\\\"\\u000afield") != std::string::npos);
    assert(all.find("\"accepted\":false") != std::string::npos);
    const auto alias = std::filesystem::path(argv[1]) / "alias.jsonl";
    std::filesystem::create_symlink(path,alias);
    assert(!report.publish(alias.string()));
    const auto external = std::filesystem::path(argv[1]) / "external.lowir";
    { std::ofstream old(external); old << "previous"; }
    {
        driver::NativeOutputTransaction tx(external.string());
        std::string staged;
        assert(tx.stage_external(staged));
        assert(!tx.commit_external()); // no completed regular file
        std::ofstream payload(staged); payload << "new"; payload.close();
        assert(tx.commit_external());
    }
    std::ifstream committed(external);
    std::string content; committed >> content;
    assert(content == "new");
}
