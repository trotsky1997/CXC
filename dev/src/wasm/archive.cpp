#include "wasm/object_reader.h"

#include "support/archive.h"
#include <algorithm>
#include <fstream>
#if __STDC_HOSTED__
#include <sys/stat.h>
#else
#include <cx/filesystem_path_native.hpp>
#endif
#include "support/path_identity.h"

namespace wasm {

namespace {

void archive_objects(const Bytes& bytes, const std::string& path, std::vector<Object>& objects)
{
	std::vector<archive::Member> members;
	std::string error;
	if (!archive::members(bytes.data, members, error))
		throw WasmError(path + ": " + error);
	for (const auto& member : members)
	{
		Object object;
		object.path = path + "(" + member.name + ")";
		object.archive_member = true;
		Bytes payload;
		payload.data.assign(bytes.data.begin() + member.offset, bytes.data.begin() + member.offset + member.size);
		read_object_bytes(payload, object);
		objects.push_back(std::move(object));
	}
}

} // namespace

Bytes read_link_file(const std::string& path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file)
		throw WasmError("cannot read Wasm link input: " + path);
	Bytes bytes;
#if __STDC_HOSTED__
	struct stat status;
	if (::stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode) && status.st_size > 0)
		bytes.data.reserve(static_cast<size_t>(status.st_size));
#else
	cx_fs_info status{};
	if (cx_fs_status(path.c_str(), path.size(), true, &status) == 0 &&
		status.type == CX_FS_REGULAR && status.size > 0)
		bytes.data.reserve(static_cast<size_t>(status.size));
#endif
	char chunk[65536];
	while (file)
	{
		file.read(chunk, sizeof chunk);
		const std::streamsize count = file.gcount();
		bytes.data.insert(bytes.data.end(), chunk, chunk + count);
	}
	if (file.bad() || !file.eof())
		throw WasmError("cannot read Wasm link input: " + path);
	return bytes;
}

void read_link_inputs(const std::string& path, LinkInputs& inputs, bool once)
{
	path_identity::Key identity;
	if (!path_identity::read(path, identity))
		throw WasmError("cannot read Wasm link input: " + path);
	if (once && std::find(inputs.files.begin(), inputs.files.end(), identity) != inputs.files.end())
		return;
	inputs.files.push_back(identity);
	auto& objects = inputs.objects;
	const Bytes bytes = read_link_file(path);
	const std::string magic(bytes.data.begin(), bytes.data.begin() + std::min<size_t>(8, bytes.data.size()));
	if (magic == "!<arch>\n")
		archive_objects(bytes, path, objects);
	else
	{
		Object object;
		object.path = path;
		read_object_bytes(bytes, object);
		objects.push_back(std::move(object));
	}
}

} // namespace wasm
