#pragma once

#include "native/link/linker.h"

#include <cstdint>
#include <ostream>
#include <string>

namespace native { namespace link {
namespace link_facts_json_detail {

inline void write_string(std::ostream& out, const std::string& value)
{
    static const char hex[] = "0123456789abcdef";
    out.put('"');
    for (unsigned char c : value) {
        switch (c) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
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

inline const char* device_name(RelocationDevice device)
{
    switch (device) {
    case RelocationDevice::cpu: return "cpu";
    case RelocationDevice::gpu: return "gpu";
    case RelocationDevice::automatic: return "auto";
    }
    return "none";
}

// Write decimal JSON numbers regardless of the caller's stream formatting.
inline void write_count(std::ostream& out, std::uint64_t value)
{
    char digits[20];
    unsigned int pos = sizeof(digits);
    do {
        digits[--pos] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value);
    out.write(digits + pos, sizeof(digits) - pos);
}

} // namespace link_facts_json_detail

inline bool emit_link_facts(std::ostream& out, RelocationDevice requested,
                            const native::LinkStats& stats)
{
    using namespace link_facts_json_detail;
    out << "{\"schema\":\"cxc.native-link-facts.v1\",\"requested\":";
    write_string(out, device_name(requested));
    out << ",\"symbols\":{\"cpu\":";
    write_count(out, stats.device_symbol_cpu);
    out << ",\"gpu\":";
    write_count(out, stats.device_symbol_gpu);
    out << "},\"archives\":{\"cpu\":";
    write_count(out, stats.device_archive_cpu_queries);
    out << ",\"gpu\":";
    write_count(out, stats.device_archive_gpu_queries);
    out << ",\"selectedMembers\":";
    write_count(out, stats.device_archive_selected_members);
    out << "},\"relocations\":{\"cpu\":";
    write_count(out, stats.device_relocation_cpu);
    out << ",\"gpu\":";
    write_count(out, stats.device_relocation_gpu);
    out << ",\"pc64Cpu\":";
    write_count(out, stats.device_relocation_pc64_cpu);
    out << ",\"pc64Gpu\":";
    write_count(out, stats.device_relocation_pc64_gpu);
    out << ",\"fallbackSections\":";
    write_count(out, stats.device_relocation_fallback_sections);
    out << "},\"sectionBatches\":[";
    bool first = true;
    for (const auto& batch : stats.device_batches) {
        if (!first) out.put(',');
        first = false;
        out << "{\"section\":";
        write_string(out, batch.section);
        out << ",\"requested\":";
        write_string(out, device_name(batch.requested));
        out << ",\"device\":";
        write_string(out, batch.completed ? device_name(batch.used) : "none");
        out << ",\"completed\":" << (batch.completed ? "true" : "false");
        out << ",\"fallback\":" << (batch.fallback ? "true" : "false");
        if (!batch.reason.empty()) {
            out << ",\"reason\":";
            write_string(out, batch.reason);
        }
        out.put('}');
    }
    out << "]";
    if(stats.obligation.requested) {
        const auto& c=stats.obligation;
        if(!c.closed)return false;
        out << ",\"runtimeObligationClosure\":{\"schema\":\"cxc.native-runtime-obligations-link.v1\",\"closed\":true,\"caller\":";
        write_string(out,c.caller_path);
        out << ",\"providerArchive\":";write_string(out,c.input.selected_archive);
        out << ",\"providerMember\":\"alloc.obj\",\"runtimeArchive\":";
        write_string(out,c.input.runtime_archive);
        out << ",\"runtimeMember\":\"host.obj\",\"runtimeRelocationChecks\":";
        write_count(out,c.provider.runtime_relocation_checks);
        out << ",\"function\":";write_string(out,c.record.function);
        out << ",\"section\":";write_string(out,c.record.section);
        out << ",\"offset\":";write_count(out,c.record.offset);
        out << ",\"size\":";write_count(out,c.record.size);
        out << ",\"extent\":";write_count(out,c.record.extent);
        out << ",\"binding\":";write_count(out,c.record.binding);
        out << ",\"visibility\":";write_count(out,c.record.visibility);
        out << ",\"lowirCorrelation\":";write_count(out,c.record.lowir_correlation);
        out << ",\"providerSymbolChecks\":";write_count(out,c.provider.symbol_checks);
        out << ",\"sites\":[";
        const char* names[]={"malloc","free","cxcrt_allocate","cxcrt_deallocate"};
        for(unsigned i=0;i<4;++i) {
            if(i)out.put(',');
            const auto& r=c.sites[i];
            if(!r.observed)return false;
            out << "{\"targetName\":";write_string(out,names[i]);
            out << ",\"object\":";write_count(out,r.object);
            out << ",\"section\":";write_count(out,r.section);
            out << ",\"offset\":";write_count(out,r.offset);
            out << ",\"targetObject\":";write_count(out,r.target_object);
            out << ",\"targetSymbol\":";write_count(out,r.target_symbol);
            out << ",\"place\":";write_count(out,r.place);
            out << ",\"target\":";write_count(out,r.target);
            out << ",\"imageOffset\":";write_count(out,r.image_offset);
            out << ",\"field\":[";
            for(unsigned j=0;j<4;++j){if(j)out.put(',');write_count(out,r.field[j]);}
            out << "]}";
        }
        out << "]}";
    }
    if(stats.validated_inputs && stats.validated_image && requested==RelocationDevice::cpu) {
        out << ",\"proof\":{\"scope\":\"native-link-scope-v1\",\"target\":\"linux-x86_64\",\"linker\":\"cxclinker\","
               "\"accepted\":true,\"validatedInputs\":true,\"validatedImage\":true,"
               "\"runtimeScope\":\"native-runtime-scope-v1\",\"runtimeTlsStartup\":" << (stats.runtime.tls_startup?"true":"false")
               << ",\"runtimeThreadStateTls\":" << (stats.runtime.thread_state_tls?"true":"false")
               << ",\"runtimeMappedAllocation\":" << (stats.runtime.mapped_allocation?"true":"false")
               << ",\"runtimeWorkerLease\":" << (stats.runtime.worker_lease?"true":"false");
        if (!stats.shared.providers.empty()) {
            out << ",\"sharedReadback\":" << (stats.shared.readback?"true":"false")
                << ",\"sharedRuntimePath\":";
            write_string(out,stats.shared.runtime_path);
            out << ",\"sharedLibraries\":[";
            bool first=true;
            for (const auto& lib : stats.shared.providers) {
                if (!first) out.put(',');
                first=false;
                out << "{\"path\":"; write_string(out,lib.path);
                out << ",\"soname\":"; write_string(out,lib.soname);
                out << ",\"sha256\":"; write_string(out,lib.sha256);
                out << ",\"bytes\":"; write_count(out,lib.bytes);
                out << ",\"exports\":"; write_count(out,lib.exports);
                out.put('}');
            }
            out << "],\"sharedImports\":[";
            first=true;
            for (const auto& fn : stats.shared.functions) {
                if (!first) out.put(',');
                first=false;
                out << "{\"name\":"; write_string(out,fn.name);
                out << ",\"version\":"; write_string(out,fn.version);
                out << ",\"provider\":"; write_count(out,fn.provider);
                out.put('}');
            }
            out.put(']');
        }
        struct Field {const char* name;uint64_t count;};
        const Field fields[]={
            {"objects",stats.objects},{"archiveInputs",stats.archive_inputs},
            {"archiveMembersDecoded",stats.archive_member_decodes},{"archiveMembersSelected",stats.device_archive_selected_members},
            {"inputSectionsChecked",stats.input_sections_checked},{"inputSymbolsChecked",stats.input_symbols_checked},
            {"inputRelocationsChecked",stats.input_relocations_checked},{"sections",stats.sections},{"symbols",stats.symbols},
            {"relocations",stats.relocations},{"entryAddress",stats.entry_address},{"textBytes",stats.text_bytes},
            {"rodataBytes",stats.rodata_bytes},{"dataBytes",stats.data_bytes},{"bssBytes",stats.bss_bytes},
            {"executableBytes",stats.executable_bytes},
            {"runtimeMemberRequests",stats.runtime.member_requests},{"runtimeMemberHits",stats.runtime.member_hits},
            {"runtimeMembersBuilt",stats.runtime.members_built},{"runtimeCoreObjects",stats.runtime.core_objects},
            {"runtimeSupportObjects",stats.runtime.support_objects},{"runtimeEhMembers",stats.runtime.eh_members},
            {"runtimeRttiMembers",stats.runtime.rtti_members},{"runtimeTlsFileBytes",stats.runtime_tls_file_bytes},
            {"runtimeTlsMemoryBytes",stats.runtime_tls_memory_bytes},{"runtimeTlsBlockBytes",stats.runtime_tls_block_bytes},
            {"runtimeTlsRelocations",stats.runtime_tls_relocations},
            {"runtimeTlsAlignment",stats.runtime_tls_alignment},{"runtimeTlsControlBytes",stats.runtime_tls_control_bytes},
            {"runtimeThreadStateSymbols",stats.runtime_thread_state_symbols}};
        for(const auto& field:fields) {out << ',';write_string(out,field.name);out << ':';write_count(out,field.count);}
        if(!stats.sdk_root.empty()) {
            out << ",\"sdkScope\":\"native-sdk-installed-v1\",\"sdkRoot\":";
            write_string(out,stats.sdk_root);
            out << ",\"sdkSysroot\":";write_string(out,stats.sdk_sysroot);
            out << ",\"sdkRuntimeArchive\":";write_string(out,stats.sdk_runtime_archive);
            out << ",\"sdkRuntimeMembersDecoded\":";write_count(out,stats.sdk_runtime_members_decoded);
            out << ",\"sdkRuntimeMembersSelected\":";write_count(out,stats.sdk_runtime_members_selected);
            if(!stats.sdk_system_archive.empty()) {
                out << ",\"sdkSystemArchive\":";write_string(out,stats.sdk_system_archive);
                out << ",\"sdkSystemMembersDecoded\":";write_count(out,stats.sdk_system_members_decoded);
                out << ",\"sdkSystemMembersSelected\":";write_count(out,stats.sdk_system_members_selected);
            }
            if(!stats.sdk_process_archive.empty()) {
                out << ",\"sdkProcessArchive\":";write_string(out,stats.sdk_process_archive);
                out << ",\"sdkProcessMembersDecoded\":";write_count(out,stats.sdk_process_members_decoded);
                out << ",\"sdkProcessMembersSelected\":";write_count(out,stats.sdk_process_members_selected);
            }
            if(!stats.sdk_memory_archive.empty()) {
                out << ",\"sdkMemoryArchive\":";write_string(out,stats.sdk_memory_archive);
                out << ",\"sdkMemoryMembersDecoded\":";write_count(out,stats.sdk_memory_members_decoded);
                out << ",\"sdkMemoryMembersSelected\":";write_count(out,stats.sdk_memory_members_selected);
            }
            if(!stats.sdk_stdexcept_archive.empty()) {
                out << ",\"sdkStdexceptArchive\":";write_string(out,stats.sdk_stdexcept_archive);
                out << ",\"sdkStdexceptMembersDecoded\":";write_count(out,stats.sdk_stdexcept_members_decoded);
                out << ",\"sdkStdexceptMembersSelected\":";write_count(out,stats.sdk_stdexcept_members_selected);
            }
            if(!stats.sdk_worker_archive.empty()) {
                out << ",\"sdkWorkerArchive\":";write_string(out,stats.sdk_worker_archive);
                out << ",\"sdkWorkerMembersDecoded\":";write_count(out,stats.sdk_worker_members_decoded);
                out << ",\"sdkWorkerMembersSelected\":";write_count(out,stats.sdk_worker_members_selected);
            }
            if(!stats.sdk_system_error_archive.empty()) {
                out << ",\"sdkSystemErrorArchive\":";write_string(out,stats.sdk_system_error_archive);
                out << ",\"sdkSystemErrorMembersDecoded\":";write_count(out,stats.sdk_system_error_members_decoded);
                out << ",\"sdkSystemErrorMembersSelected\":";write_count(out,stats.sdk_system_error_members_selected);
            }

            if(!stats.sdk_fs_paths_archive.empty()) {
                out << ",\"sdkFsPathsArchive\":";write_string(out,stats.sdk_fs_paths_archive);
                out << ",\"sdkFsPathsMembersDecoded\":";write_count(out,stats.sdk_fs_paths_members_decoded);
                out << ",\"sdkFsPathsMembersSelected\":";write_count(out,stats.sdk_fs_paths_members_selected);
            }

            if(!stats.sdk_platform_archive.empty()) {
                out << ",\"sdkPlatformArchive\":";write_string(out,stats.sdk_platform_archive);
                out << ",\"sdkPlatformMembersDecoded\":";write_count(out,stats.sdk_platform_members_decoded);
                out << ",\"sdkPlatformMembersSelected\":";write_count(out,stats.sdk_platform_members_selected);
            }
            if(!stats.sdk_functional_archive.empty()) {
                out << ",\"sdkFunctionalArchive\":";write_string(out,stats.sdk_functional_archive);
                out << ",\"sdkFunctionalMembersDecoded\":";write_count(out,stats.sdk_functional_members_decoded);
                out << ",\"sdkFunctionalMembersSelected\":";write_count(out,stats.sdk_functional_members_selected);
            }
            if(!stats.sdk_output_archive.empty()) {
                out << ",\"sdkOutputArchive\":";write_string(out,stats.sdk_output_archive);
                out << ",\"sdkOutputMembersDecoded\":";write_count(out,stats.sdk_output_members_decoded);
                out << ",\"sdkOutputMembersSelected\":";write_count(out,stats.sdk_output_members_selected);
            }
            if(!stats.sdk_cstdlib_archive.empty()) {
                out << ",\"sdkCstdlibArchive\":";write_string(out,stats.sdk_cstdlib_archive);
                out << ",\"sdkCstdlibMembersDecoded\":";write_count(out,stats.sdk_cstdlib_members_decoded);
                out << ",\"sdkCstdlibMembersSelected\":";write_count(out,stats.sdk_cstdlib_members_selected);
            }
            if(!stats.sdk_stdio_archive.empty()) {
                out << ",\"sdkStdioArchive\":";write_string(out,stats.sdk_stdio_archive);
                out << ",\"sdkStdioMembersDecoded\":";write_count(out,stats.sdk_stdio_members_decoded);
                out << ",\"sdkStdioMembersSelected\":";write_count(out,stats.sdk_stdio_members_selected);
            }
            if(!stats.sdk_errno_archive.empty()) {
                out << ",\"sdkErrnoArchive\":";write_string(out,stats.sdk_errno_archive);
                out << ",\"sdkErrnoMembersDecoded\":";write_count(out,stats.sdk_errno_members_decoded);
                out << ",\"sdkErrnoMembersSelected\":";write_count(out,stats.sdk_errno_members_selected);
            }
            if(!stats.sdk_network_archive.empty()) {
                out << ",\"sdkNetworkArchive\":";write_string(out,stats.sdk_network_archive);
                out << ",\"sdkNetworkMembersDecoded\":";write_count(out,stats.sdk_network_members_decoded);
                out << ",\"sdkNetworkMembersSelected\":";write_count(out,stats.sdk_network_members_selected);
            }
        }
        out << '}';
    }
    out << '}';
    return static_cast<bool>(out);
}

} } // namespace native::link
