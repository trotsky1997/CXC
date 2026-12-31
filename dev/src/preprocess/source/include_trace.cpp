// SPDX-License-Identifier: Apache-2.0
#include "preprocess/source/tu_dependency_facts.h"
#include "preprocess/preprocessor.h"

#include <sstream>

namespace {

// Leave space for the envelope, including two escaped 4096-byte paths.
constexpr size_t kEventBytes = 32 * 1024 * 1024 - 32768;
constexpr uint32_t kEvents = 131072;

const char* boolean(bool value)
{
	return value ? "true" : "false";
}

} // namespace

bool NativeIncludeTrace::text(const std::string& value)
{
	if (!failure_ && !NativeTuDependencyFacts::valid_text(value))
		failure_ = "invalid-text";
	return !failure_;
}

void NativeIncludeTrace::append(const std::string& event)
{
	if (failure_)
		return;
	if (count_ >= kEvents || event.size() + (count_ ? 1 : 0) > kEventBytes - events_.size())
	{
		failure_ = "event-budget";
		truncated_ = true;
		return;
	}
	if (count_)
		events_.push_back(',');
	events_ += event;
	++count_;
}

void NativeIncludeTrace::prefix(std::ostream& out, const Preprocessor& pp, const char* event) const
{
	const auto& state = pp.source_.trace;
	out << "{\"event\":\"" << event << "\",\"tu\":" << state.unit << ",\"frame\":" << pp.source_.current().inclusion
		<< ",\"sourceTokens\":" << state.tokens << ",\"sourceTokenBytes\":" << state.token_bytes
		<< ",\"expandedTokens\":" << state.expanded << ",\"expandedBytes\":" << state.expanded_bytes
		<< ",\"images\":" << state.images << ",\"bufferBytes\":" << state.buffer_bytes
		<< ",\"probes\":" << pp.dependency_facts_->probe_attempts;
}

void NativeIncludeTrace::image(std::ostream& out, const Preprocessor& pp, const SourceFile& file)
{
	if (!text(file.path()))
		return;
	out << ",\"firstPath\":";
	NativeTuDependencyFacts::quote(out, file.path());
	out << ",\"imageBytes\":" << file.buffer().size();
	if (!file.has_identity())
	{
		out << ",\"device\":null,\"inode\":null,\"rawBytes\":null,\"sha256\":null";
		return;
	}
	const auto& id = file.identity();
	out << ",\"device\":" << id.device << ",\"inode\":" << id.inode;
	const auto& contents = pp.dependency_facts_->contents_;
	auto found = contents.find(NativeTuDependencyFacts::Identity{ id.device, id.inode });
	if (found == contents.end())
		out << ",\"rawBytes\":null,\"sha256\":null";
	else
		out << ",\"rawBytes\":" << found->second.bytes << ",\"sha256\":\"" << found->second.sha256 << '"';
}

void NativeIncludeTrace::frame(Preprocessor& pp, const char* event)
{
	if (failure_)
		return;
	const auto& current = pp.source_.current();
	auto& state = pp.source_.trace;
	const bool allocated = state.images != pp.files_.file_count();
	if (allocated)
	{
		++state.images;
		state.buffer_bytes += current.file->buffer().size();
	}
	std::ostringstream out;
	prefix(out, pp, event);
	if (allocated)
	{
		const auto& path = pp.source_.current_inclusion().entry_name();
		if (!text(path))
			return;
		out << ",\"path\":";
		NativeTuDependencyFacts::quote(out, path);
		image(out, pp, *current.file);
	}
	if (std::string_view(event) == "leave")
		out << ",\"closedGuard\":" << boolean(current.guard_state == GuardState::Closed);
	out << '}';
	append(out.str());
}

void NativeIncludeTrace::request(const Preprocessor& pp, uint32_t location, const char* op, const std::string& name,
	bool angle, bool next, int expanded)
{
	if (!text(name))
		return;
	const auto& frame = pp.source_.current();
	const auto& owner = pp.files_.inclusion(frame.inclusion);
	if (!text(owner.entry_name()))
		return;
	std::ostringstream out;
	prefix(out, pp, "request");
	out << ",\"owner\":";
	NativeTuDependencyFacts::quote(out, owner.entry_name());
	if (location >= owner.base && location - owner.base < frame.file->buffer().size())
	{
		const uint32_t offset = location - owner.base;
		out << ",\"line\":" << frame.file->physical_line(offset)
			<< ",\"column\":" << frame.file->physical_column(offset);
	}
	else
		out << ",\"line\":null,\"column\":null";
	out << ",\"op\":\"" << op << "\",\"name\":";
	NativeTuDependencyFacts::quote(out, name);
	out << ",\"angle\":" << boolean(angle) << ",\"next\":" << boolean(next)
		<< ",\"expanded\":" << (expanded < 0 ? "null" : boolean(expanded != 0))
		<< ",\"searchIndex\":" << frame.search_index << '}';
	append(out.str());
}

