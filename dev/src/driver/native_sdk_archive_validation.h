// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace driver {
// Verify the actual closed native-minimal runtime archive material, not a
// manifest assertion, without reading paths or executing any member.
// On failure count is zero and error names the failed structural contract.
bool validate_native_sdk_archive(const std::vector<uint8_t>& bytes,
                                 uint64_t& member_count,std::string& error,bool system=false,bool network=false,bool freestanding_errno=false);
// Explicit scoped multi-member FILE runtime. All named definitions/imports,
// member order, TLS identities and archive index are checked independently.
bool validate_native_sdk_stdio_archive(const std::vector<uint8_t>&,
                                      uint64_t& member_count,std::string& error);
// Combined-only scoped cstdlib: real three provider members, one shared
// host allocator in the previously validated selected stdio archive.
bool validate_native_sdk_cstdlib_archive(const std::vector<uint8_t>&,
                                        uint64_t& member_count,std::string& error);
// Combined-only explicit Native output provider, actual FILE ABI imports.
bool validate_native_sdk_output_archive(const std::vector<uint8_t>&,
                                        uint64_t& member_count,std::string& error);
// Exact two selected exception ABI leaves; only their observed RTTI COMDAT identities.
bool validate_native_sdk_functional_archive(const std::vector<uint8_t>&,
                                            uint64_t& member_count,std::string& error);
// Exact ordinary Native Linux platform path provider, no unresolved imports.
bool validate_native_sdk_platform_archive(const std::vector<uint8_t>&,
                                          uint64_t& member_count,std::string& error);
// Exact pinned Native process provider, one callable and no external imports.
bool validate_native_sdk_process_archive(const std::vector<uint8_t>&,
                                         uint64_t& member_count,std::string& error);
// Exact selected native allocation/typed-failure material, not generic COMDAT.
bool validate_native_sdk_memory_archive(const std::vector<uint8_t>&,
                                        uint64_t& member_count,std::string& error);
// Exact scoped stdexcept provider, observed ABI identities only.
bool validate_native_sdk_stdexcept_archive(const std::vector<uint8_t>&,
                                            uint64_t& member_count,std::string& error);
// Exact two joinable-worker/native TLS provider members.
bool validate_native_sdk_worker_archive(const std::vector<uint8_t>&,
                                            uint64_t& member_count,std::string& error);
// Two explicit selected, exact observed filesystem/exception providers.
bool validate_native_sdk_system_error_archive(const std::vector<uint8_t>&,
                                            uint64_t& member_count,std::string& error);
bool validate_native_sdk_fs_paths_archive(const std::vector<uint8_t>&,
                                            uint64_t& member_count,std::string& error);
}
