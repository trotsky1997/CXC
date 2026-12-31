// SPDX-License-Identifier: Apache-2.0
#include "driver/native_cpp2.h"
#include "native/image/executable_file.h"
#include "native/image/executable_mode.h"
#include "native/object/elf_object.h"
#include "preprocess/source/source_files.h"
#include "preprocess/source/tu_dependency_facts.h"
#if !__STDC_HOSTED__
#include "support/native_regular_input.h"
#endif

namespace {
bool reject(const char* path, const char* message)
{
	std::string raw = "keep", error;
	FileIdentity identity{ 11, 12 };
	return !driver::read_native_cpp2_source(path, raw, identity, error) &&
		error == message && raw == "keep" && identity.device == 11 && identity.inode == 12;
}

bool image(const char* path, native::Target target)
{
	const std::vector<uint8_t> text{ 0x11, 0, 0x80, 0xff }, rodata{ 1, 2, 3 }, data{ 42, 0, 0 };
	const auto layout = native::layout_executable(text.size(), rodata.size(), data.size(),
		20, 16, 1, 1, 64, target);
	std::string error;
	if (!native::write_executable_file(path, layout, text, rodata, data, 20, layout.text_address, error))
		return false;
	std::vector<uint8_t> bytes;
	if (!native::object::read_object_bytes(path, bytes, error) || bytes.size() <= layout.data_offset ||
		bytes[layout.data_offset] != 42 || bytes[layout.rodata_offset] != 1)
		return false;
	for (size_t i = 0; i < text.size(); ++i)
		if (bytes[layout.text_offset + i] != text[i])
			return false;
	return true;
}

#if !__STDC_HOSTED__
int provider(bool test_permissions)
{
	using namespace cx::native;
	const char malformed[] = "source\0bad";
	if (open_read_input(nullptr, 4) >= 0 || open_read_input("source", 6) >= 0 ||
		open_read_input(malformed, sizeof malformed) >= 0 || open_read_input("", 1) >= 0 ||
		set_executable_mode(malformed, sizeof malformed) == 0 || set_executable_mode("missing", 8) == 0)
		return 21;
	if (test_permissions && open_read_input("denied", 7) != -13)
		return 22;
	RegularInputInfo untouched{ 11, 12, 13 };
	if (regular_input_info(-1, untouched) == 0)
		return 23;
	int fd = open_read_input("fifo", 5);
	if (fd < 3 || regular_input_info(fd, untouched) == 0 ||
		untouched.device != 11 || untouched.inode != 12 || untouched.size != 13 ||
		close_capture(fd) != 0 || fd != -1)
		return 24;
	cxc::support::NativeRegularInput before("replace");
	if (!before.file() || before.info().size != 6 || remove_capture_file("replace", 8) != 0)
		return 25;
	std::FILE* file = std::fopen("replace", "wb");
	if (!file || std::fwrite("new", 1, 3, file) != 3 || std::fclose(file) != 0)
		return 26;
	cxc::support::NativeRegularInput after("replace");
	RegularInputInfo pinned{};
	if (!after.file() || after.info().size != 3 || regular_input_info(::fileno(before.file()), pinned) ||
		pinned.size != 6 || pinned.inode != before.info().inode || pinned.device != before.info().device ||
		(pinned.device == after.info().device && pinned.inode == after.info().inode))
		return 27;
	char bytes[3];
	if (::cx_fseek64(before.file(), 3, SEEK_SET) || std::fread(bytes, 1, 3, before.file()) != 3 ||
		std::string(bytes, 3) != "old" || std::fread(bytes, 1, 3, after.file()) != 3 ||
		std::string(bytes, 3) != "new")
		return 28;
	return 0;
}
#endif
}

int main(int argc, char**)
{
#if !__STDC_HOSTED__
	if (const int code = provider(argc > 1))
		return code;
#endif
	std::string raw, error;
	FileIdentity original{}, next{};
	if (!driver::read_native_cpp2_source("source", raw, original, error) || raw != "main: () -> int = 42;\n")
		return 1;
	driver::NativeCpp2Translation result;
	if (!driver::translate_native_cpp2(raw, result) || result.generated.find("return 42") == std::string::npos)
		return 2;
	for (const char* name : { "hard", "symlink" })
		if (!driver::read_native_cpp2_source(name, raw, next, error) || !(original == next))
			return 3;
	if (!driver::read_native_cpp2_source("exact", raw, next, error) ||
		raw.size() != driver::NativeCpp2Translation::max_source_bytes)
		return 4;
	for (size_t i = 0; i < raw.size(); ++i)
		if (static_cast<unsigned char>(raw[i]) != static_cast<unsigned char>(i))
			return 5;
	if (!driver::read_native_cpp2_source("empty", raw, next, error) || !raw.empty())
		return 6;
	if (!reject("missing", "cannot open Cpp2 source") || !reject("loop", "cannot open Cpp2 source") ||
		!reject("too-big", "Cpp2 source byte budget exceeded") ||
		(argc > 1 && !reject("denied", "cannot open Cpp2 source")))
		return 7;
	for (const char* name : { ".", "fifo", "/dev/null" })
		if (!reject(name, "Cpp2 source must be a regular file"))
			return 8;
	NativeTuDependencyFacts facts;
	SourceFiles files(SourceTranslation{});
	files.set_dependency_facts(&facts);
	auto* regular = files.open_primary("source");
	if (!regular || !(regular->identity() == original) || files.open("hard") != regular ||
		files.open("symlink") != regular || !facts.complete || files.open("/dev/null"))
		return 9;
	auto* device = files.open_primary("/dev/null");
	if (!device || device->buffer().size() || facts.complete || files.open_primary(".") ||
		files.open_primary("fifo") || files.open_primary("missing"))
		return 10;
	std::vector<uint8_t> long_file;
	if (!native::object::read_object_bytes("exact", long_file, error) ||
		long_file.size() != driver::NativeCpp2Translation::max_source_bytes ||
		native::object::read_object_bytes("missing", long_file, error) ||
		native::object::read_object_bytes(".", long_file, error))
		return 11;
	for (size_t i = 0; i < long_file.size(); ++i)
		if (long_file[i] != static_cast<unsigned char>(i))
			return 12;
	native::object::ObjectFile object;
	if (!native::object::read_elf_object("sample.o", object, error) || object.sections.size() < 2)
		return 13;
	if (!image("elf", native::Target::Linux))
		return 14;
	if (!image("arm64-elf", native::Target::AArch64Linux))
		return 15;
	if (!image("macho", native::Target::MacOS))
		return 16;
	if (!image("arm64-macho", native::Target::AArch64MacOS))
		return 17;
	if (native::set_executable_mode("mode-link") || native::set_executable_mode("missing") == 0)
		return 18;
	return 42;
}
