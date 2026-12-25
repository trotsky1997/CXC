// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_output_transaction.h"
#include "support/json_string.h"
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace driver {
struct NativeStrictDiagnostic {
    std::string code, message, file;
    uint64_t line = 0, column = 0;
    bool unsupported = false;
};

struct NativeStrictReport {
    std::size_t functions = 0;
    unsigned cxx_edition = 0;
    std::size_t edition_feature_checks = 0;
    std::size_t loop_proof_checks = 0, control_transfer_checks = 0;
    std::size_t object_layout_checks=0, object_lifetime_checks=0, member_access_checks=0, object_call_checks=0;
    std::size_t object_memory_regions=0, object_field_reads=0, object_field_writes=0;
    std::uint64_t cfg_nodes = 0, cfg_edges = 0, cfg_work_steps = 0, cfg_edge_work_steps = 0;
    std::uint64_t cfg_rounds = 0, cfg_blocks = 0, cfg_instructions = 0;
    std::uint64_t cfg_schedule_node_steps = 0, cfg_schedule_edge_steps = 0;
    bool validated_lowir = false, validated_machine = false, validated_object = false;
    std::uint64_t machine_functions=0, machine_instructions=0, machine_code_bytes=0, machine_branch_checks=0;
    std::uint64_t machine_relocation_checks=0, machine_section_checks=0, machine_symbol_checks=0;
    std::uint64_t machine_mir_instructions=0, machine_pruned_functions=0, object_bytes=0;
    std::size_t source_functions_checked = 0, constant_only_functions = 0;
    // Actual function records associated with a checked source entity. Never
    // serialized as a count-only substitute for LowIR body verification.
    std::vector<uint32_t> runtime_function_indices;
    std::size_t statements = 0, expressions = 0, returns = 0, reference_bindings = 0, builtin_declarations_skipped = 0;
    std::size_t initialized_functions = 0;
    std::size_t initialization_partitions = 0, closed_alias_reads = 0;
    std::size_t type_identity_checks = 0, lookup_identity_checks = 0;
    std::size_t conversion_checks = 0, selected_call_checks = 0;
    std::size_t template_instance_checks = 0, template_call_checks = 0, template_instance_reuses = 0;
    std::size_t constraint_selection_checks = 0, specialization_checks = 0, normalized_constraint_selection_checks = 0;
    std::size_t constant_value_checks = 0, constant_call_checks = 0;
    std::vector<NativeStrictDiagnostic> findings;

    bool source_accepted() const { return findings.empty() && functions != 0 &&
        initialized_functions == functions &&
        functions + constant_only_functions == source_functions_checked &&
        validated_lowir && cfg_nodes >= functions && cfg_work_steps >= cfg_nodes &&
        (!object_memory_regions || (object_layout_checks && object_lifetime_checks)); }
    bool accepted() const { return source_accepted() && validated_machine && validated_object &&
        machine_functions && machine_functions<=functions && machine_instructions>=machine_functions &&
        machine_code_bytes>=machine_instructions && machine_mir_instructions && object_bytes>=machine_code_bytes &&
        machine_section_checks && machine_symbol_checks>=machine_functions; }

    bool write(std::ostream& out) const {
        out << "{\"kind\":\"policy\",\"schema\":\"cxc.native.safety.v1\",\"mode\":1,"
               "\"backend\":\"native\",\"frontend\":\"CXCfronted\",\"scope\":\"native-machine-scope-v1\",\"fullStrict\":false,\"cxxEdition\":"
            << cxx_edition << "}\n";
        for (const auto& d : findings) {
            out << "{\"kind\":\"diagnostic\",\"code\":"; support::write_json_string(out,d.code);
            out << ",\"file\":"; support::write_json_string(out,d.file);
            out << ",\"line\":" << d.line << ",\"column\":" << d.column;
            out << ",\"message\":"; support::write_json_string(out,d.message);
            out << ",\"unsupported\":" << (d.unsupported ? "true" : "false") << "}\n";
        }
        out << "{\"kind\":\"summary\",\"functions\":" << functions
            << ",\"sourceFunctionsChecked\":" << source_functions_checked
            << ",\"constantOnlyFunctions\":" << constant_only_functions
            << ",\"statements\":" << statements << ",\"expressions\":" << expressions
            << ",\"returns\":" << returns << ",\"referenceBindings\":" << reference_bindings
            << ",\"builtinDeclarationsSkipped\":" << builtin_declarations_skipped
            << ",\"unsafe\":0,\"errors\":" << findings.size()
            << ",\"initializedFunctions\":" << initialized_functions
            << ",\"initializationPartitions\":" << initialization_partitions
            << ",\"closedAliasReads\":" << closed_alias_reads
            << ",\"typeIdentityChecks\":" << type_identity_checks
            << ",\"lookupIdentityChecks\":" << lookup_identity_checks
            << ",\"conversionChecks\":" << conversion_checks
            << ",\"selectedCallChecks\":" << selected_call_checks
            << ",\"templateInstanceChecks\":" << template_instance_checks
            << ",\"templateCallChecks\":" << template_call_checks
            << ",\"templateInstanceReuses\":" << template_instance_reuses
            << ",\"constraintSelectionChecks\":" << constraint_selection_checks
            << ",\"specializationChecks\":" << specialization_checks
            << ",\"normalizedConstraintSelectionChecks\":" << normalized_constraint_selection_checks
            << ",\"constantValueChecks\":" << constant_value_checks
            << ",\"constantCallChecks\":" << constant_call_checks
            << ",\"editionFeatureChecks\":" << edition_feature_checks
            << ",\"loopProofChecks\":" << loop_proof_checks
            << ",\"controlTransferChecks\":" << control_transfer_checks
            << ",\"objectLayoutChecks\":" << object_layout_checks
            << ",\"objectLifetimeChecks\":" << object_lifetime_checks
            << ",\"memberAccessChecks\":" << member_access_checks
            << ",\"objectCallChecks\":" << object_call_checks
            << ",\"objectMemoryRegions\":" << object_memory_regions
            << ",\"objectFieldReads\":" << object_field_reads
            << ",\"objectFieldWrites\":" << object_field_writes
            << ",\"cfgNodes\":" << cfg_nodes
            << ",\"cfgEdges\":" << cfg_edges
            << ",\"cfgWorkSteps\":" << cfg_work_steps
            << ",\"cfgEdgeWorkSteps\":" << cfg_edge_work_steps
            << ",\"cfgRounds\":" << cfg_rounds
            << ",\"cfgScheduleNodeSteps\":" << cfg_schedule_node_steps
            << ",\"cfgScheduleEdgeSteps\":" << cfg_schedule_edge_steps
            << ",\"cfgBlocks\":" << cfg_blocks
            << ",\"cfgInstructions\":" << cfg_instructions
            << ",\"validatedLowIR\":" << (validated_lowir ? "true" : "false")
            << ",\"machineFunctions\":" << machine_functions
            << ",\"machineInstructions\":" << machine_instructions
            << ",\"machineCodeBytes\":" << machine_code_bytes
            << ",\"machineBranchChecks\":" << machine_branch_checks
            << ",\"machineRelocationChecks\":" << machine_relocation_checks
            << ",\"machineSectionChecks\":" << machine_section_checks
            << ",\"machineSymbolChecks\":" << machine_symbol_checks
            << ",\"machineMirInstructions\":" << machine_mir_instructions
            << ",\"machinePrunedFunctions\":" << machine_pruned_functions
            << ",\"objectBytes\":" << object_bytes
            << ",\"validatedMachine\":" << (validated_machine ? "true" : "false")
            << ",\"validatedObject\":" << (validated_object ? "true" : "false")
            << ",\"accepted\":" << (accepted() ? "true" : "false") << "}\n";
        return !!out;
    }
    bool publish(const std::string& path) const {
        if (path.empty()) return true;
        NativeOutputTransaction file(path);
        return file.open() && write(file.output()) && file.commit();
    }
};
}
