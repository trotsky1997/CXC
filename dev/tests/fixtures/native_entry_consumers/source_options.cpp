// SPDX-License-Identifier: Apache-2.0
#include "driver/toolchain.h"
#include "support/tool_errors.h"

int main() {
    using namespace driver;
    using target_model::Target;
    bool enabled = false;
    if (!trivial_auto_var_init_option("-ftrivial-auto-var-init=zero", enabled) || !enabled ||
        trivial_auto_var_init_option("-ftrivial-auto-var-init=pattern", enabled) || !enabled) return 1;
    if (!ms_anonymous_structs_option("-fno-ms-extensions", enabled) || enabled) return 2;
    if (!c_source_filename("a.c") || c_source_filename("a.cpp") || c_source_filename("a.C")) return 3;
    CEnvironment environment = CEnvironment::TargetDefault;
    if (!c_environment_option("-ffreestanding", environment) || environment != CEnvironment::Freestanding) return 4;
    PreprocessorOptions c;
    configure_source_language("", "", SourceExceptions::Default, c, true);
    if (c.language != SourceLanguage::C || c.c_edition != CEdition::C17 || c.modes.exceptions) return 5;
    configure_c_environment(c, Target::Linux, environment);
    if (!c.c_freestanding) return 6;
    try {
        configure_c_environment(c, Target::Wasm32, CEnvironment::Hosted);
        return 7;
    } catch (const InvocationError&) {}
    PreprocessorOptions cpp;
    configure_source_language("c++", "c++29", SourceExceptions::Default, cpp);
    if (cpp.cxx_edition != 29 || !cpp.strict || !cpp.modes.exceptions) return 8;
    try {
        configure_source_language("c", "c++23", SourceExceptions::Disabled, cpp);
        return 9;
    } catch (const InvocationError&) {}
    SourceLexOptions lex;
    if (!source_lex_option("--compile-device=cpu", lex) ||
        lex.compile_device != cxc::gpu_compile::Device::cpu) return 10;
    try {
        (void)source_lex_option("--compile-device=invalid", lex);
        return 11;
    } catch (const InvocationError&) {}
    ExtensionWarnings warnings = ExtensionWarnings::Disabled;
    bool system = false, narrow = false;
    if (!diagnostic_option("-pedantic-errors", warnings, system) ||
        !diagnostic_option("-pedantic", warnings, system) || warnings != ExtensionWarnings::Errors ||
        !diagnostic_option("-Wno-narrowing", warnings, system, &narrow) || !narrow) return 12;
    if (!fixed_x18_option("-fsanitize=address,shadow-call-stack", &enabled) || !enabled ||
        fixed_x18_option("-fsanitize=shadow-call-stack-extra")) return 13;
    FloatContract mode = FloatContract::Off;
    if (!float_contract_option("-ffast-math", mode) || mode != FloatContract::Fast ||
        !float_contract_option("-ffp-contract=on", mode) || mode != FloatContract::Scoped) return 14;
    uint8_t level = 0;
    if (!sse_option("-msse4", level) || level != 4 || !sse_option("-mno-sse4", level) || level != 2) return 15;
    std::vector<std::string> paths;
    if (!embed_directory_option("--embed-dir=data", &paths) || paths.size() != 1 || paths[0] != "data") return 16;
    try {
        (void)embed_directory_option("--embed-dir=", &paths);
        return 17;
    } catch (const InvocationError&) {}
    if (debug_info_request("-gz=zlib") != -1 || debug_info_request("-g") != 1 ||
        debug_info_request("-g0") || debug_type_request("-gline-tables-only") ||
        debug_type_request("-gstrict-dwarf") != -1 || debug_type_request("-g2") != 1) return 18;
    return 42;
}
