#include "coff_native_archive_link_plan.hpp"
#include "coff_native_symbol_material.hpp"
#include "../native/object/coff_archive_reader.h"
#include "../native/object/coff_object.h"
#include <utility>

namespace native { namespace link {

CoffArchiveLinkResult plan_coff_archive_link(
    const std::vector<CoffArchiveLinkInput>& inputs, bool rescan,
    RelocationDevice requested, NativeSymbolBatchLimits limits,
    std::vector<object::ObjectFile>* selected_objects)
{
    CoffArchiveLinkResult result;
    NativeArchiveInputs native_inputs;
    NativeLinkGroup group;
    group.kind = rescan ? NativeLinkGroupKind::rescan : NativeLinkGroupKind::sequence;
    std::vector<native::object::ObjectFile> objects;

    auto append_object = [&](const std::vector<std::uint8_t>& image,
                             const std::string& label) -> bool {
        if (objects.size() >= limits.objects) {
            result.error = label + ": object count exceeds the native symbol batch limit";
            return false;
        }
        native::object::ObjectFile obj;
        std::string error;
        if (!native::object::decode_coff_object(image, obj, error)) {
            result.error = label + ": " + error;
            return false;
        }
        obj.path = label;
        objects.push_back(std::move(obj));
        result.object_labels.push_back(label);
        return true;
    };

    for (std::size_t i = 0; i < inputs.size(); ++i) {
        const auto& input = inputs[i];
        const auto label = input.label.empty() ? "input " + std::to_string(i) : input.label;
        switch (input.kind) {
        case CoffArchiveLinkInputKind::object: {
            const auto index = objects.size();
            if (!append_object(input.image, label)) return result;
            group.inputs.push_back({NativeLinkInputKind::object, index});
            break;
        }
        case CoffArchiveLinkInputKind::archive: {
            native::object::CoffArchive archive;
            std::string error;
            if (!native::object::decode_coff_archive(input.image, archive, error)) {
                result.error = label + ": " + error;
                return result;
            }
            NativeArchiveMaterial material;
            for (const auto& member : archive.members) {
                const auto member_label = label + "(" + member.name + ")";
                if (member.kind != native::object::CoffArchiveMemberKind::ordinary) {
                    result.error = member_label + ": archive member selection unavailable for " +
                        (member.kind == native::object::CoffArchiveMemberKind::short_import
                            ? "short import members" : "unsupported members");
                    return result;
                }
                material.members.push_back(objects.size());
                if (!append_object(member.image, member_label)) return result;
            }
            const auto index = native_inputs.archives.size();
            native_inputs.archives.push_back(std::move(material));
            group.inputs.push_back({NativeLinkInputKind::archive, index});
            break;
        }
        default:
            result.error = label + ": unsupported link input kind";
            return result;
        }
    }

    // Intern names across every object while retaining original symbol and
    // section indices. Conflicts in the full set may disappear after selection.
    // An unextracted archive member must not displace a live COMDAT.
    // Select groups only in the final ordered list of extracted objects.
    auto material = resolve_coff_native_symbols(objects, RelocationDevice::cpu, limits, false);
    if (!material) {
        result.error = material.error.empty() ? material.resolution.error : material.error;
        return result;
    }
    result.names = std::move(material.names);
    native_inputs.objects = std::move(material.objects);
    for(const auto& archive:native_inputs.archives) {
        for(std::size_t position=0;position<archive.members.size();++position)
            native_inputs.objects.at(archive.members[position]).member_id=static_cast<std::uint32_t>(position);
    }
    native_inputs.groups.push_back(std::move(group));
    result.plan = plan_native_archive_resolution(native_inputs, requested, limits);
    if (!result.plan) {
        result.error = result.plan.error;
        return result;
    }
    if (selected_objects) {
        std::vector<object::ObjectFile> staged;
        staged.reserve(result.plan.objects.size());
        for (const auto& selected : result.plan.objects)
            staged.push_back(std::move(objects.at(selected.object_id)));
        selected_objects->swap(staged);
    }
    return result;
}

} } // namespace native::link