void NativeIncludeTrace::candidate(Preprocessor& pp, const std::string& path, const char* group, int32_t index,
	bool hit, bool path_cached, const SourceFile* file)
{
	if (!text(path))
		return;
	auto& state = pp.source_.trace;
	const bool resident = file && state.images == pp.files_.file_count();
	if (file && !resident)
	{
		++state.images;
		state.buffer_bytes += file->buffer().size();
	}
	if (index >= 0 && std::string_view(group) == "search")
		group = static_cast<size_t>(index) < pp.angle_paths_ ? "quote"
			: static_cast<size_t>(index) < pp.system_paths_  ? "include"
															 : "system";
	std::ostringstream out;
	prefix(out, pp, "candidate");
	out << ",\"path\":";
	NativeTuDependencyFacts::quote(out, path);
	out << ",\"index\":" << index << ",\"group\":\"" << group << "\",\"status\":\""
		<< (!hit              ? "failed"
				   : resident ? "cached"
				   : file     ? "opened"
							  : "available")
		<< "\",\"pathCached\":" << boolean(path_cached) << '}';
	append(out.str());
}

void NativeIncludeTrace::result(
	const Preprocessor& pp, const char* status, const std::string& path, const SourceFile* file, bool system)
{
	if (failure_)
		return;
	std::ostringstream out;
	prefix(out, pp, "result");
	out << ",\"status\":\"" << status << '"';
	if (file)
	{
		out << ",\"path\":";
		NativeTuDependencyFacts::quote(out, path);
		image(out, pp, *file);
		if (std::string_view(status) == "entered")
			out << ",\"system\":" << boolean(system);
	}
	out << '}';
	append(out.str());
}

void NativeIncludeTrace::resource(const Preprocessor& pp, const char* status, const std::string& path, uint64_t bytes,
	uint64_t offset, uint64_t selected)
{
	if (failure_)
		return;
	std::ostringstream out;
	prefix(out, pp, "result");
	out << ",\"status\":\"" << status << "\",\"path\":";
	NativeTuDependencyFacts::quote(out, path);
	out << ",\"rawBytes\":" << bytes << ",\"offset\":" << offset << ",\"selectedBytes\":" << selected;
	uint64_t device, inode;
	std::string digest;
	if (pp.dependency_facts_->observed_identity(path, device, inode, digest))
		out << ",\"device\":" << device << ",\"inode\":" << inode << ",\"sha256\":\"" << digest << '"';
	else
		out << ",\"device\":null,\"inode\":null,\"sha256\":null";
	out << '}';
	append(out.str());
}

bool NativeIncludeTrace::write(std::ostream& out, const NativeTuDependencyFacts& facts, bool accepted) const
{
	if (facts.include_trace != this || facts.strict)
		return false;
	const bool source = NativeTuDependencyFacts::valid_text(facts.source);
	const bool object = facts.object.empty() || NativeTuDependencyFacts::valid_text(facts.object);
	const char* error = failure_;
	if (!source || !object)
		error = "invalid-path";
	if (!error && !accepted)
		error = "rejected";
	if (!error && (units_ == 0 || ended_ != units_))
		error = "incomplete-cursors";
	if (!error && !facts.complete)
		error = "incomplete-inputs";
	out << "{\"schema\":\"cxc.native-include-trace.v1\",\"scope\":\"ordinary-preprocessor\","
		   "\"reusable\":false,\"accepted\":"
		<< boolean(accepted) << ",\"complete\":" << boolean(!error) << ",\"truncated\":" << boolean(truncated_)
		<< ",\"reason\":\"" << (error ? error : "observed") << "\",\"source\":";
	if (source)
		NativeTuDependencyFacts::quote(out, facts.source);
	else
		out << "null";
	out << ",\"object\":";
	if (object && !facts.object.empty())
		NativeTuDependencyFacts::quote(out, facts.object);
	else
		out << "null";
	out << ",\"cxxEdition\":" << facts.edition << ",\"unitCount\":" << units_ << ",\"eventCount\":" << count_
		<< ",\"events\":[" << events_ << "]}";
	return bool(out);
}
