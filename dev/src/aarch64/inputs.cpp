#include "aarch64/link.h"
#include "native/link/inputs.h"

namespace aarch64 {

bool read_input(const std::string& path, std::vector<native::object::ObjectFile>& objects,
    std::string& error, bool darwin, native::link::RelocationDevice device,
    native::link::ArchiveDeviceBatch* archive_stats)
{
    const auto target = darwin ? target_model::Target::AArch64MacOS : target_model::Target::AArch64Linux;
    return native::link::read_link_input(path, objects, error, target, true, device, archive_stats);
}

} // namespace aarch64
