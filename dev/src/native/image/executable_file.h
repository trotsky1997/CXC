#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "native/target.h"

// The static Linux x86-64 executable both native outputs write
// (lowir2native's image and link mode's linker): the ELF and program
// headers, then one PT_LOAD per protection class (code r-x, constants r--,
// data and zero-filled storage rw-) and PT_GNU_STACK. No section headers.
namespace native {

inline constexpr char linux_x64_interpreter[]="/lib64/ld-linux-x86-64.so.2";

struct ExecutableLayout
{
	Target target = Target::Linux;
	uint64_t text_offset = 0;
	uint64_t text_address = 0;
	uint64_t rodata_offset = 0;
	uint64_t rodata_address = 0;
	uint64_t data_offset = 0;
	uint64_t data_address = 0;
	uint64_t bss_address = 0;
	unsigned headers = 0;
	bool has_rodata = false;
	bool has_data = false;
    bool has_tls=false;
    bool shared=false;
    uint64_t dynamic_offset=0,dynamic_bytes=0,relro_offset=0,relro_bytes=0;
    uint64_t tls_offset=0,tls_address=0,tls_file_bytes=0,tls_memory_bytes=0,tls_align=1;
	std::vector<uint64_t> rebases; // Preferred addresses of pointers adjusted by dyld.
};

// The file offsets and addresses of segments of these sizes, each aligned
// to its contents' largest alignment (the text at least 16, the
// zero-filled storage at least 64; the others start on pages).
ExecutableLayout layout_executable(uint64_t text_bytes, uint64_t rodata_bytes, uint64_t data_bytes, uint64_t bss_bytes,
	uint64_t text_align = 16, uint64_t rodata_align = 1, uint64_t data_align = 1, uint64_t bss_align = 64,
	Target target = Target::Linux,bool static_tls=false,bool shared=false);

// Writes the executable (mode 0755). Trailing zero bytes of the data take
// no file space: the segment's memory size covers them.
bool write_executable_file(const std::string& path, const ExecutableLayout& layout, const std::vector<uint8_t>& text,
	const std::vector<uint8_t>& rodata, const std::vector<uint8_t>& data, uint64_t bss_bytes, uint64_t entry,
	std::string& error);

// The Mach-O implementation uses the same final segment layout and buffers.
ExecutableLayout layout_macho_executable(uint64_t text_bytes, uint64_t rodata_bytes, uint64_t data_bytes,
	uint64_t bss_bytes, uint64_t text_align, uint64_t rodata_align, uint64_t data_align, uint64_t bss_align,
	Target target);
bool write_arm64_macho(const std::string& path, const ExecutableLayout& layout, const std::vector<uint8_t>& text,
	const std::vector<uint8_t>& rodata, const std::vector<uint8_t>& data, uint64_t bss_bytes, uint64_t entry,
	std::string& error);

bool write_macho_executable(const std::string& path, const ExecutableLayout& layout, const std::vector<uint8_t>& text,
	const std::vector<uint8_t>& rodata, const std::vector<uint8_t>& data, uint64_t bss_bytes, uint64_t entry,
	std::string& error);

} // namespace native
