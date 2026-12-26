#include "native/image/macho_signature.h"
#include "support/content_sha256.h"

#include <algorithm>
#include <cstring>

namespace native {
namespace {
void big(std::vector<uint8_t>& out, uint32_t value)
{
	for (int i = 24; i >= 0; i -= 8)
		out.push_back(static_cast<uint8_t>(value >> i));
}


}

void set_macho_uuid(std::vector<uint8_t>& image, size_t offset)
{
	uint8_t digest[32];
	cxc::content_identity::sha256_bytes(image.data(), image.size(), digest);
	// RFC 9562 variant, content-derived UUID (version 8).
	digest[6] = (digest[6] & 15) | 0x80;
	digest[8] = (digest[8] & 63) | 0x80;
	std::copy(digest, digest + 16, image.begin() + offset);
}

uint64_t macho_signature_size(uint64_t limit)
{
	return 24 + 96 + ((limit + 4095) / 4096) * 32;
}

void append_macho_signature(std::vector<uint8_t>& out, uint64_t executable_bytes)
{
	const uint32_t limit = out.size(), size = macho_signature_size(limit);
	const uint32_t super[] = { 0xfade0cc0, size, 1, 0, 24, 0 };
	for (auto word : super)
		big(out, word);
	// CS_CodeDirectory v0x20400, CS_ADHOC | CS_LINKER_SIGNED, SHA-256.
	const uint32_t directory[] = { 0xfade0c02, size - 24, 0x20400, 0x20002, 96, 88, 0, (limit + 4095u) / 4096u, limit,
		0x2002000c, 0, 0, 0, 0, 0, 0, 0, 0, 0, static_cast<uint32_t>(executable_bytes), 0, 1 };
	for (auto word : directory)
		big(out, word);
	const char identifier[8] = "cppgm";
	out.insert(out.end(), identifier, identifier + 8);
	for (uint64_t i = 0; i < limit; i += 4096)
	{
		uint8_t digest[32];
		cxc::content_identity::sha256_bytes(out.data() + i, std::min<uint64_t>(4096, limit - i), digest);
		out.insert(out.end(), digest, digest + 32);
	}
}
} // namespace native
