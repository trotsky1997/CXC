// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#if !__STDC_HOSTED__ && defined(__linux__) && defined(__x86_64__)
#include <cstdlib>
#include <cstring>
#include <cx/native_platform_linux.hpp>
#endif

namespace lowir {
namespace detail {

const std::size_t kFlushBytes = 1 << 20;

// Finished definitions can outlive their IR bodies. The spill holds the
// complete prefix, followed by buffer_ in memory. Offsets are byte counts.
class DefinitionText
{
public:
	DefinitionText() = default;
	DefinitionText(const DefinitionText&) = delete;
	DefinitionText& operator=(const DefinitionText&) = delete;
	~DefinitionText()
	{
		if (spill_)
			std::fclose(spill_);
	}

	template<class Emit>
	void append(const Emit& emit)
	{
		if (failed_)
			return;
		starts_.push_back(spilled_ + buffer_.size());
		emit(buffer_);
		// WASI Preview 1 retains the optional text in memory.
#ifndef __wasi__
		if (buffer_.size() < kFlushBytes)
			return;
		if (!spill_)
			spill_ = open_spill();
		if (!spill_ || std::fseek(spill_, 0, SEEK_END) != 0 ||
			std::fwrite(buffer_.data(), 1, buffer_.size(), spill_) != buffer_.size() || std::fflush(spill_) != 0)
		{
			failed_ = true;
			return;
		}
		spilled_ += buffer_.size();
		buffer_.clear();
#endif
	}

	void reorder(const std::vector<uint32_t>& appends) { order_ = appends; }
	// A failed first spill still has a definition. Its caller must see the
	// failure through copy_to, even if it normally skips an empty section.
	bool empty() const { return starts_.empty(); }

	bool copy_to(std::FILE* file)
	{
		if (!file || failed_)
			return false;
		const uint64_t total = spilled_ + buffer_.size();
		if (order_.empty())
			return copy_range(file, 0, total);
		for (const std::size_t index : order_)
		{
			if (index >= starts_.size())
				return false;
			const uint64_t last = index + 1 < starts_.size() ? starts_[index + 1] : total;
			if (!copy_range(file, starts_[index], last))
				return false;
		}
		return true;
	}

private:
#ifndef __wasi__
	static std::FILE* open_spill()
	{
#if !__STDC_HOSTED__ && defined(__linux__) && defined(__x86_64__)
		// Exclusive 0700 directory and 0600 read/write capture. Remove
		// both names before writing any IR. No allocating operations
		// intervene between acquiring the directory and removing it.
		char directory[] = "/tmp/.cxc-lowir-XXXXXX";
		if (!::mkdtemp(directory))
			return nullptr;
		const char leaf[] = "/text";
		char path[sizeof directory - 1 + sizeof leaf];
		std::memcpy(path, directory, sizeof directory - 1);
		std::memcpy(path + sizeof directory - 1, leaf, sizeof leaf);
		int descriptor = cx::native::open_capture(path, sizeof path);
		// open_capture can fail after exclusive creation while moving a
		// descriptor out of the standard streams' reserved range.
		const int removed = cx::native::remove_capture_file(path, sizeof path);
		const int cleaned = cx::native::remove_capture_directory(directory, sizeof directory);
		if (descriptor < 0)
			return nullptr;
		if (removed == 0 && cleaned == 0)
		{
			if (std::FILE* file = ::fdopen(descriptor, "w+b"))
				return file;
		}
		cx::native::close_capture(descriptor);
		return nullptr;
#else
		return std::tmpfile();
#endif
	}
#endif

	bool copy_range(std::FILE* file, uint64_t first, uint64_t last)
	{
		if (first < spilled_)
		{
			const uint64_t end = last < spilled_ ? last : spilled_;
			const long position = static_cast<long>(first);
			if (position < 0 || static_cast<uint64_t>(position) != first || std::fseek(spill_, position, SEEK_SET) != 0)
				return false;
			char chunk[1 << 16];
			for (uint64_t left = end - first; left != 0;)
			{
				const std::size_t count = left < sizeof chunk ? static_cast<std::size_t>(left) : sizeof chunk;
				if (std::fread(chunk, 1, count, spill_) != count || std::fwrite(chunk, 1, count, file) != count)
					return false;
				left -= count;
			}
			first = end;
		}
		if (first >= last)
			return true;
		const std::size_t at = static_cast<std::size_t>(first - spilled_);
		const std::size_t count = static_cast<std::size_t>(last - first);
		return std::fwrite(buffer_.data() + at, 1, count, file) == count;
	}

	std::string buffer_;
	std::FILE* spill_ = nullptr;
	uint64_t spilled_ = 0;
	std::vector<uint64_t> starts_;
	std::vector<uint32_t> order_;
	bool failed_ = false;
};

} // namespace detail
} // namespace lowir
