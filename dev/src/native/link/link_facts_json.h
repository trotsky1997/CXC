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
    out << "]}";
    return static_cast<bool>(out);
}

} } // namespace native::link
