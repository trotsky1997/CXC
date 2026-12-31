#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check actual Native driver imports against the strong definitions of G1 providers."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

DEV = ROOT / "dev"
CASES = DEV / "tests/fixtures/native_entry_consumers"
DIRECT = {
    "cxc": ("native_descriptor_linux.hpp", "kernel.hpp", "native_descriptor_codes.hpp",
            "include/cx/checked_descriptor_result.hpp"),
    "cppgm": ("calendar_math.hpp", "include/cx/calendar.hpp", "include/cx/calendar_civil.hpp"),
}
# Physical names imported by the two driver objects in the selected Linux x64 ABI.
ROLES = {
    "native/target": (
        "_ZN6native12parse_targetERKSsRN12target_model6TargetE",
    ),
    "driver/native_module_bmi": (
        "_ZN6driver22read_native_module_bmiERKSsRNS_15NativeModuleBmiERNS_19NativeModuleBmiWorkERSsm",
    ),
    "driver/native_sdk_discovery": (
        "_ZN6driver19discover_native_sdkERKSsS1_bbbbbbbbb",
    ),
    "opt/optimizer": (
        "_ZN3opt18parse_inline_limitERKSsRNS_12InlineLimitsE",
        "_ZN3opt16optimize_programERN5lowir7ProgramERKNS_16OptimizerOptionsEPNS_14OptimizerStatsE",
        "_ZN3opt14describe_statsERKNS_14OptimizerStatsE",
    ),
    "lowir/program": (
        "_ZN5lowir7ProgramC1Ev",
        "_ZN5lowir7ProgramD1Ev",
    ),
    "sema/analyzer": (
        "_ZN4sema13SemanticGraphC1EbN12target_model6TargetE",
        "_ZN4sema8AnalyzerC1ERNS_13SemanticGraphER15IdentifierTableNS_12AnalysisModeE",
        "_ZN4sema8Analyzer15set_cxx_editionEhb",
        "_ZN4sema8Analyzer19set_source_languageERK19PreprocessorOptions",
        "_ZN4sema8Analyzer7analyzeERKN6syntax15TranslationUnitEPKSt6vectorINS_22NativeModuleImportSpecESaIS6_EEPS5_INS_25NativeModuleImportBindingESaISB_EEPS5_INS_22NativeModuleImportCallESaISF_EE",
    ),
    "lower/program_lowering": (
        "_ZN5lower15ProgramLowering10lower_unitERKN6syntax15TranslationUnitERN4sema13SemanticGraphERNS5_8AnalyzerEPSt6vectorINS0_18DefinitionIdentityESaISB_EEPSA_INS0_18ObjectSlotIdentityESaISF_EEPKSt13unordered_setIPKNS5_14VariableEntityESt4hashISM_ESt8equal_toISM_ESaISM_EEPKSJ_IPKNS1_4ExprESN_ISX_ESP_ISX_ESaISX_EEPSA_INS0_24IntegerOperationIdentityESaIS14_EEPKNS5_26NativeStrictUnexpectedPlanEPKNS5_28NativeExpectedProjectionPlanEPKNS5_26NativeExpectedProviderPlanEPN3cxc11gpu_compile22NativeProgramUnitSitesE",
        "_ZN5lower15ProgramLowering6finishEv",
        "_ZN5lower15ProgramLoweringC1ERN5lowir7ProgramE",
        "_ZN5lower15ProgramLoweringD1Ev",
    ),
    "driver/host_environment": (
        "_ZN6driver20add_host_environmentER19PreprocessorOptionsN12target_model6TargetENS_16StandardIncludesERKSsRSs",
        "_ZN6driver28configure_target_environmentER19PreprocessorOptionsN12target_model6TargetEb",
        "_ZN6driver19prune_include_pathsER19PreprocessorOptions",
        "_ZN6driver24select_standard_includesERKSsRNS_16StandardIncludesE",
    ),
    "driver/source_options": (
        "_ZN6driver10sse_optionERKSsRh",
        "_ZN6driver16fixed_x18_optionERKSsPb",
        "_ZN6driver17c_source_filenameERKSs",
        "_ZN6driver17diagnostic_optionERKSsR17ExtensionWarningsRbPb",
        "_ZN6driver17source_lex_optionERKSsR16SourceLexOptions",
        "_ZN6driver18debug_info_requestERKSs",
        "_ZN6driver18debug_type_requestERKSs",
        "_ZN6driver20c_environment_optionERKSsRNS_12CEnvironmentE",
        "_ZN6driver21float_contract_optionERKSsRNS_13FloatContractE",
        "_ZN6driver22embed_directory_optionERKSsPSt6vectorISsSaISsEE",
        "_ZN6driver23configure_c_environmentER19PreprocessorOptionsN12target_model6TargetENS_12CEnvironmentE",
        "_ZN6driver25configure_source_languageERKSsS1_NS_16SourceExceptionsER19PreprocessorOptionsb",
        "_ZN6driver27ms_anonymous_structs_optionERKSsRb",
        "_ZN6driver28trivial_auto_var_init_optionERKSsRb",
    ),
    "syntax/ast_printer": (
        "_ZN6syntax20PrintTranslationUnitERKNS_15TranslationUnitERN2cx6native12OutputStreamEN3cxc7support10DumpIndentE",
    ),
    "support/memory/arena": (
        "_ZN5ArenaD1Ev",
    ),
    "gpu_compile/stages": (
        "_ZN3cxc11gpu_compile17gpu_backend_builtEv",
    ),
    "lowir/validator": (
        "_ZN5lowir28validate_constructed_programERKNS_7ProgramERNS_10DiagnosticEb",
        "_ZN5lowir8describeERKNS_7ProgramERKNS_10DiagnosticE",
    ),
    "sema/class_templates": (
        "_ZN4sema8AnalyzerD1Ev",
    ),
    "sema/semantic_dump": (
        "_ZN4sema14PrintTypesDumpERKNS_13SemanticGraphERN2cx6native12OutputStreamE",
    ),
}


