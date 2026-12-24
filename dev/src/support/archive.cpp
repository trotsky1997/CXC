#include "support/archive.h"

#include <cstring>
#include <map>

namespace archive {
namespace {
bool number(const std::string& field, size_t& result)
{
	const auto last = field.find_last_not_of(' ');
	if (last == std::string::npos)
		return false;
	result = 0;
	for (size_t i = 0; i <= last; ++i)
	{
		const unsigned d = static_cast<unsigned>(field[i] - '0');
		if (d > 9 || result > (SIZE_MAX - d) / 10)
			return false;
		result = 10 * result + d;
	}
	return true;
}
}

bool members(const std::vector<uint8_t>& bytes, std::vector<Member>& output, std::string& error)
{
	error = "malformed archive";
	if (bytes.size() < 8 || std::memcmp(bytes.data(), "!<arch>\n", 8))
		return false;
	std::string names;
	for (size_t pos = 8; pos < bytes.size();)
	{
		if (bytes.size() - pos < 60 || bytes[pos + 58] != '`' || bytes[pos + 59] != '\n')
			return false;
		const char* header = reinterpret_cast<const char*>(bytes.data() + pos);
		std::string name(header, 16);
		name.erase(name.find_last_not_of(' ') + 1);
		pos += 60;
		size_t length;
		if (!number(std::string(header + 48, 10), length) || length > bytes.size() - pos)
			return false;
		size_t at = pos;
		pos += length;
		if ((length & 1) && (pos == bytes.size() || bytes[pos++] != '\n'))
			return false;
		if (name == "//")
		{
			names.assign(reinterpret_cast<const char*>(bytes.data() + at), length);
			continue;
		}
		if (name.compare(0, 3, "#1/") == 0)
		{
			size_t count;
			if (!number(name.substr(3), count) || count > length)
				return false;
			name.assign(reinterpret_cast<const char*>(bytes.data() + at), count);
			name.erase(name.find_last_not_of('\0') + 1);
			at += count;
			length -= count;
		}
		else if (name.size() > 1 && name[0] == '/' && name[1] >= '0' && name[1] <= '9')
		{
			size_t off;
			if (!number(name.substr(1), off) || off >= names.size())
				return false;
			const auto end = names.find('\n', off);
			if (end == std::string::npos)
				return false;
			name = names.substr(off, end - off);
		}
		if (name == "/" || name == "/SYM64/" || name.compare(0, 9, "__.SYMDEF") == 0)
			continue;
		if (!name.empty() && name.back() == '/')
			name.pop_back();
		output.push_back(Member{ name, at, length });
	}
	error.clear();
	return true;
}

SymbolIndex symbol_index(const std::vector<uint8_t>& bytes,const std::vector<Member>& members)
{
	SymbolIndex result;
	result.format = "missing-index";
	result.reason = "archive has no supported GNU symbol index";
	if (bytes.size() < 8 || std::memcmp(bytes.data(),"!<arch>\n",8)) return result;
	size_t table = 0, table_size = 0;
	for (size_t position = 8; position < bytes.size();)
	{
		if (bytes.size()-position < 60 || bytes[position+58] != '`' || bytes[position+59] != '\n')
		{ result.reason = "archive index envelope is malformed"; return result; }
		const auto* header = reinterpret_cast<const char*>(bytes.data()+position);
		std::string name(header,16); name.erase(name.find_last_not_of(' ')+1);
		size_t length = 0;
		if (!number(std::string(header+48,10),length) || length > bytes.size()-position-60)
		{ result.reason = "archive index member is truncated"; return result; }
		const auto payload = position+60;
		position = payload+length;
		if (length & 1) {
			if (position == bytes.size() || bytes[position++] != '\n')
			{ result.reason = "archive index member padding is malformed"; return result; }
		}
		if (name.compare(0,9,"__.SYMDEF") == 0 || name.compare(0,3,"#1/") == 0)
		{
			result.format = "bsd";
			result.reason = "this archive index form retains the original CPU member resolver";
			return result;
		}
		if (name == "/" || name == "/SYM64/") {
			if (table != 0) { result.reason = "multiple archive symbol indexes retain the original CPU resolver"; return result; }
			table = payload; table_size = length;
			result.format = name == "/SYM64/" ? "gnu64" : "gnu32";
			result.offset_bits = name == "/SYM64/" ? 64 : 32;
		}
	}
	if (table == 0) return result;
	const size_t width = result.offset_bits / 8;
	const std::string kind = width == 8 ? "GNU64" : "GNU32";
	if (table_size < width) { result.reason = kind+" archive symbol index is truncated"; return result; }
	auto big = [&](size_t at) -> uint64_t {
		uint64_t value = 0;
		for (size_t byte = 0; byte < width; ++byte) value = (value<<8) | bytes[at+byte];
		return value;
	};
	const auto encoded_count = big(table);
	if (encoded_count > (table_size-width)/width) { result.reason = kind+" archive index offsets are truncated"; return result; }
	// The table bound makes this conversion representable on the current host.
	// A GNU64 member position itself is kept at 64 bits until header lookup.
	const auto count = static_cast<size_t>(encoded_count);
	std::map<uint64_t,size_t> headers;
	for (size_t member = 0; member < members.size(); ++member) {
		if (members[member].offset < 60 || !headers.emplace(static_cast<uint64_t>(members[member].offset-60),member).second)
		{ result.reason = "archive index cannot bind ordinary member headers"; return result; }
	}
	std::map<std::string,size_t> providers;
	size_t spelling = table+width+count*width;
	const auto end = table+table_size;
	for (size_t entry = 0; entry < count; ++entry) {
		const auto header = headers.find(big(table+width+entry*width));
		if (header == headers.end()) { result.reason = "archive index names an unavailable member header"; return result; }
		const auto start = spelling;
		while (spelling < end && bytes[spelling] != 0) ++spelling;
		if (spelling == end || spelling == start) { result.reason = "archive index symbol spelling is missing or unterminated"; return result; }
		std::string name(reinterpret_cast<const char*>(bytes.data()+start),spelling-start); ++spelling;
		const auto old = providers.find(name);
		if (old != providers.end()) {
			if (old->second != header->second) { result.reason = "duplicate archive providers retain the original input-order CPU resolver"; return result; }
			continue;
		}
		providers.emplace(name,header->second);
		result.entries.push_back(SymbolIndexEntry{name,header->second});
	}
	result.supported = true; result.reason.clear();
	return result;
}
} // namespace archive
