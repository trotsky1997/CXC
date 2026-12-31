#include "preprocess/source/source_files.h"
#include "preprocess/source/tu_dependency_facts.h"
#include "support/phase_clock.h"

#if __STDC_HOSTED__
#include <sys/stat.h>
#else
#include <cx/filesystem_path_native.hpp>
#endif
#include "support/path_identity.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>

#include "preprocess/preprocess_error.h"

bool GetFileIdentity(const std::string& path, FileIdentity& identity)
{
	path_identity::Key key;
	if (!path_identity::read(path, key))
		return false;
	identity.device = key.first;
	identity.inode = key.second;
	return true;
}

uint32_t SourceFile::physical_line(uint32_t offset)
{
	if (line_starts_.empty())
	{
		const char* data = buffer_.data();
		const uint32_t size = buffer_.size();
		line_starts_.push_back(buffer_.begin_offset());
		for (uint32_t at = buffer_.begin_offset(); at < size;)
		{
			const void* found = std::memchr(data + at, '\n', size - at);
			if (found == nullptr)
				break;
			at = static_cast<uint32_t>(static_cast<const char*>(found) - data) + 1;
			line_starts_.push_back(at);
		}
	}
	// The number of line starts at or before the offset.
	return static_cast<uint32_t>(
		std::upper_bound(line_starts_.begin(), line_starts_.end(), offset) - line_starts_.begin());
}

uint32_t SourceFile::physical_column(uint32_t offset)
{
	const uint32_t line = physical_line(offset);
	const uint32_t start = line_starts_[line == 0 ? 0 : line - 1];
	return offset > start ? offset - start + 1 : 1;
}

SourceFiles::SourceFiles(SourceTranslation translation) : next_base_(0), translation_(translation), bytes_read_(0)
{}

SourceFiles::~SourceFiles() = default;

void SourceFiles::observe_input(const std::string& path,SourceFile* file)
{
    if(!dependency_facts_||!file)return;
    if(!file->has_identity()){dependency_facts_->complete=false;return;}
    const auto& id=file->identity();
    dependency_facts_->input(path,id.device,id.inode);
}

SourceFile* SourceFiles::open(const std::string& path)
{
	auto cached = by_path_.find(path);
	if (cached != by_path_.end()) {
        observe_input(path,cached->second);
        return cached->second;
    }
	SourceFile* file = find_or_read(path);
	by_path_.emplace(path, file);
    observe_input(path,file);
	return file;
}

SourceFile* SourceFiles::add_pinned_file(const std::string& path,const std::string& text,FileIdentity identity)
{
    auto cached=by_path_.find(path);
    if(cached!=by_path_.end()){observe_input(path,cached->second);return cached->second;}
    auto existing=by_identity_.find(identity);
    if(existing!=by_identity_.end()) {
        by_path_.emplace(path,existing->second);
        observe_input(path,existing->second);
        return existing->second;
    }
    auto* phases=dependency_facts_?dependency_facts_->phases:nullptr;
    cxc::support::ScopedPhase timing(phases?&phases->sdk_image:nullptr);
    if(dependency_facts_)dependency_facts_->content(identity.device,identity.inode,text);
    files_.emplace_back(new SourceFile(path,identity,true,SourceBuffer(text,translation_)));
    auto* file=files_.back().get();
    bytes_read_+=file->buffer().size();
    by_identity_.emplace(identity,file);
    by_path_.emplace(path,file);
    observe_input(path,file);
    return file;
}

