#include "link_symbols_cli.hpp"
#include "link_symbols.hpp"
#include "native_cross_object_symbol_batches.hpp"
#include "native_archive_resolution.hpp"
#include <sstream>

#include <array>
#include <charconv>
#include <cstdint>
#include <ostream>
#include <string_view>
#include <utility>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {
constexpr std::size_t max_input = 16u * 1024u * 1024u;
constexpr std::size_t max_candidates = 100000;

const char* device_name(Device device) {
    switch (device) {
    case Device::cpu: return "cpu";
    case Device::gpu: return "gpu";
    default: return "auto";
    }
}
const char* binding_name(LinkBinding binding) {
    switch (binding) {
    case LinkBinding::strong: return "strong";
    case LinkBinding::weak: return "weak";
    case LinkBinding::common: return "common";
    case LinkBinding::undefined: return "undefined";
    }
    return "unknown";
}
const char* state_name(LinkState state) {
    switch (state) {
    case LinkState::strong: return "strong";
    case LinkState::weak: return "weak";
    case LinkState::common: return "common";
    case LinkState::unresolved_weak: return "unresolved-weak";
    case LinkState::unresolved_strong: return "unresolved-strong";
    case LinkState::conflict: return "conflict";
    }
    return "unknown";
}
void quoted(std::ostream& out, const std::string& value) {
    constexpr char hex[] = "0123456789abcdef";
    out.put('"');
    for (unsigned char ch : value) {
        if (ch == '"' || ch == '\\') {
            out.put('\\');
            out.put(static_cast<char>(ch));
        } else if (ch < 0x20) {
            out << "\\u00";
            out.put(hex[ch >> 4]);
            out.put(hex[ch & 15]);
        } else {
            out.put(static_cast<char>(ch));
        }
    }
    out.put('"');
}
int failure(std::ostream& out, Device requested, const std::string& error) {
    out << "{\"schema\":\"cxc.gpu-stage.v1\",\"ok\":false,\"stage\":\"link-symbols\",\"requested\":";
    quoted(out, device_name(requested));
    out << ",\"error\":";
    quoted(out, error);
    out << "}\n";
    return 1;
}
bool space(char ch) {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\v' || ch == '\f';
}
bool decimal(std::string_view token, std::uint64_t& value) {
    if (token.empty() || token.front() < '0' || token.front() > '9') return false;
    const auto result = std::from_chars(token.data(), token.data() + token.size(), value, 10);
    return result.ec == std::errc{} && result.ptr == token.data() + token.size();
}
bool parse_row(std::string_view row, LinkCandidate& candidate, bool& empty, std::string& error) {
    const auto comment = row.find('#');
    if (comment != std::string_view::npos) row = row.substr(0, comment);
    std::array<std::string_view, 7> fields{};
    std::size_t count = 0, pos = 0;
    while (pos < row.size()) {
        while (pos < row.size() && space(row[pos])) ++pos;
        if (pos == row.size()) break;
        if (count == fields.size()) {
            error = "expected seven fields";
            return false;
        }
        const auto start = pos;
        while (pos < row.size() && !space(row[pos])) ++pos;
        fields[count++] = row.substr(start, pos - start);
    }
    empty = count == 0;
    if (empty) return true;
    if (count != fields.size()) {
        error = "expected seven fields";
        return false;
    }
    std::uint64_t name, object, symbol, size, alignment;
    if (!decimal(fields[0], name) || name > UINT32_MAX ||
        !decimal(fields[1], object) || object > UINT32_MAX ||
        !decimal(fields[2], symbol) || symbol > UINT32_MAX) {
        error = "IDs must be decimal uint32 values";
        return false;
    }
    if (fields[3] == "strong") candidate.binding = LinkBinding::strong;
    else if (fields[3] == "weak") candidate.binding = LinkBinding::weak;
    else if (fields[3] == "common") candidate.binding = LinkBinding::common;
    else if (fields[3] == "undefined") candidate.binding = LinkBinding::undefined;
    else {
        error = "binding must be strong, weak, common, or undefined";
        return false;
    }
    if (fields[4] != "0" && fields[4] != "1") {
        error = "weak_reference must be 0 or 1";
        return false;
    }
    if (!decimal(fields[5], size) || !decimal(fields[6], alignment)) {
        error = "size and alignment must be decimal uint64 values";
        return false;
    }
    candidate.name_id = static_cast<std::uint32_t>(name);
    candidate.object_id = static_cast<std::uint32_t>(object);
    candidate.symbol_id = static_cast<std::uint32_t>(symbol);
    candidate.weak_reference = fields[4] == "1";
    candidate.size = size;
    candidate.alignment = alignment;
    if (candidate.binding == LinkBinding::common &&
        (!alignment || (alignment & (alignment - 1)))) {
        error = "common alignment must be a nonzero power of two";
        return false;
    }
    return true;
}
void number(std::ostream& out, std::uint64_t value) {
    out << std::to_string(value);
}
void index_or_null(std::ostream& out, std::uint64_t index) {
    if (index == no_link_candidate) out << "null";
    else number(out, index);
}
const char* boolean(bool value) { return value ? "true" : "false"; }
} // namespace

