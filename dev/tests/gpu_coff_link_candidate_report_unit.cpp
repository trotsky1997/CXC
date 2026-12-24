#include "../src/gpu_compile/coff_link_candidate_report.hpp"
#include <cassert>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace native::object;
using namespace native::link;

static std::uint32_t add_global(ObjectFile& obj, const std::string& name,
                                std::uint32_t section)
{
    Symbol symbol;
    symbol.name = obj.add_string(name);
    symbol.binding = Binding::Global;
    symbol.type = SymbolType::Object;
    symbol.section = section;
    symbol.size = section == kUndefinedSection ? 0 : 4;
    return obj.add_symbol(symbol);
}

int main()
{
    const std::string name = "shared\"\\\n\t";
    ObjectFile reference;
    const auto reference_id = add_global(reference, name, kUndefinedSection);
    ObjectFile definition;
    const auto section = definition.add_section(".data", SectionKind::Data, 4);
    definition.sections[section].bytes = {1, 0, 0, 0};
    definition.sections[section].size = 4;
    const auto definition_id = add_global(definition, name, section);

    std::vector<ObjectFile> objects;
    objects.push_back(std::move(reference));
    objects.push_back(std::move(definition));
    const auto material = resolve_coff_native_symbols(objects, RelocationDevice::cpu);
    assert(material);
    assert(material.resolution.linked.candidates.size() == 2);
    assert(material.resolution.origins.size() == 2);
    assert(material.resolution.linked.resolutions.size() == 1);
    assert(material.resolution.linked.resolutions[0].state == SymbolState::strong);
    assert(material.resolution.linked.resolutions[0].selected == 1);

    std::ostringstream out;
    out << std::hex << std::showbase;
    write_coff_link_candidates_json(out, material);
    const std::string escaped = "\"shared\\\"\\\\\\u000a\\u0009\"";
    const std::string expected =
        "[{\"name\":" + escaped + ",\"object\":0,\"symbol\":" +
        std::to_string(reference_id) + ",\"section\":0,\"binding\":\"undefined\",\"weakReference\":false}," +
        "{\"name\":" + escaped + ",\"object\":1,\"symbol\":" +
        std::to_string(definition_id) + ",\"section\":" + std::to_string(section) +
        ",\"binding\":\"strong\",\"weakReference\":false}]";
    assert(out.str() == expected);

    CoffNativeSymbolMaterialResult empty;
    std::ostringstream empty_out;
    write_coff_link_candidates_json(empty_out, empty);
    assert(empty_out.str() == "[]");
    empty.error = "resolution failed";
    std::ostringstream failed_out;
    write_coff_link_candidates_json(failed_out, empty);
    assert(failed_out.str().empty());
}