def symbols(obj, imports):
    result = set()
    for row in subprocess.check_output(["readelf", "-Ws", obj], text=True).splitlines():
        fields = row.split()
        if len(fields) != 8 or fields[4:6] != ["GLOBAL", "DEFAULT"]:
            continue
        if (fields[6] == "UND" if imports else fields[6].isdigit() and fields[3] == "FUNC"):
            result.add(fields[7])
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path, help="Linux x64 runner preserving paths and cwd")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(["-nostdinc", "-nostdinc++"])
    demand = set()
    for name, flags in (("cxc", ()), ("cppgm", ("-Dmain=cxc_native_main",))):
        required = [ROOT / "sdk/runtime" / path for path in DIRECT[name]]
        if name == "cppgm":
            required.append(check.decimal_header())
        entry = check.compile_source(DEV / (name + ".cpp"), required=required, flags=flags)
        demand.update(symbols(entry, True))
    objects = {}
    covered = set()
    for provider, roles in ROLES.items():
        required = [check.decimal_header()] if provider == "opt/optimizer" else []
        obj = check.compile_source(DEV / "src" / (provider + ".cpp"), required=required)
        objects[provider] = obj
        matches = demand & symbols(obj, False)
        require(matches == set(roles), f"unexpected import/definition intersection in {provider}: {matches ^ set(roles)}")
        require(matches.isdisjoint(covered), f"duplicate definition in {provider}")
        covered.update(matches)
    (check.work / "resolved.txt").write_text("".join(symbol + "\n" for symbol in sorted(covered)))
    print(len(covered), "distinct imported definitions")
    target = check.compile_source(DEV / "src/target/target.cpp", "target_impl")
    check.link_and_run("targets", [objects["native/target"], target, check.compile_source(CASES / "target_matrix.cpp")])
    check.link_and_run("bmi", [objects["driver/native_module_bmi"], check.compile_source(CASES / "bmi_roundtrip.cpp")])

    options = check.compile_source(CASES / "source_options.cpp", "test_source_options")
    check.link_and_run("options", [objects["driver/source_options"], options])

    report = check.compile_source(CASES.parent / "native_report_transport/main.cpp", "report",
                                  required=[DEV / "src/support/json_string.h", DEV / "src/driver/native_strict_report.h"])
    check.link_and_run("report", [report])
    raw = (check.work / "report.jsonl").read_bytes()
    policy, diagnostic, summary = map(json.loads, raw.splitlines())
    require(policy["kind"] == "policy" and policy["cxxEdition"] == 29 and not policy["fullStrict"] and
            diagnostic == {"kind": "diagnostic", "code": "CXN0001", "message": "A\0B\n\t\x1f",
                           "file": 'a\\b"c', "line": 2**32, "column": 17, "unsupported": True} and
            summary["kind"] == "summary" and summary["errors"] == 1 and not summary["accepted"] and
            not (check.work / "unused").exists() and not list(check.work.glob(".cxc-output-*")),
            "invalid Native Strict report or leaked output")
    # Captured with the same fixture against the production hosted writer.
    require(hashlib.sha256(raw).hexdigest() == "73c8dd978de3ea2d28ef9aa0abc077e19d6e1de857f7084b569c55e32d1029cd",
            "Native report differs from hosted bytes")


if __name__ == "__main__":
    main()
