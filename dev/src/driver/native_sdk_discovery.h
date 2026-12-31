// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "driver/native_module_bmi.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace driver {
inline constexpr const char* kNativeSdkHeaderNames[] = {
    "limits.h", "stdint.h", "stddef.h", "string.h", "climits", "cstdint", "cstddef", "cstring", "float.h", "cfloat"
};
inline constexpr std::size_t kNativeSdkHeaderCount = sizeof(kNativeSdkHeaderNames)/sizeof(kNativeSdkHeaderNames[0]);


inline constexpr const char* kNativeSdkCoreHeaderNames[] = {
    "cx/core.hpp",
    "cx/core/strict.hpp",
    "cx/core/bounded_buffer.hpp",
    "cx/core/bounded_regex.hpp",
    "cx/core/bounded_utf8.hpp",
    "cx/core/byte_buffer.hpp",
    "cx/core/byte_storage.hpp",
    "cx/core/byte_text.hpp",
    "cx/core/core_scalar_api.hpp",
    "cx/core/regex_match.hpp",
    "cx/core/regex_storage.hpp",
    "cx/core/resource.hpp",
    "cx/core/resource_slot.hpp",
    "cx/core/scalar_buffer_storage.hpp",
    "cx/core/scalar_collection_storage.hpp",
    "cx/core/scalar_csv.hpp",
    "cx/core/scalar_matrix.hpp",
    "cx/core/scalar_matrix_storage.hpp",
    "cx/core/scalar_numeric.hpp",
    "cx/core/scalar_numeric_bounds.hpp",
    "cx/core/scalar_regex.hpp",
    "cx/core/scalar_result.hpp",
    "cx/core/scalar_result_storage.hpp",
    "cx/core/scalar_ring.hpp",
    "cx/core/scalar_static_vec.hpp",
};
inline constexpr std::size_t kNativeSdkCoreHeaderCount = sizeof(kNativeSdkCoreHeaderNames)/sizeof(kNativeSdkCoreHeaderNames[0]);

// Native minimal SDK discovery is deliberately not installation, package
// integrity, header/runtime validation, or a general toolchain locator.
inline constexpr const char* kNativeSdkErrnoHeaderNames[]={"cerrno","cx/cerrno.hpp","cx/errno.hpp"};
inline constexpr std::size_t kNativeSdkErrnoHeaderCount=sizeof(kNativeSdkErrnoHeaderNames)/sizeof(kNativeSdkErrnoHeaderNames[0]);

inline constexpr const char* kNativeSdkStdioHeaderNames[]={"cstdio","cx/stdio.hpp","cx/stdio_text.hpp","cx/stdio_position.hpp","cx/mbstate.hpp","cx/error_text.hpp","cx/error_string_buffer.hpp",
    "cx/integer_format.hpp","cx/stdio_format.hpp"};
