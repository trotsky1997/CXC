#pragma once

#include "native/link/gpu_archives.h"
#include <set>
#include <string>
#include <vector>
#include "native/object/object_file.h"

namespace native::link {

// Driver-owned state for one ordered CPU ELF input stream. Only actual
// already-added object definitions/references are retained across archives.
struct ArchiveSelectionState {
    size_t object_prefix=0;
    std::set<std::string> defined;
    std::vector<std::string> wanted;
};

// Reads objects directly and extracts archive members against prior inputs in command order.
bool read_link_input(const std::string& path, std::vector<object::ObjectFile>& objects, std::string& error,
    target_model::Target target, bool implicit_main, RelocationDevice device, ArchiveDeviceBatch* stats,
    ArchiveSelectionState* selection=nullptr,const std::vector<uint8_t>* pinned_bytes=nullptr,
    bool system_heap=false);

} // namespace native::link
