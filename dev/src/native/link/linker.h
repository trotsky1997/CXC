#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "native/object/object_file.h"
#include "native/link/gpu_relocations.h"
#include "native/link/elf_shared.h"
#include "native/link/runtime_library.h"
#include "native/link/native_strict_runtime_obligation.h"
#include "native/object/native_runtime_obligation_record.h"
#include <array>
#include "native/link/gpu_archives.h"
#include "native/target.h"
#include "support/telemetry.h"

// Internal linker: relocatable objects (this compiler's and
// host-compiled helpers, in command-line order) and the runtime library
// members they need -> one executable. Explicit Linux shared inputs
// additionally enable imports of C ABI functions from selected libraries.
//
// - COMDAT groups: the first group with a signature is kept, later ones
//   are discarded whole (their symbols become references).
// - Symbols: a global definition (strong) takes precedence over weak ones
//   and over common symbols; two strong definitions of a name are an
//   error; a strong reference no input or runtime member defines is an
//   error; a weak reference left undefined is address 0.
// - The runtime library (native/link/runtime_library.h) defines, as weak
//   symbols, what the inputs still need: the process entry, which runs
//   every .init_array entry in link order, calls `main` (which must be
//   defined), then the exit handlers and the .fini_array entries last to
//   first; the exception runtime; allocation; type information.
// - Layout: one segment per protection class (code; constants and the
//   startup arrays; data and zero-filled storage), sections in input
//   order; GOT-relative references get a slot each in the data segment.
// - Relocations: the x86-64 psABI absolute, PC-relative, PLT and GOT
//   forms, range checked.
namespace native {

struct DeviceRelocationBatch
{
	std::string object;
	std::string section;
	std::string architecture;
	uint64_t relocations = 0;
	uint64_t pc_relative64 = 0;
	link::RelocationDevice requested = link::RelocationDevice::cpu;
	link::RelocationDevice used = link::RelocationDevice::cpu;
	bool eligible = false;
	bool attempted = false;
	bool completed = false;
	bool fallback = false;
	std::string reason;
};

struct DeviceSymbolBatch
{
	std::string architecture;
	link::RelocationDevice requested = link::RelocationDevice::cpu;
	link::RelocationDevice used = link::RelocationDevice::cpu;
	uint64_t objects = 0;
	uint64_t candidates = 0;
	uint64_t names = 0;
	bool eligible = false;
	bool attempted = false;
	bool completed = false;
	bool fallback = false;
	std::string reason;
};

// Final link correlation is not a standalone Strict source proof.
struct RuntimeObligationSite {
    uint32_t object=UINT32_MAX,section=UINT32_MAX,target_object=UINT32_MAX,target_symbol=UINT32_MAX;
    uint64_t offset=0,place=0,target=0,image_offset=0;
    std::array<uint8_t,4> field{};
    bool observed=false;
};
struct RuntimeObligationClosure {
    bool requested=false,closed=false;
    link::NativeAllocationInputObligation input;
    link::NativeAllocationProviderBinding provider;
    NativeRuntimeAllocationRecord record;
    std::string caller_path;
    std::array<RuntimeObligationSite,4> sites{};
};

struct LinkStats
{
    link::SharedReport shared;
    RuntimeObligationClosure obligation;
	telemetry::Counter objects = 0;
	telemetry::Counter sections = 0;
	telemetry::Counter discarded_groups = 0;
	telemetry::Counter symbols = 0;
	telemetry::Counter relocations = 0;
	telemetry::Counter got_slots = 0;
	telemetry::Counter runtime_members = 0;
    uint64_t archive_inputs=0,archive_member_decodes=0,archive_prior_object_visits=0,archive_prior_symbol_visits=0;
    uint64_t archive_selected_symbol_visits=0,archive_wanted_visits=0,archive_index_lookups=0,archive_index_hits=0,archive_synthetic_main_moves=0;
    uint64_t input_sections_checked=0,input_symbols_checked=0,input_relocations_checked=0,input_objects_checked=0;
    uint64_t entry_address=0,executable_bytes=0;
    bool validated_inputs=false,validated_image=false;
    RuntimeBuildStats runtime;
    uint64_t runtime_tls_file_bytes=0,runtime_tls_memory_bytes=0,runtime_tls_block_bytes=0,runtime_tls_relocations=0;
    uint64_t runtime_tls_alignment=0,runtime_tls_control_bytes=0,runtime_thread_state_symbols=0;
    std::string sdk_root,sdk_sysroot,sdk_runtime_archive;
    uint64_t sdk_runtime_members_decoded=0,sdk_runtime_members_selected=0;
    std::string sdk_system_archive;
    uint64_t sdk_system_members_decoded=0,sdk_system_members_selected=0;
    std::string sdk_network_archive;
    uint64_t sdk_network_members_decoded=0,sdk_network_members_selected=0;
    std::string sdk_errno_archive;
    uint64_t sdk_errno_members_decoded=0,sdk_errno_members_selected=0;
    std::string sdk_stdio_archive;
    uint64_t sdk_stdio_members_decoded=0,sdk_stdio_members_selected=0;
    std::string sdk_cstdlib_archive;
    uint64_t sdk_cstdlib_members_decoded=0,sdk_cstdlib_members_selected=0;
    std::string sdk_process_archive,sdk_memory_archive,sdk_stdexcept_archive,sdk_worker_archive,sdk_system_error_archive,sdk_fs_paths_archive;
    uint64_t sdk_process_members_decoded=0,sdk_process_members_selected=0;
    uint64_t sdk_memory_members_decoded=0,sdk_memory_members_selected=0;
    uint64_t sdk_stdexcept_members_decoded=0,sdk_stdexcept_members_selected=0;
    uint64_t sdk_worker_members_decoded=0,sdk_worker_members_selected=0;
    uint64_t sdk_system_error_members_decoded=0,sdk_system_error_members_selected=0;
    uint64_t sdk_fs_paths_members_decoded=0,sdk_fs_paths_members_selected=0;
    std::string sdk_platform_archive;
    uint64_t sdk_platform_members_decoded=0,sdk_platform_members_selected=0;
    std::string sdk_functional_archive;
    uint64_t sdk_functional_members_decoded=0,sdk_functional_members_selected=0;
    std::string sdk_output_archive;
    uint64_t sdk_output_members_decoded=0,sdk_output_members_selected=0;