inline constexpr std::size_t kNativeSdkStdioHeaderCount=sizeof(kNativeSdkStdioHeaderNames)/sizeof(kNativeSdkStdioHeaderNames[0]);
inline constexpr std::size_t kNativeSdkStdioMemberCount=12;
inline constexpr const char* kNativeSdkFreestandingHeaderNames[]={"algorithm","utility","type_traits","iterator","initializer_list","iosfwd","limits","array","expected","span","cmath","numbers","tuple","string_view","concepts","complex","typeinfo","typeindex","compare","numeric","atomic","coroutine","ratio","cctype","bit","ranges","source_location","meta","any","cx/any.hpp","cx/source_location.hpp","cx/algorithm_primitives.hpp","cx/ratio.hpp","cx/utility_core.hpp","cx/type_traits_core.hpp","cx/iterator_core.hpp","cx/iosfwd_declarations.hpp","cx/native_numeric_limits.hpp","cx/array.hpp","cx/native_expected.hpp","cx/native_span.hpp","cx/native_floating_classification.hpp","cx/math_sqrt.hpp","cx/math_scale.hpp","cx/basic_math.hpp","cx/math_roundeven.hpp","cx/math_exp.hpp","cx/math_log.hpp","cx/math_near_zero.hpp","cx/math_hyperbolic.hpp","cx/math_geometry.hpp","cx/math_next.hpp","cx/math_error_functions.hpp","cx/math_reduced_trig.hpp","cx/math_power_extended.hpp","cx/numbers.hpp","cx/native_bounded_sine.hpp","cx/math_trig_reduction.hpp","cx/native_tuple.hpp","cx/native_string_view.hpp","cx/native_char_traits.hpp","cx/char_traits_core.hpp","cx/native_concepts.hpp","cx/native_string_fwd.hpp","cx/type_identity_patterns.hpp","cx/native_compare.hpp","cx/native_accumulate.hpp","cx/char_int_traits_core.hpp","cx/value_identity_patterns.hpp","cx/bool_selector_patterns.hpp","cx/same_type_patterns.hpp","cx/cv_composition_patterns.hpp","cx/unary_type_predicates.hpp","cx/reference_or_patterns.hpp","cx/pointer_predicate_patterns.hpp","cx/remove_pointer_patterns.hpp","cx/trivial_copy_patterns.hpp","cx/declval_core.hpp","cx/native_expected_alternative.hpp","cx/native_expected_storage.hpp","cx/native_expected_primary.hpp","cx/native_unexpected.hpp"};
inline constexpr std::size_t kNativeSdkFreestandingHeaderCount=sizeof(kNativeSdkFreestandingHeaderNames)/sizeof(kNativeSdkFreestandingHeaderNames[0]);

inline constexpr const char* kNativeSdkCstdlibHeaderNames[]={"cstdlib","cx/freestanding_cstdlib.hpp","cx/float_parse.hpp","cx/native_allocation_api.hpp"};
inline constexpr std::size_t kNativeSdkCstdlibHeaderCount=sizeof(kNativeSdkCstdlibHeaderNames)/sizeof(kNativeSdkCstdlibHeaderNames[0]);
inline constexpr std::size_t kNativeSdkCstdlibMemberCount=18;

inline constexpr const char* kNativeSdkOutputHeaderNames[]={"cx/native_output.hpp","cassert","cx/native_assert.hpp","cx/native_output_api.hpp"};
inline constexpr std::size_t kNativeSdkOutputHeaderCount=sizeof(kNativeSdkOutputHeaderNames)/sizeof(kNativeSdkOutputHeaderNames[0]);

inline constexpr const char* kNativeSdkStringHeaderNames[]={
    "string","version","ios","streambuf","ostream",
    "istream","fstream","sstream","iostream","locale","iomanip",
    "cx/string.hpp","cx/native_char_string.hpp","cx/native_code_unit_string.hpp","cx/owned_char_storage.hpp","cx/native_decimal_tail.hpp",
    "cx/base64_bytes_core.hpp","cx/native_stream_position.hpp","cx/stream_value_ops.hpp","cx/native_ios.hpp",
    "cx/streambuf.hpp","cx/ostream.hpp","cx/istream.hpp","cx/fstream.hpp",
    "cx/sstream.hpp","cx/iostream.hpp","cx/iomanip.hpp","cx/quoted.hpp","cx/native_stream_number.hpp","cx/decimal_digits_core.hpp","cx/decimal_representation.hpp",
    "cx/content_sha256.hpp","charconv","bitset","cx/charconv_integer.hpp","cx/charconv_float.hpp","cx/decimal.hpp"
};
inline constexpr std::size_t kNativeSdkStringHeaderCount=sizeof(kNativeSdkStringHeaderNames)/sizeof(kNativeSdkStringHeaderNames[0]);