bool SourceFiles::replace_primary(const std::string& path, const std::string& prefix)
{
    auto& root = inclusions_.front();
    SourceFile* first = root.file;
    if (!first->has_identity() || !dependency_facts_ || root.base ||
        root.file_literal || !root.earlier.empty() || root.line_delta ||
        first->buffer().physical_bytes().compare(0, prefix.size(), prefix) != 0)
        return false;
    if (first->path() == path) return true;
    if (cached_path(path) || path.substr(0, path.rfind('/')) !=
            first->path().substr(0, first->path().rfind('/'))) return false;
    const auto count = files_.size();
    auto* other = open(path);
    if (!other || files_.size() != count + 1 || other->buffer().size() > first->buffer().size() ||
        other->buffer().physical_bytes().compare(0, prefix.size(), prefix) != 0 ||
        !dependency_facts_->replace_primary_input(first->path(), path))
        return false;
    // A smaller source leaves a gap before inclusion 1. All subsequent
    // locations keep their bases. No token points into this gap.
    by_identity_.erase(first->identity());
    by_path_.erase(first->path());
    bytes_read_ -= first->buffer().size();
    root.file = other;
    root.presumed_name = path;
    return true;
}

SourceFile* SourceFiles::open_primary(const std::string& path)
{
	if (SourceFile* regular = open(path))
		return regular;
	// Explicit inputs can be character streams. Include resolution still
	// uses regular files with a stable identity.
#if __STDC_HOSTED__
	struct stat info;
	if (stat(path.c_str(), &info) != 0 || !S_ISCHR(info.st_mode))
#else
	cx_fs_info info{};
	if (cx_fs_status(path.c_str(), path.size(), true, &info) != 0 || info.type != CX_FS_CHARACTER)
#endif
		return nullptr;
	std::ifstream stream(path, std::ios::binary);
    if(dependency_facts_)dependency_facts_->complete=false;
	return stream ? add_text(path, std::string(std::istreambuf_iterator<char>(stream), {}), true) : nullptr;
}

SourceFile* SourceFiles::find_or_read(const std::string& path)
{
	FileIdentity identity;
	if (!GetFileIdentity(path, identity))
		return nullptr;
	auto found = by_identity_.find(identity);
	if (found != by_identity_.end())
		return found->second;
    auto* phases=dependency_facts_?dependency_facts_->phases:nullptr;
    cxc::support::ScopedPhase timing(phases?&phases->disk_image:nullptr);
	std::ifstream in(path, std::ios::binary);
	if (!in)
		return nullptr;
	files_.emplace_back(new SourceFile(path, identity, true, SourceBuffer::ReadFrom(in,translation_,dependency_facts_,identity.device,identity.inode)));
	bytes_read_ += files_.back()->buffer().size();
	by_identity_.emplace(identity, files_.back().get());
	return files_.back().get();
}

SourceFile* SourceFiles::add_text(std::string name, std::string text, bool written_input)
{
	files_.emplace_back(
		new SourceFile(std::move(name), FileIdentity{ 0, 0 }, false,
			SourceBuffer(std::move(text), translation_), written_input));
	bytes_read_ += files_.back()->buffer().size();
	return files_.back().get();
}

uint32_t SourceFiles::enter(SourceFile* file, std::string presumed_name, uint32_t parent, uint32_t included_at)
{
	// One location past the image names its end, and the next inclusion
	// starts after it.
	const uint64_t end = uint64_t(next_base_) + file->buffer().size() + 1;
	if (end > std::numeric_limits<uint32_t>::max())
		throw PreprocessError(0, "the translation unit exceeds the source location space");
	inclusions_.push_back(SourceInclusion{
		next_base_, parent, file, std::move(presumed_name), 0, nullptr, 0, included_at, {}, kNoLocation });
	next_base_ = static_cast<uint32_t>(end);
	return static_cast<uint32_t>(inclusions_.size() - 1);
}

SourceInclusion& SourceFiles::inclusion_at(uint32_t location)
{
	return const_cast<SourceInclusion&>(static_cast<const SourceFiles*>(this)->inclusion_at(location));
}

const SourceInclusion& SourceFiles::inclusion_at(uint32_t location) const
{
	// Inclusions are recorded in increasing base order.
	auto after = std::upper_bound(inclusions_.begin(), inclusions_.end(), location,
		[](uint32_t value, const SourceInclusion& inclusion) { return value < inclusion.base; });
	return *(after - 1);
}