int run_link_symbols_cli(const std::string& input, Device requested, std::ostream& output) {
    if (input.size() > max_input) return failure(output, requested, "INPUT exceeds 16 MiB");
    std::vector<LinkCandidate> candidates;
    std::string_view text(input);
    std::size_t start = 0, line = 1;
    while (start < text.size()) {
        const auto end = text.find('\n', start);
        const auto row = text.substr(start, end == std::string_view::npos ? end : end - start);
        LinkCandidate candidate;
        bool empty = false;
        std::string error;
        if (!parse_row(row, candidate, empty, error))
            return failure(output, requested, "line " + std::to_string(line) + ": " + error);
        if (!empty) {
            if (candidates.size() == max_candidates)
                return failure(output, requested, "candidate count exceeds supported capacity");
            candidates.push_back(candidate);
        }
        if (end == std::string_view::npos) break;
        start = end + 1;
        ++line;
    }
    auto result = link_symbols(std::move(candidates), requested);
    if (!result) return failure(output, requested, result.error);
    output << "{\"schema\":\"cxc.gpu-stage.v1\",\"ok\":true,\"stage\":\"link-symbols\",\"requested\":";
    quoted(output, device_name(requested));
    output << ",\"device\":";
    quoted(output, device_name(result.used));
    output << ",\"candidates\":[";
    for (std::size_t i = 0; i < result.value.candidates.size(); ++i) {
        if (i) output << ',';
        const auto& c = result.value.candidates[i];
        output << "{\"index\":";
        number(output, i);
        output << ",\"nameId\":";
        number(output, c.name_id);
        output << ",\"objectId\":";
        number(output, c.object_id);
        output << ",\"symbolId\":";
        number(output, c.symbol_id);
        output << ",\"binding\":";
        quoted(output, binding_name(c.binding));
        output << ",\"weakReference\":" << boolean(c.weak_reference) << ",\"size\":";
        number(output, c.size);
        output << ",\"alignment\":";
        number(output, c.alignment);
        output << '}';
    }
    output << "],\"results\":[";
    for (std::size_t i = 0; i < result.value.results.size(); ++i) {
        if (i) output << ',';
        const auto& r = result.value.results[i];
        output << "{\"nameId\":";
        number(output, r.name_id);
        output << ",\"state\":";
        quoted(output, state_name(r.state));
        output << ",\"selected\":";
        index_or_null(output, r.selected);
        output << ",\"conflicting\":";
        index_or_null(output, r.conflicting);
        output << ",\"commonSize\":";
        number(output, r.common_size);
        output << ",\"commonAlignment\":";
        number(output, r.common_alignment);
        output << ",\"explicitZero\":" << boolean(r.explicit_zero) << '}';
    }
    output << "]}\n";
    return output ? 0 : 1;
}


