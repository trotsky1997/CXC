#pragma once

#include "native/link/gpu_archives.h"
#include "native/object/object_file.h"

namespace native::link {

// Reads objects directly and extracts archive members against prior inputs in command order.
bool read_link_input(const std::string& path, std::vector<object::ObjectFile>& objects, std::string& error,
    target_model::Target target, bool implicit_main, RelocationDevice device, ArchiveDeviceBatch* stats);

} // namespace native::link