inline constexpr const char* kNativeSdkFunctionalHeaderNames[]={"functional","exception","cx/native_functional.hpp","cx/native_exception_base.hpp",
    "cx/copyable_enum_callback.hpp","cx/inline_object_slot.hpp","cx/functional_core.hpp","cx/floating_hash_core.hpp","cx/scalar_hash_core.hpp","cx/text_hash_core.hpp"};
inline constexpr std::size_t kNativeSdkFunctionalHeaderCount=sizeof(kNativeSdkFunctionalHeaderNames)/sizeof(kNativeSdkFunctionalHeaderNames[0]);
inline constexpr const char* kNativeSdkVectorHeaderNames[]={"vector","random","cx/random_engines.hpp","cx/vector.hpp","cx/native_vector.hpp","cx/native_vector_bool.hpp"};
inline constexpr std::size_t kNativeSdkVectorHeaderCount=sizeof(kNativeSdkVectorHeaderNames)/sizeof(kNativeSdkVectorHeaderNames[0]);

inline constexpr const char* kNativeSdkPlatformHeaderNames[]={"cx/native_platform_linux.hpp","cx/native_physical_memory.hpp","chrono","cx/native_chrono.hpp",
    "cx/native_linux_io.hpp","cx/native_spawn_actions.hpp","cx/native_linux_calendar.hpp","cx/calendar_civil.hpp","sys/types.h","sys/stat.h","fcntl.h","unistd.h","sys/file.h","sys/mman.h","sys/random.h","sys/wait.h","signal.h","csignal","poll.h","spawn.h","ctime","cwchar","dirent.h","sys/inotify.h","sys/prctl.h","stdarg.h","stdio.h","stdlib.h","time.h","inttypes.h","pthread.h","sys/time.h","errno.h","sys/socket.h","sys/uio.h","sys/un.h","netinet/in.h","netinet/tcp.h","arpa/inet.h","netdb.h","sched.h","semaphore.h","dlfcn.h","elf.h","sys/user.h","sys/ptrace.h","sys/syscall.h","cx/native_linux_system.hpp","cxc/system.h","cxc/network.h"};
inline constexpr std::size_t kNativeSdkPlatformHeaderCount=sizeof(kNativeSdkPlatformHeaderNames)/sizeof(kNativeSdkPlatformHeaderNames[0]);