int run_link_object_symbols_cli(const std::string& input, Device requested, std::ostream& output, bool archive_plan) {
    using namespace ::native::link;
    const char* stage = archive_plan ? "link-archive-plan" : "link-object-symbols";
    auto failure = [&](const std::string& error) {
        output << "{\"schema\":\"cxc.gpu-stage.v1\",\"ok\":false,\"stage\":"; quoted(output,stage);
        output << ",\"requested\":"; quoted(output,device_name(requested));
        output << ",\"error\":";
        quoted(output, error); output << "}\n"; return 1;
    };
    if (input.size() > max_input) return failure("input exceeds 16 MiB");
    std::istringstream rows(input);
    auto uint64 = [&](std::uint64_t& value) {
        std::string token; return bool(rows >> token) && decimal(token, value);
    };
    auto uint32 = [&](std::uint32_t& value) {
        std::uint64_t number;
        if (!uint64(number) || number > UINT32_MAX) return false;
        value = static_cast<std::uint32_t>(number); return true;
    };
    std::uint32_t count, section_total = 0, symbol_total = 0;
    if (!uint32(count) || count > 4096) return failure("expected object count up to 4096");
    std::vector<NativeObjectMaterial> objects;
    objects.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        NativeObjectMaterial object;
        std::string kind;
        std::uint32_t extracted, sections, symbols;
        if (!uint32(object.object_id) || !(rows >> kind) ||
            (kind != "object" && kind != "archive") || !uint32(object.member_id) ||
            !uint32(extracted) || extracted > 1 || !uint32(sections) || !uint32(symbols) ||
            sections > 65536-section_total || symbols > 65536-symbol_total)
            return failure("invalid object header or exceeded material count");
        section_total += sections; symbol_total += symbols;
        object.archive_member = kind == "archive";
        object.extracted = extracted != 0;
        object.section_ids.resize(sections);
        for (auto& id : object.section_ids) if (!uint32(id)) return failure("invalid section id");
        for (std::uint32_t n = 0; n < symbols; ++n) {
            NativeSymbolMaterial symbol;
            std::string binding, location;
            std::uint32_t weak;
            if (!uint32(symbol.symbol_id) || !uint32(symbol.name_id) || !(rows >> binding) ||
                !uint32(weak) || weak > 1 || !uint64(symbol.size) || !uint64(symbol.alignment) ||
                !(rows >> location) || !uint32(symbol.section_id)) return failure("invalid symbol row");
            if (binding == "strong") symbol.binding = SymbolBinding::strong;
            else if (binding == "weak") symbol.binding = SymbolBinding::weak;
            else if (binding == "common") symbol.binding = SymbolBinding::common;
            else if (binding == "undefined") symbol.binding = SymbolBinding::undefined;
            else return failure("invalid symbol binding");
            if (location == "section") symbol.location = NativeSymbolLocation::section;
            else if (location == "absolute") symbol.location = NativeSymbolLocation::absolute;
            else if (location == "none") symbol.location = NativeSymbolLocation::none;
            else return failure("invalid symbol location");
            symbol.weak_reference = weak != 0;
            object.symbols.push_back(symbol);
        }
        objects.push_back(std::move(object));
    }
    const auto backend = requested == Device::gpu ? RelocationDevice::gpu :
        requested == Device::cpu ? RelocationDevice::cpu : RelocationDevice::automatic;
    NativeCrossObjectSymbols result;
    NativeArchivePlan plan;
    if (archive_plan) {
        NativeArchiveInputs inputs; inputs.objects = std::move(objects);
        std::uint32_t archives, groups;
        if (!uint32(archives) || archives > 4096) return failure("invalid archive count");
        inputs.archives.resize(archives);
        for (auto& archive : inputs.archives) {
            std::uint32_t members;
            if (!uint32(members) || members > 4096) return failure("invalid archive member count");
            for (std::uint32_t i=0;i<members;++i) {
                std::uint32_t index; if(!uint32(index)) return failure("invalid archive member index");
                archive.members.push_back(index);
            }
        }
        if (!uint32(groups) || groups > 4096) return failure("invalid command group count");
        inputs.groups.resize(groups);
        for (auto& group : inputs.groups) {
            std::string kind; std::uint32_t count;
            if (!(rows>>kind) || (kind!="sequence"&&kind!="rescan") || !uint32(count) || count>4096)
                return failure("invalid archive command group");
            group.kind=kind=="sequence"?NativeLinkGroupKind::sequence:NativeLinkGroupKind::rescan;
            for(std::uint32_t i=0;i<count;++i) {
                std::string input_kind; std::uint32_t index;
                if(!(rows>>input_kind)||!uint32(index)||(input_kind!="object"&&input_kind!="archive"))
                    return failure("invalid archive command input");
                group.inputs.push_back({input_kind=="object"?NativeLinkInputKind::object:NativeLinkInputKind::archive,index});
            }
        }
        std::string extra;
        if(rows>>extra)return failure("unexpected trailing archive material");
        plan=plan_native_archive_resolution(inputs,backend);
        if(!plan)return failure(plan.error);
        result=std::move(plan.symbols);
    } else {
        std::string extra;
        if(rows>>extra)return failure("unexpected trailing material");
        result=resolve_native_cross_object_symbols(objects,backend);
    }
    if(!result)return failure(result.error);
    output << "{\"schema\":\"cxc.gpu-stage.v1\",\"ok\":true,\"stage\":";
    quoted(output,stage); output << ",\"requested\":";
    quoted(output, device_name(requested));
    output << ",\"device\":";
    quoted(output, result.linked.used == RelocationDevice::gpu ? "gpu" : "cpu");
    if(archive_plan) {
        output<<",\"includedObjects\":[";
        for(std::size_t i=0;i<plan.objects.size();++i){if(i)output<<',';output<<plan.objects[i].object_id;}
        output<<"],\"extractions\":[";
        for(std::size_t i=0;i<plan.extractions.size();++i) {
            if(i)output<<',';const auto& extraction=plan.extractions[i];
            output<<"{\"archive\":"<<extraction.archive_index<<",\"memberPosition\":"<<extraction.member_position
                <<",\"objectIndex\":"<<extraction.object_index<<",\"memberId\":"<<extraction.member_id
                <<",\"triggerNameId\":"<<extraction.trigger_name_id
                <<",\"replacesCommon\":"<<boolean(extraction.replaces_common)<<'}';
        }
        output<<']';
    }
    output << ",\"origins\":[";
    for (std::size_t i = 0; i < result.origins.size(); ++i) {
        if (i) output << ',';
        const auto& origin = result.origins[i];
        const auto& symbol = result.linked.candidates[i];
        output << "{\"index\":" << i << ",\"nameId\":" << symbol.name_id
            << ",\"objectId\":" << origin.object_id << ",\"symbolId\":" << origin.symbol_id
            << ",\"location\":";
        quoted(output, origin.location == NativeSymbolLocation::section ? "section" :
            origin.location == NativeSymbolLocation::absolute ? "absolute" : "none");
        output << ",\"sectionId\":" << origin.section_id << ",\"archiveMember\":" << boolean(origin.archive_member)
            << ",\"memberId\":" << origin.member_id << '}';
    }
    output << "],\"results\":[";
    for (std::size_t i = 0; i < result.linked.resolutions.size(); ++i) {
        if (i) output << ',';
        const auto& resolution = result.linked.resolutions[i];
        const char* state = "unresolved-strong";
        switch (resolution.state) {
            case SymbolState::strong: state = "strong"; break;
            case SymbolState::weak: state = "weak"; break;
            case SymbolState::common: state = "common"; break;
            case SymbolState::conflict: state = "conflict"; break;
            case SymbolState::unresolved_weak: state = "unresolved-weak"; break;
            case SymbolState::unresolved_strong: break;
        }
        output << "{\"nameId\":" << resolution.name_id << ",\"state\":"; quoted(output, state);
        output << ",\"selected\":"; index_or_null(output, resolution.selected);
        output << ",\"conflicting\":"; index_or_null(output, resolution.conflicting);
        output << ",\"commonSize\":" << resolution.common_size << ",\"commonAlignment\":" << resolution.common_alignment
            << ",\"explicitZero\":" << boolean(resolution.explicit_zero) << '}';
    }
    output << "]}\n";
    return output ? 0 : 1;
}

} } // namespace cxc::gpu_compile
