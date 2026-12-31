# SPDX-License-Identifier: Apache-2.0
"""Physical imports, with source sizes pinned only for the historical CP144 replay."""
# Exact physical CPPgm UND role identities, not hypothetical maintenance imports.
spec=[
 ("native_compile_facts","gpu_compile/native_compile_facts",3051,["_ZN3cxc11gpu_compile23same_compile_facts_pathERKSsS2_"]),
 ("lookup","sema/lookup",48483,["_ZN4sema10NameLookup7reserveEj"]),
 ("syntax_unit","syntax/syntax_unit",8356,["_ZN6syntax10SyntaxUnit21inspect_module_sourceERNS_20ModuleIntentDocumentEbb",
    "_ZN6syntax10SyntaxUnit5parseEv","_ZN6syntax10SyntaxUnitC1ERK19PreprocessorOptionsRKSsbP23NativeTuDependencyFactsPSiPKN6driver19NativeCpp2SourceMapE",
    "_ZNK6syntax10SyntaxUnit6locateERK13InternalError"]),
 ("aarch64_environment","driver/aarch64_environment",4571,["_ZN6driver19add_aarch64_headersER19PreprocessorOptionsRKSsS3_NS_16StandardIncludesE"]),
 ("wasm_environment","driver/wasm_environment",3319,["_ZN6driver16add_wasm_headersER19PreprocessorOptionsRKSsS3_NS_16StandardIncludesE"]),
 ("wasm_link_options","driver/wasm_link_options",890,["_ZN6driver22parse_wasm_link_optionERKSt6vectorISsSaISsEERmRN7backend15WasmLinkOptionsE"]),
 ("host_link","driver/host_link",3558,["_ZN6driver22parse_host_link_optionERKSt6vectorISsSaISsEERmmPNS_15HostLinkOptionsE"]),
 ("parser_state","syntax/parser_state",16648,["_ZNK6syntax11ParserState8countersEv"]),
]