	telemetry::Counter text_bytes = 0;
	telemetry::Counter rodata_bytes = 0;
	telemetry::Counter data_bytes = 0;
	telemetry::Counter bss_bytes = 0;
	telemetry::Milliseconds runtime_ms = 0;
	telemetry::Milliseconds link_ms = 0;
	// Actual numeric device batches; ordinary CPU linking keeps these empty.
	uint64_t device_relocation_cpu = 0;
	uint64_t device_relocation_gpu = 0;
	uint64_t device_relocation_fallback_sections = 0;
	uint64_t device_relocation_pc64_cpu = 0, device_relocation_pc64_gpu = 0;
	std::vector<DeviceRelocationBatch> device_batches;
	// Actual initial-object symbol stage groups; runtime members still use
	// the original incremental resolver. Default CPU linking leaves these zero.
	uint64_t device_symbol_cpu = 0;
	uint64_t device_symbol_gpu = 0;
	uint64_t device_symbol_candidates = 0;
	uint64_t device_symbol_fallbacks = 0;
	DeviceSymbolBatch device_symbol_batch;
	// Filled while ordinary AArch64 input archives are selected, before link().
	uint64_t device_archive_cpu_queries = 0, device_archive_gpu_queries = 0;
	uint64_t device_archive_candidates = 0, device_archive_selected_members = 0;
	uint64_t device_archive_original_cpu_queries = 0, device_archive_fallbacks = 0;
	std::vector<link::ArchiveDeviceBatch> device_archive_batches;
};

// Links `objects` into the executable `output`. Returns false with
// `error` set for duplicate or unresolved symbols, a missing `main`,
// unsupported relocations or an I/O failure.
bool link_executable(std::vector<object::ObjectFile>& objects, const std::string& output, std::string& error,
	LinkStats* stats, Target target = Target::Linux, bool startup = true, bool default_libraries = true,
	link::RelocationDevice relocation_device = link::RelocationDevice::cpu,
    const link::SharedInputs* shared = nullptr);

} // namespace native