inline constexpr const char* kNativeSdkProcessHeaderNames[]={"cx/native_process_linux.hpp","cx/native_formal_process_linux.hpp"};
inline constexpr std::size_t kNativeSdkProcessHeaderCount=sizeof(kNativeSdkProcessHeaderNames)/sizeof(kNativeSdkProcessHeaderNames[0]);
inline constexpr const char* kNativeSdkMemoryHeaderNames[]={"memory","cx/native_allocator.hpp","cx/native_unique_ptr.hpp","list","cx/list.hpp","forward_list","cx/forward_list.hpp","cx/linked_container.hpp","map","cx/native_map.hpp","new","cx/native_placement_new.hpp","cx/native_expected_owner.hpp","variant","cx/native_variant.hpp","optional","cx/optional.hpp","cx/native_optional.hpp","unordered_map","unordered_set","cx/unordered_map.hpp","cx/unordered_set.hpp","cx/unordered_table.hpp","valarray","cx/valarray.hpp","set","cx/native_set.hpp","queue","stack","deque","memory_resource"};
inline constexpr std::size_t kNativeSdkMemoryHeaderCount=sizeof(kNativeSdkMemoryHeaderNames)/sizeof(kNativeSdkMemoryHeaderNames[0]);
inline constexpr const char* kNativeSdkStdexceptHeaderNames[]={"stdexcept","cx/native_stdexcept.hpp","cx/native_stdexcept_abi.hpp","regex","cx/native_regex/regex.hpp","cx/native_regex/regex_constants.hpp","cx/native_regex/regex_compile.hpp","cx/native_regex/regex_execute.hpp","cx/native_regex/regex_iteration.hpp","cx/native_regex/regex_token.hpp"};
inline constexpr std::size_t kNativeSdkStdexceptHeaderCount=sizeof(kNativeSdkStdexceptHeaderNames)/sizeof(kNativeSdkStdexceptHeaderNames[0]);
inline constexpr const char* kNativeSdkWorkerHeaderNames[]={"cx/native_worker.hpp","cx/native_worker_lease_abi.hpp","cx/native_system_worker.hpp","thread","syncstream","cx/syncstream.hpp","mutex","cx/mutex.hpp","condition_variable","cx/condition_state.hpp","cx/condition_variable.hpp","stop_token","cx/stop_token.hpp","cx/jthread.hpp","future","semaphore","cx/semaphore.hpp","latch","cx/latch.hpp"};
inline constexpr std::size_t kNativeSdkWorkerHeaderCount=sizeof(kNativeSdkWorkerHeaderNames)/sizeof(kNativeSdkWorkerHeaderNames[0]);
inline constexpr const char* kNativeSdkSystemErrorHeaderNames[]={"system_error","cx/native_system_error.hpp"};
inline constexpr std::size_t kNativeSdkSystemErrorHeaderCount=sizeof(kNativeSdkSystemErrorHeaderNames)/sizeof(kNativeSdkSystemErrorHeaderNames[0]);
inline constexpr const char* kNativeSdkFsPathsHeaderNames[]={"cx/filesystem_path_native.hpp","filesystem","cx/native_filesystem.hpp","cx/native_filesystem_path.hpp","cx/filesystem_directory.hpp","cx/filesystem_recursive_directory.hpp","cx/filesystem_remove_tree.hpp","cx/filesystem_links.hpp","cx/filesystem_copy_tree.hpp","cx/native_shared_ptr.hpp","cx/native_shared_count.hpp","cx/native_pinned_regular_read_linux.hpp"};
inline constexpr std::size_t kNativeSdkFsPathsHeaderCount=sizeof(kNativeSdkFsPathsHeaderNames)/sizeof(kNativeSdkFsPathsHeaderNames[0]);

struct NativeSdkHeaderInput
{
    std::string path, text;
    uint64_t device = 0, inode = 0;
};

struct NativeSdkDiscovery
{
    std::string root, manifest, driver, sysroot, include_dir, runtime_archive, error;
    std::string profile, module_bmi, module_object,core_include_dir,core_module_bmi,core_module_object;
    std::string system_include_dir,system_header,system_archive;
    std::string network_include_dir,network_header,network_archive;
    std::string errno_include_dir,errno_archive,stdio_include_dir,stdio_archive,freestanding_include_dir,cstdlib_include_dir,cstdlib_archive,output_include_dir,output_archive,string_include_dir,functional_include_dir,functional_archive,vector_include_dir,platform_include_dir,platform_archive,process_include_dir,process_archive,memory_include_dir,memory_archive,stdexcept_include_dir,stdexcept_archive,worker_include_dir,worker_archive,system_error_include_dir,system_error_archive,fs_paths_include_dir,fs_paths_archive;
    // Real OS observations; no hashing, full executable read or fallback.
    uint64_t manifest_bytes = 0, path_probes = 0, driver_bytes = 0;
    uint64_t header_files = 0, header_bytes = 0, archive_bytes = 0, archive_members = 0;
    uint64_t module_bmi_bytes=0,module_object_bytes=0,module_records=0;
    uint64_t core_header_files=0,core_header_bytes=0,core_header_extent_bytes=0;
    uint64_t core_module_bmi_bytes=0,core_module_object_bytes=0,core_module_records=0;
    std::vector<NativeSdkHeaderInput> header_inputs;
    std::vector<uint8_t> archive_image,system_archive_image,network_archive_image,errno_archive_image,stdio_archive_image,cstdlib_archive_image,output_archive_image,functional_archive_image,platform_archive_image,process_archive_image,memory_archive_image,stdexcept_archive_image,worker_archive_image,system_error_archive_image,fs_paths_archive_image;
    uint64_t system_header_files=0,system_header_bytes=0,system_header_extent_bytes=0,system_archive_bytes=0,system_archive_members=0;
    uint64_t network_header_files=0,network_header_bytes=0,network_header_extent_bytes=0,network_archive_bytes=0,network_archive_members=0;
    uint64_t errno_header_files=0,errno_header_bytes=0,errno_header_extent_bytes=0,errno_archive_bytes=0,errno_archive_members=0;
    uint64_t stdio_header_files=0,stdio_header_bytes=0,stdio_header_extent_bytes=0,stdio_archive_bytes=0,stdio_archive_members=0;
    uint64_t freestanding_header_files=0,freestanding_header_bytes=0,freestanding_header_extent_bytes=0;
    uint64_t cstdlib_header_files=0,cstdlib_header_bytes=0,cstdlib_header_extent_bytes=0,cstdlib_archive_bytes=0,cstdlib_archive_members=0;
    uint64_t output_header_files=0,output_header_bytes=0,output_header_extent_bytes=0,output_archive_bytes=0,output_archive_members=0;
    uint64_t string_header_files=0,string_header_bytes=0,string_header_extent_bytes=0;
    uint64_t functional_header_files=0,functional_header_bytes=0,functional_header_extent_bytes=0,functional_archive_bytes=0,functional_archive_members=0;
    uint64_t vector_header_files=0,vector_header_bytes=0,vector_header_extent_bytes=0;
    uint64_t platform_header_files=0,platform_header_bytes=0,platform_header_extent_bytes=0,platform_archive_bytes=0,platform_archive_members=0;
    uint64_t process_header_files=0,process_header_bytes=0,process_header_extent_bytes=0,process_archive_bytes=0,process_archive_members=0;
    uint64_t memory_header_files=0,memory_header_bytes=0,memory_header_extent_bytes=0,memory_archive_bytes=0,memory_archive_members=0;
    uint64_t stdexcept_header_files=0,stdexcept_header_bytes=0,stdexcept_header_extent_bytes=0,stdexcept_archive_bytes=0,stdexcept_archive_members=0;
    uint64_t worker_header_files=0,worker_header_bytes=0,worker_header_extent_bytes=0,worker_archive_bytes=0,worker_archive_members=0;
    uint64_t system_error_header_files=0,system_error_header_bytes=0,system_error_header_extent_bytes=0,system_error_archive_bytes=0,system_error_archive_members=0;
    uint64_t fs_paths_header_files=0,fs_paths_header_bytes=0,fs_paths_header_extent_bytes=0,fs_paths_archive_bytes=0,fs_paths_archive_members=0;
    std::vector<NativeModuleBmiRecord> module_exports,core_module_exports;
    bool headers_dir = false, libraries_dir = false;
    bool modules_installed=false,modules_selected=false;
    bool system_installed=false,system_selected=false;
    bool network_installed=false,network_selected=false;
    bool errno_installed=false,errno_selected=false;
    bool stdio_installed=false,stdio_selected=false,freestanding_headers_installed=false,freestanding_headers_selected=false,cstdlib_installed=false,cstdlib_selected=false,output_installed=false,output_selected=false,string_installed=false,string_selected=false,functional_installed=false,functional_selected=false,vector_installed=false,vector_selected=false,platform_installed=false,platform_selected=false,process_installed=false,process_selected=false,memory_installed=false,memory_selected=false,stdexcept_installed=false,stdexcept_selected=false,worker_installed=false,worker_selected=false,system_error_installed=false,system_error_selected=false,fs_paths_installed=false,fs_paths_selected=false;
    bool core_headers_installed=false,core_headers_selected=false,core_module_installed=false,core_module_selected=false;
    bool accepted() const { return error.empty() && !root.empty() && !manifest.empty() && !driver.empty() &&
        !sysroot.empty() && !include_dir.empty() && !runtime_archive.empty() && headers_dir && libraries_dir &&
        header_files==kNativeSdkHeaderCount && archive_members>0 &&
        (profile=="native-minimal" || profile=="native-modular" || profile=="native-core-headers" || profile=="native-core-module" || profile=="native-system" || profile=="native-network" || profile=="native-freestanding-errno" || profile=="native-freestanding-stdio" || profile=="native-freestanding-headers" || profile=="native-freestanding-runtime") &&
        errno_installed==(profile=="native-freestanding-errno"||profile=="native-freestanding-stdio"||profile=="native-freestanding-runtime") &&
        stdio_installed==(profile=="native-freestanding-stdio"||profile=="native-freestanding-runtime") &&
        freestanding_headers_installed==(profile=="native-freestanding-headers"||profile=="native-freestanding-runtime") &&
        cstdlib_installed==(profile=="native-freestanding-runtime") &&
        output_installed==(profile=="native-freestanding-runtime") &&
        string_installed==(profile=="native-freestanding-runtime") &&
        functional_installed==(profile=="native-freestanding-runtime") &&
        vector_installed==(profile=="native-freestanding-runtime") &&
        platform_installed==(profile=="native-freestanding-runtime") &&
        process_installed==(profile=="native-freestanding-runtime") &&
        memory_installed==(profile=="native-freestanding-runtime") &&
        stdexcept_installed==(profile=="native-freestanding-runtime") &&
        worker_installed==(profile=="native-freestanding-runtime") &&
        system_error_installed==(profile=="native-freestanding-runtime") &&
        fs_paths_installed==(profile=="native-freestanding-runtime") &&
        (process_selected ? (process_installed && platform_selected &&
          process_header_files==kNativeSdkProcessHeaderCount && process_header_extent_bytes && !process_include_dir.empty() &&
          !process_archive.empty() && process_archive_bytes && process_archive_members==1) :
         (process_include_dir.empty() && process_archive.empty() && !process_header_files && !process_header_bytes &&
          !process_header_extent_bytes && !process_archive_bytes && !process_archive_members)) &&
        (memory_selected ? (memory_installed && cstdlib_selected && functional_selected &&
          memory_header_files==kNativeSdkMemoryHeaderCount && memory_header_extent_bytes && !memory_include_dir.empty() &&
          !memory_archive.empty() && memory_archive_bytes && memory_archive_members==1) :
         (memory_include_dir.empty() && memory_archive.empty() && !memory_header_files && !memory_header_bytes &&
          !memory_header_extent_bytes && !memory_archive_bytes && !memory_archive_members)) &&
        (stdexcept_selected ? (stdexcept_installed && memory_selected && functional_selected && string_selected &&
          stdexcept_header_files==kNativeSdkStdexceptHeaderCount && stdexcept_header_extent_bytes && !stdexcept_include_dir.empty() &&
          !stdexcept_archive.empty() && stdexcept_archive_bytes && stdexcept_archive_members==1) :
         (stdexcept_include_dir.empty() && stdexcept_archive.empty() && !stdexcept_header_files && !stdexcept_header_bytes &&
          !stdexcept_header_extent_bytes && !stdexcept_archive_bytes && !stdexcept_archive_members)) &&
        (worker_selected ? (worker_installed && memory_selected && functional_selected && stdio_selected &&
          worker_header_files==kNativeSdkWorkerHeaderCount && worker_header_extent_bytes && !worker_include_dir.empty() &&
          !worker_archive.empty() && worker_archive_bytes && worker_archive_members==4) :
         (worker_include_dir.empty() && worker_archive.empty() && !worker_header_files && !worker_header_bytes &&
          !worker_header_extent_bytes && !worker_archive_bytes && !worker_archive_members)) &&
        (system_error_selected ? (system_error_installed && stdexcept_selected && memory_selected && functional_selected && stdio_selected &&
          system_error_header_files==kNativeSdkSystemErrorHeaderCount && system_error_header_extent_bytes && !system_error_include_dir.empty() &&
          !system_error_archive.empty() && system_error_archive_bytes && system_error_archive_members==1) :
         (system_error_include_dir.empty() && system_error_archive.empty() && !system_error_header_files && !system_error_header_bytes &&
          !system_error_header_extent_bytes && !system_error_archive_bytes && !system_error_archive_members)) &&
        (fs_paths_selected ? (fs_paths_installed && stdio_selected && errno_selected &&
          fs_paths_header_files==kNativeSdkFsPathsHeaderCount && fs_paths_header_extent_bytes && !fs_paths_include_dir.empty() &&
          !fs_paths_archive.empty() && fs_paths_archive_bytes && fs_paths_archive_members==4) :
         (fs_paths_include_dir.empty() && fs_paths_archive.empty() && !fs_paths_header_files && !fs_paths_header_bytes &&
          !fs_paths_header_extent_bytes && !fs_paths_archive_bytes && !fs_paths_archive_members)) &&
        (platform_selected ? (platform_installed && vector_selected && functional_selected && string_selected &&
          platform_header_files==kNativeSdkPlatformHeaderCount && platform_header_extent_bytes && !platform_include_dir.empty() &&
          !platform_archive.empty() && platform_archive_bytes && platform_archive_members==4) :
         (platform_include_dir.empty() && platform_archive.empty() && !platform_header_files && !platform_header_bytes &&
          !platform_header_extent_bytes && !platform_archive_bytes && !platform_archive_members)) &&
        (functional_selected ? (functional_installed && string_selected && cstdlib_selected &&
          functional_header_files==kNativeSdkFunctionalHeaderCount && functional_header_extent_bytes && !functional_include_dir.empty() &&
          !functional_archive.empty() && functional_archive_bytes && functional_archive_members==1) :
         (functional_include_dir.empty() && functional_archive.empty() && !functional_header_files && !functional_header_bytes &&
          !functional_header_extent_bytes && !functional_archive_bytes && !functional_archive_members)) &&
        (vector_selected ? (vector_installed && functional_selected && string_selected &&
          vector_header_files==kNativeSdkVectorHeaderCount && vector_header_extent_bytes && !vector_include_dir.empty()) :
         (vector_include_dir.empty() && !vector_header_files && !vector_header_bytes && !vector_header_extent_bytes)) &&
        (string_selected ? (string_installed && cstdlib_selected && output_selected && freestanding_headers_selected &&
          string_header_files==kNativeSdkStringHeaderCount && string_header_extent_bytes && !string_include_dir.empty()) :
         (string_include_dir.empty() && !string_header_files && !string_header_bytes && !string_header_extent_bytes)) &&
        (output_selected ? (output_installed && stdio_selected && errno_selected && cstdlib_selected &&
          output_header_files==kNativeSdkOutputHeaderCount && output_header_extent_bytes && !output_include_dir.empty() &&
          !output_archive.empty() && output_archive_bytes && output_archive_members==1) :
         (output_include_dir.empty() && output_archive.empty() && !output_header_files && !output_header_bytes &&
          !output_header_extent_bytes && !output_archive_bytes && !output_archive_members)) &&
        (cstdlib_selected ? (cstdlib_installed && stdio_selected && errno_selected && freestanding_headers_selected &&
          cstdlib_header_files==kNativeSdkCstdlibHeaderCount && cstdlib_header_extent_bytes && !cstdlib_include_dir.empty() &&
          !cstdlib_archive.empty() && cstdlib_archive_bytes && cstdlib_archive_members==kNativeSdkCstdlibMemberCount) :
         (cstdlib_include_dir.empty() && cstdlib_archive.empty() && !cstdlib_header_files && !cstdlib_header_bytes &&
          !cstdlib_header_extent_bytes && !cstdlib_archive_bytes && !cstdlib_archive_members)) &&
        (stdio_selected ? (stdio_installed && errno_selected && stdio_header_files==kNativeSdkStdioHeaderCount && stdio_header_extent_bytes && !stdio_include_dir.empty() && !stdio_archive.empty() && stdio_archive_bytes && stdio_archive_members==kNativeSdkStdioMemberCount) :
         (stdio_include_dir.empty() && stdio_archive.empty() && !stdio_header_files && !stdio_header_bytes && !stdio_header_extent_bytes && !stdio_archive_bytes && !stdio_archive_members)) &&
        (freestanding_headers_selected ? (freestanding_headers_installed && !freestanding_include_dir.empty() && freestanding_header_files==kNativeSdkFreestandingHeaderCount && freestanding_header_extent_bytes) :
         (freestanding_include_dir.empty() && !freestanding_header_files && !freestanding_header_bytes && !freestanding_header_extent_bytes)) &&
        (errno_selected ? (errno_installed && errno_header_files==kNativeSdkErrnoHeaderCount && errno_header_extent_bytes && !errno_include_dir.empty() && !errno_archive.empty() && errno_archive_bytes && errno_archive_members==1) :
         (errno_include_dir.empty() && errno_archive.empty() && !errno_header_files && !errno_header_bytes && !errno_header_extent_bytes && !errno_archive_bytes && !errno_archive_members)) &&
        system_installed==(profile=="native-system") &&
        (system_selected ? (system_installed && system_header_files==1 && system_header_extent_bytes && !system_header.empty() && !system_include_dir.empty() && !system_archive.empty() && system_archive_bytes && system_archive_members==1) :
         (system_header.empty() && system_include_dir.empty() && system_archive.empty() && !system_header_files && !system_header_bytes && !system_header_extent_bytes && !system_archive_bytes && !system_archive_members)) &&
        network_installed==(profile=="native-network") &&
        (network_selected ? (network_installed && network_header_files==1 && network_header_extent_bytes && !network_header.empty() && !network_include_dir.empty() && !network_archive.empty() && network_archive_bytes && network_archive_members==1) :
         (network_header.empty() && network_include_dir.empty() && network_archive.empty() && !network_header_files && !network_header_bytes && !network_header_extent_bytes && !network_archive_bytes && !network_archive_members)) &&
        core_headers_installed==(profile=="native-core-headers"||profile=="native-core-module") &&
        core_module_installed==(profile=="native-core-module") &&
        (core_headers_selected ? (core_headers_installed && !core_include_dir.empty() && core_header_files==kNativeSdkCoreHeaderCount && core_header_extent_bytes) :
          (core_include_dir.empty() && !core_header_files && !core_header_bytes && !core_header_extent_bytes)) &&
        (core_module_selected ? (core_module_installed && core_headers_selected && !core_module_bmi.empty() && !core_module_object.empty() && core_module_bmi_bytes && core_module_object_bytes && core_module_records==2 && core_module_exports.size()==2) :
          (core_module_bmi.empty() && core_module_object.empty() && !core_module_bmi_bytes && !core_module_object_bytes && !core_module_records && core_module_exports.empty())) &&
        modules_installed==(profile=="native-modular") &&
        (modules_selected ? (modules_installed && !module_bmi.empty() && !module_object.empty() &&
            module_bmi_bytes && module_object_bytes && module_records==2 && module_exports.size()==2) :
            (module_bmi.empty() && module_object.empty() && !module_bmi_bytes && !module_object_bytes &&
             !module_records && module_exports.empty())); }
};

NativeSdkDiscovery discover_native_sdk(const std::string& root,
    const std::string& expected_version, bool consume = false,bool select_modules=false,bool select_core_headers=false,bool select_core_module=false,bool select_system=false,bool select_network=false,bool select_errno=false,bool select_stdio=false,bool select_freestanding_headers=false);

} // namespace driver
