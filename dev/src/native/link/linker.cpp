#include "native/link/linker.h"

#include <algorithm>
#include <map>
#include "support/phase_clock.h"
#include <cstring>
#include <fstream>

#include "native/image/executable_file.h"
#include "native/link/runtime_library.h"
#include "../../../../sdk/runtime/include/cx/native_thread_control_abi.hpp"
#include "native/link/gpu_symbols.h"
#include "native/link/link_input_validation.h"
#include "aarch64/link.h"
#include "support/flat_map.h"

namespace native {

using object::Binding;
using object::ObjectFile;
using object::Relocation;
using object::Section;
using object::SectionKind;
using object::Symbol;

namespace {

const uint32_t kNone = 0xffffffffu;
const uint64_t kNoSlot = ~static_cast<uint64_t>(0);
// Bounds on inputs: section alignment (larger ones pad with real bytes)
// and the zero-filled storage (the user half of the address space).
const uint64_t kMaxAlign = 1ull << 24;
const uint64_t kMaxSegment = 1ull << 46;
// Bound actual file-backed buffers before reserve or alignment padding.
const uint64_t kMaxFileBytes=512ull<<20;
const uint64_t kMaxStaticTls=16ull<<20;

uint64_t align_up(uint64_t value, uint64_t align)
{
	return (value + align - 1) & ~(align - 1);
}

// A symbol name in some input's string table.
struct NameKey
{
	const char* text;
	uint32_t length;

	bool operator==(const NameKey& other) const
	{
		return length == other.length && std::memcmp(text, other.text, length) == 0;
	}
};

struct NameHash
{
	size_t operator()(const NameKey& key) const
	{
		uint64_t hash = 0xcbf29ce484222325ull;
		for (uint32_t k = 0; k < key.length; ++k)
			hash = (hash ^ static_cast<uint8_t>(key.text[k])) * 0x100000001b3ull;
		return static_cast<size_t>(hash);
	}
};

struct WordHash
{
	size_t operator()(uint64_t key) const { return static_cast<size_t>(key); }
};

NameKey key_of(const char* text)
{
	return NameKey{ text, static_cast<uint32_t>(std::strlen(text)) };
}

enum class State : uint8_t
{
	Undefined,
	Common,
	Weak,
	Strong,
    Imported, // offset is a shared function index
	Linker // defined by the linker: a startup array bound or the GOT
};

// What State::Linker symbols stand for (GlobalSymbol::offset).
enum LinkerSymbol : uint8_t
{
	kInitStart,
	kInitEnd,
	kFiniStart,
	kFiniEnd,
	kGotBase, kTlsTemplate, kTlsTemplateLimit, kTlsBlock, kTlsPointer, kTlsAlignment
};

struct GlobalSymbol
{
	NameKey name;
	State state;
	bool strong_reference;
	uint32_t object; // the definition (Weak, Strong)
	uint32_t symbol;
	uint32_t referenced_from; // the first input with a strong reference
	uint64_t common_size;
	uint64_t common_align;
	uint64_t offset; // Common: in zero-filled storage; Linker: a LinkerSymbol
	uint64_t address;
	uint64_t got; // GOT slot offset in the data, or kNoSlot
};

struct InitialDefinition
{
	uint32_t global;
	uint32_t object;
	uint32_t symbol;
	State state;
};

enum Segment : uint8_t
{
	kNoSegment,
	kText,
	kRodata,
	kData,
	kBss, kTls
};

struct Location
{
	uint8_t segment;
	uint64_t offset;
};

class Linker
{
public:
	Linker(std::vector<ObjectFile>& objects, LinkStats& stats, std::string& error, Target target, bool startup,
		bool default_libraries, ::native::link::RelocationDevice relocation_device,
        const ::native::link::SharedInputs* shared)
		: objects_(objects), stats_(stats), error_(error), target_(target), startup_(startup),
		  default_libraries_(default_libraries), relocation_device_(relocation_device),
          shared_inputs_(shared), shared_(stats.shared)
	{}

	bool link(const std::string& output);

private:
	bool fail(const std::string& message)
	{
		error_ = message;
		return false;
	}
	bool add_object(uint32_t index);
	bool initial_symbols_eligible(std::string& reason) const;
	bool select_initial_symbols();
	bool replay_initial_symbols();
	bool define(GlobalSymbol& global, State state, uint32_t object, uint32_t symbol);
	bool add_runtime();
	bool check_undefined();
	bool layout();
	bool place(uint32_t object, uint32_t section, std::vector<uint8_t>* buffer, uint8_t segment, uint8_t fill);
	bool assign_got();
    bool place_static_tls();
    bool tls_offset(uint32_t object,uint32_t symbol,int64_t& result);
	void assign_addresses();
	bool relocate();
    bool observe_obligation_site(uint32_t o,uint32_t s,const Relocation& r,
        const uint8_t* field,uint64_t place);
    bool validate_obligation_image(const std::string& output);
	bool relocate_device_section(uint32_t object, uint32_t section, std::vector<uint8_t>& segment,
		uint64_t base, uint64_t size, DeviceRelocationBatch& report, bool& applied);
	bool apply(uint32_t object, const Relocation& relocation, uint8_t* field, uint64_t place, uint64_t room);
	bool target_address(uint32_t object, uint32_t symbol, uint64_t& address);
	bool slides(uint32_t object, uint32_t symbol) const;
	uint64_t segment_address(uint8_t segment) const;
	std::vector<uint8_t>* segment_buffer(uint8_t segment);
	bool got_relocation(uint32_t type) const
	{
		if (target_model::is_aarch64(target_))
			return type == aarch64::GotPage || type == aarch64::GotLo12;
		return type == object::R_X86_64_GOTPCREL || type == object::R_X86_64_GOTPCRELX ||
			type == object::R_X86_64_REX_GOTPCRELX || (target_==Target::Linux && type==object::R_X86_64_GOTTPOFF);
	}
	const char* group_signature(const ObjectFile& file, const object::Group& group) const;

	std::vector<ObjectFile>& objects_;
	LinkStats& stats_;
	std::string& error_;
	Target target_;
	bool startup_;
	bool default_libraries_;
	::native::link::RelocationDevice relocation_device_;
    const ::native::link::SharedInputs* shared_inputs_;
    ::native::link::ElfSharedImage shared_;
    bool bind_shared();
	bool collect_initial_symbols_ = false;
	std::vector<InitialDefinition> initial_definitions_;
	FlatMap<NameKey, uint32_t, NameHash> names_;
	FlatMap<NameKey, uint32_t, NameHash> groups_;
	std::vector<GlobalSymbol> globals_;
	std::vector<std::vector<uint32_t>> global_of_;    // per input symbol: its global, or kNone
	std::vector<std::vector<uint8_t>> kept_;          // per input section: loaded (not discarded)
	std::vector<std::vector<Location>> location_;     // per input section: kNoSegment if not loaded
	FlatMap<uint64_t, uint64_t, WordHash> local_got_; // (input << 32 | symbol) -> GOT slot
	std::vector<uint8_t> text_;
	std::vector<uint8_t> rodata_;
	std::vector<uint8_t> data_;
	uint64_t bss_ = 0;
    bool has_tls_=false;
    uint64_t tls_template_offset_=0,tls_file_bytes_=0,tls_memory_bytes_=0,tls_align_=alignof(cx::native::thread_abi::Control);
    uint64_t tls_block_offset_=0,tls_pointer_offset_=0;

	uint64_t array_bounds_[4] = { 0, 0, 0, 0 };     // init start/end, fini start/end in constants
	uint64_t got_base_ = 0;                         // the GOT's offset in the data
	uint64_t segment_align_[5] = { 1, 1, 1, 1, 1 }; // per Segment: its sections' largest alignment
	ExecutableLayout layout_;
};

bool Linker::define(GlobalSymbol& global, State state, uint32_t object, uint32_t symbol)
{
	if (state == State::Strong && global.state == State::Strong)
		return fail("duplicate symbol: " + std::string(global.name.text, global.name.length) + " (defined in " +
			objects_[global.object].path + " and " + objects_[object].path + ")");
	// gABI: a common symbol takes precedence over weak definitions.
	if (state == State::Strong || global.state == State::Undefined)
	{
		global.state = state;
		global.object = object;
		global.symbol = symbol;
	}
	return true;
}

bool Linker::add_object(uint32_t index)
{
	ObjectFile& file = objects_[index];
	if (file.architecture != target_model::describe(target_).architecture)
		return fail(file.path + ": object architecture differs from link target");
    if(target_==Target::Linux && relocation_device_==::native::link::RelocationDevice::cpu) {
        ::native::link::LinkInputValidationStats checked;
        if(!::native::link::validate_x86_link_input(file,checked,error_)) return false;
        stats_.input_objects_checked+=checked.objects;
        stats_.input_sections_checked+=checked.sections;
        stats_.input_symbols_checked+=checked.symbols;
        stats_.input_relocations_checked+=checked.relocations;
        for(uint32_t i=1;i<file.symbols.size();++i) {
            const auto& symbol=file.symbols[i];
            if(symbol.section==object::kUndefinedSection ||
               !native_thread_state_reserved(file.symbol_name(i))) continue;
            if(file.path!="<runtime library>")
                return fail(file.path+": native runtime thread state is exclusively linker-owned: "+file.symbol_name(i));
            if(symbol.type==object::SymbolType::Tls) ++stats_.runtime_thread_state_symbols;
        }
    }
	if (target_model::is_aarch64(target_))
		for (const auto& symbol : file.symbols)
			if (symbol.type == object::SymbolType::Tls)
				return fail(file.path + ": AArch64 thread-local storage requires a hosted linker and runtime");
	location_[index].assign(file.sections.size(), Location{ kNoSegment, 0 });
	std::vector<uint8_t>& kept = kept_[index];
	kept.assign(file.sections.size(), 0);
	for (size_t s = 1; s < file.sections.size(); ++s)
		kept[s] = file.sections[s].kind != SectionKind::Null && file.sections[s].kind != SectionKind::Metadata &&
			file.sections[s].kind != SectionKind::MetadataStrings;
	for (const object::Group& group : file.groups)
	{
		const NameKey key = key_of(group_signature(file, group));
		if (groups_.find(key) == nullptr)
		{
			groups_.insert(key, index);
			continue;
		}
		// A discarded member's contents are never needed.
		++stats_.discarded_groups;
		for (const uint32_t member : group.sections)
		{
			kept[member] = 0;
			std::vector<uint8_t>().swap(file.sections[member].bytes);
			std::vector<Relocation>().swap(file.sections[member].relocations);
		}
	}
    for(uint32_t s=1;s<file.sections.size();++s) {
        const auto kind=file.sections[s].kind;
        if(!kept[s] || (kind!=SectionKind::TlsData && kind!=SectionKind::TlsBss)) continue;
        if(target_!=Target::Linux || relocation_device_!=::native::link::RelocationDevice::cpu)
            return fail(file.path+": static TLS requires Linux x86-64 CPU native linker");
        has_tls_=true;
    }
	std::vector<uint32_t>& global_of = global_of_[index];
	global_of.assign(file.symbols.size(), kNone);
	for (uint32_t s = 1; s < file.symbols.size(); ++s)
	{
		const Symbol& symbol = file.symbols[s];
		if (symbol.binding == Binding::Local)
			continue;
		const NameKey key = key_of(file.symbol_name(s));
		uint32_t* found = names_.find(key);
		if (found == nullptr)
		{
			GlobalSymbol global = GlobalSymbol();
			global.name = key;
			global.object = kNone;
			global.referenced_from = kNone;
			global.got = kNoSlot;
			globals_.push_back(global);
			names_.insert(key, static_cast<uint32_t>(globals_.size() - 1));
			found = names_.find(key);
		}
		const uint32_t g = *found;
		global_of[s] = g;
		GlobalSymbol& global = globals_[g];
		const bool regular = symbol.section != object::kUndefinedSection &&
			symbol.section != object::kAbsoluteSection && symbol.section != object::kCommonSection;
		if (collect_initial_symbols_)
		{
			if (symbol.section == object::kCommonSection || symbol.section == object::kAbsoluteSection ||
				(regular && kept[symbol.section]))
				initial_definitions_.push_back(InitialDefinition{g,index,s,symbol.section == object::kCommonSection
					? State::Common : symbol.binding == Binding::Weak ? State::Weak : State::Strong});
			continue;
		}
		if (symbol.section == object::kCommonSection)
		{
			if (global.state == State::Undefined || global.state == State::Common || global.state == State::Weak)
			{
				global.state = State::Common;
				if (symbol.size > global.common_size)
					global.common_size = symbol.size;
				if (symbol.value > global.common_align)
					global.common_align = symbol.value;
			}
			continue;
		}
		if (symbol.section == object::kAbsoluteSection || (regular && kept[symbol.section]))
		{
			if (!define(global, symbol.binding == Binding::Weak ? State::Weak : State::Strong, index, s))
				return false;
		}
	}
	// A global symbol a loaded section's relocation uses must be defined
	// (an unused undefined symbol, or one only discarded code uses, need
	// not be).
	for (uint32_t s = 1; s < file.sections.size(); ++s)
	{
		if (!kept[s])
			continue;
		for (const Relocation& relocation : file.sections[s].relocations)
		{
			if (relocation.symbol >= global_of.size() || global_of[relocation.symbol] == kNone ||
				file.symbols[relocation.symbol].binding != Binding::Global)
				continue;
			GlobalSymbol& global = globals_[global_of[relocation.symbol]];
			global.strong_reference = true;
			if (global.referenced_from == kNone)
				global.referenced_from = index;
		}
	}
	return true;
}

bool Linker::initial_symbols_eligible(std::string& reason) const
{
	if (target_ != Target::Linux && target_ != Target::AArch64Linux)
	{
		reason = "initial symbol batching is limited to ordinary Linux x86-64/AArch64 ELF objects";
		return false;
	}
	const auto architecture = target_model::describe(target_).architecture;
	for (const auto& file : objects_)
	{
		if (file.architecture != architecture)
		{
			reason = "object architecture uses the original CPU resolver and diagnostic";
			return false;
		}
		if (target_ == Target::AArch64Linux)
			for (const auto& symbol : file.symbols)
				if (symbol.type == object::SymbolType::Tls)
				{
					reason = "AArch64 TLS material retains the original CPU capability diagnostic";
					return false;
				}
		for (const auto& symbol : file.symbols)
			if (symbol.binding != Binding::Local && symbol.section == object::kCommonSection &&
				symbol.value != 0 && (symbol.value & (symbol.value-1)) != 0)
			{
				reason = "non-power-of-two common alignment retains original CPU semantics";
				return false;
			}
	}
	return true;
}

bool Linker::replay_initial_symbols()
{
	for (auto& global : globals_)
	{
		global.state = State::Undefined;
		global.object = kNone;
		global.symbol = 0;
		global.common_size = 0;
		global.common_align = 0;
	}
	for (const auto& definition : initial_definitions_)
	{
		auto& global = globals_[definition.global];
		const auto& symbol = objects_[definition.object].symbols[definition.symbol];
		if (definition.state == State::Common)
		{
			if (global.state == State::Undefined || global.state == State::Common || global.state == State::Weak)
			{
				global.state = State::Common;
				if (symbol.size > global.common_size) global.common_size = symbol.size;
				if (symbol.value > global.common_align) global.common_align = symbol.value;
			}
		}
		else if (!define(global,definition.state,definition.object,definition.symbol))
			return false;
	}
	return true;
}

bool Linker::select_initial_symbols()
{
	auto& batch = stats_.device_symbol_batch;
	batch.names = globals_.size();
	std::vector<::native::link::ResolvedSymbolCandidate> candidates;
	candidates.reserve(initial_definitions_.size()+globals_.size());
	for (const auto& definition : initial_definitions_)
	{
		const auto& symbol = objects_[definition.object].symbols[definition.symbol];
		::native::link::ResolvedSymbolCandidate candidate;
		candidate.name_id = definition.global;
		candidate.object_id = definition.object;
		candidate.symbol_id = definition.symbol;
		candidate.binding = definition.state == State::Common ? ::native::link::SymbolBinding::common :
			definition.state == State::Weak ? ::native::link::SymbolBinding::weak : ::native::link::SymbolBinding::strong;
		candidate.size = symbol.size;
		candidate.alignment = definition.state == State::Common && symbol.value != 0 ? symbol.value : 1;
		candidates.push_back(candidate);
	}
	// Undefined declarations alone are not strong references. Only retained
	// relocations contribute the strong_reference bit collected by add_object.
	for (uint32_t g = 0; g < globals_.size(); ++g)
	{
		::native::link::ResolvedSymbolCandidate reference;
		reference.name_id = g;
		reference.object_id = globals_[g].referenced_from;
		reference.symbol_id = 0;
		reference.binding = ::native::link::SymbolBinding::undefined;
		reference.weak_reference = !globals_[g].strong_reference;
		candidates.push_back(reference);
	}
	batch.candidates = candidates.size();
	stats_.device_symbol_candidates = candidates.size();
	if (candidates.empty())
	{
		batch.completed = true;
		batch.reason = "no initial named symbol work";
		return true;
	}
	batch.attempted = true;
	const auto result = ::native::link::resolve_native_symbols(candidates,relocation_device_);
	auto fallback = [&](const std::string& reason) -> bool {
		batch.reason = reason;
		if (relocation_device_ == ::native::link::RelocationDevice::gpu)
			return fail("GPU symbol stage: "+reason);
		batch.used = ::native::link::RelocationDevice::cpu;
		batch.fallback = true;
		++stats_.device_symbol_fallbacks;
		batch.completed = replay_initial_symbols();
		return batch.completed;
	};
	if (!result) return fallback(result.error);
	if (result.used != ::native::link::RelocationDevice::cpu && result.used != ::native::link::RelocationDevice::gpu)
		return fallback("symbol stage returned no execution device");
	if (relocation_device_ == ::native::link::RelocationDevice::gpu && result.used != ::native::link::RelocationDevice::gpu)
		return fallback("symbol stage did not use the requested GPU device");
	if (result.resolutions.size() != globals_.size() || result.candidates.size() != candidates.size())
		return fallback("symbol stage did not return the complete initial candidate groups");
	std::vector<uint8_t> covered(globals_.size(),0);
	const ::native::link::NativeSymbolResolution* conflict = nullptr;
	for (const auto& resolution : result.resolutions)
	{
		if (resolution.name_id >= globals_.size() || covered[resolution.name_id])
			return fallback("symbol stage returned an invalid group identity");
		covered[resolution.name_id] = 1;
		switch (resolution.state)
		{
		case ::native::link::SymbolState::strong:
		case ::native::link::SymbolState::weak:
		case ::native::link::SymbolState::common:
		case ::native::link::SymbolState::conflict:
		{
			if (resolution.selected >= result.candidates.size())
				return fallback("symbol stage returned an invalid selected definition");
			const auto& selected = result.candidates[resolution.selected];
			if (selected.name_id != resolution.name_id || selected.object_id >= objects_.size() ||
				selected.symbol_id >= objects_[selected.object_id].symbols.size() ||
				selected.binding == ::native::link::SymbolBinding::undefined)
				return fallback("symbol stage selected a definition outside its owning input");
			if (resolution.state == ::native::link::SymbolState::conflict)
			{
				if (resolution.conflicting >= result.candidates.size())
					return fallback("symbol stage returned an invalid conflicting definition");
				const auto& other = result.candidates[resolution.conflicting];
				if (other.name_id != resolution.name_id || other.object_id >= objects_.size() ||
					other.symbol_id >= objects_[other.object_id].symbols.size())
					return fallback("symbol stage conflict is outside its owning input");
				// Original add_object stops at the earliest second strong, even
				// when that name was first encountered after another group.
				if (conflict == nullptr || resolution.conflicting < conflict->conflicting) conflict = &resolution;
			}
			break;
		}
		case ::native::link::SymbolState::unresolved_weak:
		case ::native::link::SymbolState::unresolved_strong:
			break;
		default:
			return fallback("symbol stage returned an unsupported selection state");
		}
	}
	batch.used = result.used;
	batch.completed = true;
	batch.fallback = result.used == ::native::link::RelocationDevice::cpu;
	if (batch.fallback)
	{
		batch.reason = "automatic initial symbol dispatch selected CPU";
		++stats_.device_symbol_fallbacks;
		stats_.device_symbol_cpu += result.resolutions.size();
	}
	else stats_.device_symbol_gpu += result.resolutions.size();
	if (conflict)
	{
		const auto& first = result.candidates[conflict->selected];
		const auto& second = result.candidates[conflict->conflicting];
		const auto& name = globals_[conflict->name_id].name;
		return fail("duplicate symbol: "+std::string(name.text,name.length)+" (defined in "+
			objects_[first.object_id].path+" and "+objects_[second.object_id].path+")");
	}
	for (const auto& resolution : result.resolutions)
	{
		auto& global = globals_[resolution.name_id];
		// References and their first object retain the original relocation-based
		// provenance. Runtime and special linker definitions are resolved later.
		switch (resolution.state)
		{
		case ::native::link::SymbolState::strong:
		case ::native::link::SymbolState::weak:
		{
			const auto& selected = result.candidates[resolution.selected];
			global.state = resolution.state == ::native::link::SymbolState::strong ? State::Strong : State::Weak;
			global.object = selected.object_id; global.symbol = selected.symbol_id;
			break;
		}
		case ::native::link::SymbolState::common:
			global.state = State::Common;
			global.common_size = resolution.common_size;
			global.common_align = resolution.common_alignment;
			break;
		default:
			global.state = State::Undefined;
			break;
		}
	}
	return true;
}

const char* Linker::group_signature(const ObjectFile& file, const object::Group& group) const
{
	// A section symbol (no name) signs its section's group by the
	// section's name, as GNU as writes a signature equal to that name.
	const Symbol& symbol = file.symbols[group.signature];
	if (symbol.type == object::SymbolType::Section && symbol.name == 0 && symbol.section < file.sections.size())
		return file.string(file.sections[symbol.section].name);
	return file.symbol_name(group.signature);
}

bool Linker::add_runtime()
{
	// The runtime library defines what is still undefined, the process
	// entry first among them.
	const cxc::support::PhaseMark start = cxc::support::phase_now();
	std::vector<std::string> wanted;
	if (default_libraries_)
		for (const GlobalSymbol& global : globals_)
		{
			if (global.state != State::Undefined)
				continue;
			const std::string name(global.name.text, global.name.length);
			if (runtime_provides(name.c_str()))
				wanted.push_back(name);
		}
    if(has_tls_ || shared_.active()) {
        const auto entry=names_.find(key_of(kEntrySymbol));
        if(!startup_ || (entry && globals_[*entry].state!=State::Undefined))
            return fail(shared_.active() ? "shared ABI requires generated native process startup" :
                        "static TLS requires generated native process startup");
    }
	const uint32_t first = static_cast<uint32_t>(objects_.size());
	if (target_model::is_aarch64(target_))
	{
		const auto entry = names_.find(key_of(kEntrySymbol));
		if (startup_ && (entry == nullptr || globals_[*entry].state == State::Undefined))
			aarch64::add_startup(objects_, target_ == Target::AArch64MacOS);
	}
	else if ((startup_ || !wanted.empty()) && !build_runtime(wanted, objects_, error_, target_, startup_,has_tls_,&stats_.runtime,shared_.active()))
		return false;
    if(stats_.obligation.requested) {
        if(target_!=Target::Linux||!startup_||!default_libraries_||
           relocation_device_!=::native::link::RelocationDevice::cpu||
           stats_.runtime.mapped_allocation||
           stats_.obligation.provider.runtime==UINT32_MAX)
            return fail("runtime obligation must bind the selected stdio allocation provider");
    }
	stats_.runtime_members = wanted.size() + (startup_ ? 1 : 0);
	global_of_.resize(objects_.size());
	kept_.resize(objects_.size());
	location_.resize(objects_.size());
	for (uint32_t o = first; o < objects_.size(); ++o)
	{
		if (!add_object(o))
			return false;
	}
	// psABI: the link editor defines _GLOBAL_OFFSET_TABLE_.
	const char* const bounds[5] = { kInitArrayStart, kInitArrayEnd, kFiniArrayStart, kFiniArrayEnd,
		"_GLOBAL_OFFSET_TABLE_" };
	for (unsigned k = 0; k < 5; ++k)
	{
		uint32_t* found = names_.find(key_of(bounds[k]));
		if (found != nullptr && globals_[*found].state == State::Undefined)
		{
			globals_[*found].state = State::Linker;
			globals_[*found].offset = k;
		}
	}
    if(has_tls_ && !shared_.active()) {
        const char* const tls_bounds[]={kTlsTemplateStart,kTlsTemplateEnd,kTlsBlockStart,kTlsThreadPointer,kTlsTemplateAlignment};
        for(uint32_t i=0;i<5;++i) {
            const auto found=names_.find(key_of(tls_bounds[i]));
            if(i==4 && !found) continue; // alignment only requested by actual consumers
            if(!found || globals_[*found].state!=State::Undefined)
                return fail("static TLS startup boundary is not exclusively linker-defined");
            globals_[*found].state=State::Linker;
            globals_[*found].offset=kTlsTemplate+i;
        }
    }
	stats_.runtime_ms = cxc::support::milliseconds_since(start);
	return true;
}

// Static definitions, including selected archive members and the native
// runtime, win before we resolve direct calls and function addresses.
bool Linker::bind_shared()
{
    if (names_.find(key_of("cxcrt_clone")))
        return fail("shared ABI requires the system worker backend");
    for (auto& global : globals_) {
        if (global.state != State::Undefined || !global.strong_reference) continue;
        const std::string name(global.name.text,global.name.length);
        if (name=="main" || name==kEntrySymbol || name.compare(0,8,"__cppgm_")==0 ||
            name.compare(0,6,"cxcrt_")==0) continue;
        if (shared_.bind(name,global.offset)) global.state=State::Imported;
    }
    // A static replacement of even one function can pass pointers
    // between unrelated allocators. Require actual libc bindings.
    for (const auto& function : link::kSystemHeap) {
        const auto* g=names_.find(key_of(function.name));
        if (!g || (globals_[*g].state==State::Undefined && !globals_[*g].strong_reference)) continue;
        if (globals_[*g].state!=State::Imported ||
            stats_.shared.functions[globals_[*g].offset].version!=function.version ||
            stats_.shared.providers[stats_.shared.functions[globals_[*g].offset].provider].soname!="libc.so.6")
            return fail(std::string("shared ABI requires libc.so.6 allocation function ")+function.name);
    }
    for (const char* name : {"__libc_start_main","exit"}) {
        const auto* g=names_.find(key_of(name));
        if (!g || globals_[*g].state!=State::Imported ||
            stats_.shared.providers[stats_.shared.functions[globals_[*g].offset].provider].soname!="libc.so.6")
            return fail(std::string("shared ABI requires libc.so.6 startup function ")+name);
    }
    for (size_t o=0;o<objects_.size();++o)
        for (size_t i=0;i<global_of_[o].size();++i) {
            const auto index=global_of_[o][i];
            if (index==kNone || globals_[index].state!=State::Imported) continue;
            const auto type=objects_[o].symbols[i].type;
            if (type!=object::SymbolType::Function && type!=object::SymbolType::None)
                return fail("only shared function imports are supported");
        }
    return true;
}

bool Linker::check_undefined()
{
	std::string missing;
	unsigned count = 0;
	bool host_eh = false;
	for (const GlobalSymbol& global : globals_)
	{
		if (global.state != State::Undefined || !global.strong_reference)
			continue;
		const std::string name(global.name.text, global.name.length);
		host_eh = host_eh || name == "__gxx_personality_v0" || name == "_Unwind_Resume";
		if (++count > 8)
			continue;
		missing += missing.empty() ? "" : ", ";
		missing.append(global.name.text, global.name.length);
		if (global.referenced_from != kNone)
			missing += " (referenced from " + objects_[global.referenced_from].path + ")";
	}
	if (count == 0)
		return true;
	if (count > 8)
		missing += ", ...";
	// Host EH tables need the host C++ runtime, which link mode does not
	// provide: cppgm -c writes course objects for *.obj outputs.
	if (host_eh)
		missing += "; an object with host EH tables needs the host C++ toolchain's link (for link mode, compile "
				   "the source with cppgm -c to a *.obj course object)";
	return fail("undefined symbol" + std::string(count > 1 ? "s: " : ": ") + missing);
}

// The init (or fini) array position of a startup section: .preinit_array
// first, then .init_array.N / .fini_array.N by priority N (GNU ld's
// SORT_BY_INIT_PRIORITY), then the unprioritized sections.
uint32_t startup_order(const char* name)
{
	if (std::strcmp(name, ".preinit_array") == 0)
		return 0;
	const char* dot = std::strrchr(name, '.');
	if (dot == nullptr || dot == name || dot[1] == '\0')
		return 0x20000;
	uint32_t priority = 0;
	for (const char* c = dot + 1; *c != '\0'; ++c)
	{
		if (*c < '0' || *c > '9' || priority > 0xffff)
			return 0x20000;
		priority = priority * 10 + static_cast<uint32_t>(*c - '0');
	}
	return 1 + (priority > 0xffff ? 0xffff : priority);
}

bool Linker::place(uint32_t object, uint32_t section, std::vector<uint8_t>* buffer, uint8_t segment, uint8_t fill)
{
	Section& from = objects_[object].sections[section];
	if (from.align > kMaxAlign)
		return fail(objects_[object].path + ": section alignment beyond " + std::to_string(kMaxAlign));
	if (from.align > segment_align_[segment])
		segment_align_[segment] = from.align;
	uint64_t offset;
	if (buffer == nullptr)
	{
		bss_ = align_up(bss_, from.align);
		if (bss_>kMaxSegment || from.size > kMaxSegment - bss_)
			return fail(objects_[object].path + ": zero-filled storage beyond the address space");
		offset = bss_;
		bss_ += from.size;
	}
	else
	{
		offset = align_up(buffer->size(), from.align);
        if(offset>kMaxFileBytes || from.size>kMaxFileBytes-offset)
            return fail(objects_[object].path+": file-backed segment exceeds native link size limit");
		buffer->resize(offset, fill);
		buffer->insert(buffer->end(), from.bytes.begin(), from.bytes.end());
		// The relocations are applied to the segment's copy.
		std::vector<uint8_t>().swap(from.bytes);
	}
	location_[object][section] = Location{ segment, offset };
	++stats_.sections;
	return true;
}

bool Linker::layout()
{
	// The segment buffers are sized first, so placing never reallocates
	// them while the inputs are still held.
	uint64_t sizes[5] = { 0, 0, 0, 0, 0 };
	for (uint32_t o = 0; o < objects_.size(); ++o)
	{
		for (uint32_t s = 1; s < objects_[o].sections.size(); ++s)
		{
			const Section& section = objects_[o].sections[s];
			if (!kept_[o][s] || section.align > kMaxAlign)
				continue;
			const SectionKind kind = section.kind;
			const unsigned segment = kind == SectionKind::Text ? kText
				: kind == SectionKind::Data                    ? kData
				: kind == SectionKind::Rodata || kind == SectionKind::InitArray || kind == SectionKind::FiniArray
				? kRodata
				: 0;
			if (segment != 0) {
                const uint64_t aligned=align_up(sizes[segment],section.align);
                if(aligned>kMaxFileBytes || section.size>kMaxFileBytes-aligned)
                    return fail(objects_[o].path+": file-backed segment exceeds native link size limit");
                sizes[segment]=aligned+section.size;
            }
		}
	}
	text_.reserve(sizes[kText]);
	rodata_.reserve(sizes[kRodata] + 16);
	data_.reserve(sizes[kData]);
	// Discarded and unloaded sections keep kNoSegment.
	for (uint32_t o = 0; o < objects_.size(); ++o)
	{
		for (uint32_t s = 1; s < objects_[o].sections.size(); ++s)
		{
			if (!kept_[o][s])
				continue;
			bool placed = true;
			switch (objects_[o].sections[s].kind)
			{
			case SectionKind::Text:
				placed = place(o, s, &text_, kText, 0xcc);
				break;
			case SectionKind::Rodata:
				placed = place(o, s, &rodata_, kRodata, 0);
				break;
			case SectionKind::Data:
				placed = place(o, s, &data_, kData, 0);
				break;
			case SectionKind::Bss:
				placed = place(o, s, nullptr, kBss, 0);
				break;
			default:
				break;
			}
			if (!placed)
				return false;
		}
	}
	// The startup arrays follow the constants, each in priority, then
	// input order.
	std::vector<std::pair<uint64_t, uint64_t>> order;
	for (unsigned array = 0; array < 2; ++array)
	{
		const SectionKind kind = array == 0 ? SectionKind::InitArray : SectionKind::FiniArray;
		order.clear();
		for (uint32_t o = 0; o < objects_.size(); ++o)
		{
			for (uint32_t s = 1; s < objects_[o].sections.size(); ++s)
			{
				const Section& section = objects_[o].sections[s];
				if (section.kind == kind && kept_[o][s])
					order.push_back(
						std::make_pair(static_cast<uint64_t>(startup_order(objects_[o].string(section.name))),
							(static_cast<uint64_t>(o) << 32) | s));
			}
		}
		std::sort(order.begin(), order.end());
		rodata_.resize(align_up(rodata_.size(), 8), 0);
		array_bounds_[2 * array] = rodata_.size();
		for (const std::pair<uint64_t, uint64_t>& entry : order)
		{
			if (!place(static_cast<uint32_t>(entry.second >> 32), static_cast<uint32_t>(entry.second), &rodata_,
					kRodata, 0))
				return false;
		}
		array_bounds_[2 * array + 1] = rodata_.size();
	}
	for (GlobalSymbol& global : globals_)
	{
		if (global.state != State::Common)
			continue;
		const uint64_t align = global.common_align == 0 ? 1 : global.common_align;
		if (align > kMaxAlign || align_up(bss_,align)>kMaxSegment || global.common_size > kMaxSegment - align_up(bss_, align))
			return fail("common symbol " + std::string(global.name.text, global.name.length) + " is too large");
		if (align > segment_align_[kBss])
			segment_align_[kBss] = align;
		bss_ = align_up(bss_, align);
		global.offset = bss_;
		bss_ += global.common_size;
	}
    if(has_tls_ && !place_static_tls()) return false;
	return assign_got();
}

bool Linker::place_static_tls() {
    // Variant II: initialized sections, then zero-filled sections, and
    // alignment padding to the thread pointer. The ELF template is distinct
    // from the actual thread's storage initialized by native startup.
    std::vector<uint8_t> initial;
    uint64_t used=0;
    for(SectionKind kind:{SectionKind::TlsData,SectionKind::TlsBss}) {
        for(uint32_t o=0;o<objects_.size();++o)
            for(uint32_t s=1;s<objects_[o].sections.size();++s) {
                auto& sec=objects_[o].sections[s];
                if(!kept_[o][s] || sec.kind!=kind) continue;
                tls_align_=std::max(tls_align_,sec.align);
                const uint64_t offset=align_up(used,sec.align);
                if(offset>kMaxStaticTls || sec.size>kMaxStaticTls-offset)
                    return fail("static TLS block exceeds implementation size limit");
                used=offset+sec.size;
                location_[o][s]={kTls,offset};
                if(kind==SectionKind::TlsData) {
                    initial.resize(offset,0);
                    initial.insert(initial.end(),sec.bytes.begin(),sec.bytes.end());
                    std::vector<uint8_t>().swap(sec.bytes);
                }
                ++stats_.sections;
            }
        if(kind==SectionKind::TlsData) tls_file_bytes_=used;
    }
    tls_memory_bytes_=align_up(used,tls_align_);
    if(!tls_memory_bytes_ || tls_memory_bytes_>kMaxStaticTls)
        return fail("static TLS block exceeds implementation size limit");
    // Reserve the full template memory extent in the data load segment.
    tls_template_offset_=align_up(data_.size(),tls_align_);
    if(tls_template_offset_>kMaxFileBytes || tls_memory_bytes_>kMaxFileBytes-tls_template_offset_)
        return fail("static TLS template exceeds native link size limit");
    data_.resize(tls_template_offset_,0);
    data_.insert(data_.end(),initial.begin(),initial.end());
    data_.resize(tls_template_offset_+tls_memory_bytes_,0);
    segment_align_[kData]=std::max(segment_align_[kData],tls_align_);
    segment_align_[kBss]=std::max(segment_align_[kBss],tls_align_);
    if (shared_.active()) {
        // ld.so/pthread own FS and the TCB. Variant II offsets are still
        // relative to the end of the aligned PT_TLS memory image.
        stats_.runtime_tls_file_bytes=tls_file_bytes_;
        stats_.runtime_tls_memory_bytes=stats_.runtime_tls_block_bytes=tls_memory_bytes_;
        stats_.runtime_tls_alignment=tls_align_;
        stats_.runtime_tls_control_bytes=0;
        return true;
    }
    tls_block_offset_=align_up(bss_,tls_align_);
    constexpr uint64_t control=sizeof(cx::native::thread_abi::Control);
    if(tls_block_offset_>kMaxSegment || tls_memory_bytes_+control>kMaxSegment-tls_block_offset_)
        return fail("static TLS initial thread storage exceeds address limit");
    tls_pointer_offset_=tls_block_offset_+tls_memory_bytes_;
    bss_=tls_pointer_offset_+control;
    stats_.runtime_tls_file_bytes=tls_file_bytes_;
    stats_.runtime_tls_memory_bytes=tls_memory_bytes_;
    stats_.runtime_tls_block_bytes=tls_memory_bytes_+control;
    stats_.runtime_tls_alignment=tls_align_;
    stats_.runtime_tls_control_bytes=control;
    return true;
}

bool Linker::assign_got()
{
	// One slot per symbol a GOT-relative reference names.
	data_.resize(align_up(data_.size(), 8), 0);
	got_base_ = data_.size();
	for (uint32_t o = 0; o < objects_.size(); ++o)
	{
		const ObjectFile& file = objects_[o];
		for (uint32_t s = 1; s < file.sections.size(); ++s)
		{
			if (location_[o][s].segment == kNoSegment)
				continue;
			for (const Relocation& relocation : file.sections[s].relocations)
			{
				if (!got_relocation(relocation.type))
					continue;
				const uint32_t g = global_of_[o][relocation.symbol];
				data_.resize(align_up(data_.size(), 8), 0);
				if (g != kNone)
				{
					if (globals_[g].got == kNoSlot)
					{
						globals_[g].got = data_.size();
                        if(data_.size()>kMaxFileBytes-8) return fail("GOT exceeds native link size limit");
						data_.resize(data_.size() + 8, 0);
						++stats_.got_slots;
					}
					continue;
				}
				const uint64_t key = (static_cast<uint64_t>(o) << 32) | relocation.symbol;
				if (local_got_.find(key) == nullptr)
				{
					local_got_.insert(key, data_.size());
                    if(data_.size()>kMaxFileBytes-8) return fail("GOT exceeds native link size limit");
					data_.resize(data_.size() + 8, 0);
					++stats_.got_slots;
				}
			}
		}
	}
    return true;
}

uint64_t Linker::segment_address(uint8_t segment) const
{
	switch (segment)
	{
	case kText:
		return layout_.text_address;
	case kRodata:
		return layout_.rodata_address;
	case kData:
		return layout_.data_address;
	case kBss:
		return layout_.bss_address;
    case kTls:return layout_.data_address+tls_template_offset_;
	default:
		return 0;
	}
}

std::vector<uint8_t>* Linker::segment_buffer(uint8_t segment)
{
	return segment == kText ? &text_ : segment == kRodata ? &rodata_ : (segment == kData || segment==kTls) ? &data_ : nullptr;
}

bool Linker::tls_offset(uint32_t object,uint32_t symbol,int64_t& result) {
    const uint32_t g=global_of_[object][symbol];
    if(g!=kNone) {
        const auto& global=globals_[g];
        if(global.state!=State::Strong && global.state!=State::Weak)
            return fail("static TLS relocation has no defined thread-local target");
        object=global.object;symbol=global.symbol;
    }
    const auto& sym=objects_[object].symbols[symbol];
    if(sym.section>=objects_[object].sections.size() || location_[object][sym.section].segment!=kTls ||
       (sym.type!=object::SymbolType::Tls && sym.type!=object::SymbolType::Section))
        return fail("static TLS relocation does not name thread-local storage");
    const auto off=location_[object][sym.section].offset+sym.value;
    if(off>tls_memory_bytes_) return fail("static TLS relocation target exceeds thread block");
    result=static_cast<int64_t>(off)-static_cast<int64_t>(tls_memory_bytes_);
    return true;
}

bool Linker::target_address(uint32_t object, uint32_t symbol, uint64_t& address)
{
	// gABI: STN_UNDEF gives the value 0.
	if (symbol == 0)
	{
		address = 0;
		return true;
	}
	const uint32_t g = global_of_[object][symbol];
	if (g != kNone)
	{
        const auto& selected=globals_[g];
        if((selected.state==State::Strong || selected.state==State::Weak) &&
            selected.object<objects_.size()) {
            const auto& def=objects_[selected.object].symbols[selected.symbol];
            if(def.section<objects_[selected.object].sections.size() && location_[selected.object][def.section].segment==kTls)
                return fail("ordinary relocation cannot address thread-local storage");
        }
		address = selected.address;
		return true;
	}
	const Symbol& local = objects_[object].symbols[symbol];
	if (local.section == object::kAbsoluteSection)
	{
		address = local.value;
		return true;
	}
	if (local.section == object::kUndefinedSection || local.section == object::kCommonSection)
		return fail(objects_[object].path + ": relocation against an undefined local symbol");
	const Location& location = location_[object][local.section];
	if (location.segment == kNoSegment)
		return fail(objects_[object].path + ": relocation against a symbol in a discarded section");
    if(location.segment==kTls) return fail("ordinary relocation cannot address thread-local storage");
	address = segment_address(location.segment) + location.offset + local.value;
	return true;
}

void Linker::assign_addresses()
{
	layout_ = layout_executable(text_.size(), rodata_.size(), data_.size(), bss_, segment_align_[kText],
		segment_align_[kRodata], segment_align_[kData], segment_align_[kBss], target_,has_tls_,shared_.active());
    if(has_tls_) {
        layout_.tls_offset=layout_.data_offset+tls_template_offset_;
        layout_.tls_address=layout_.data_address+tls_template_offset_;
        layout_.tls_file_bytes=tls_file_bytes_;layout_.tls_memory_bytes=tls_memory_bytes_;layout_.tls_align=tls_align_;
    }
	for (GlobalSymbol& global : globals_)
	{
		switch (global.state)
		{
		case State::Common:
			global.address = layout_.bss_address + global.offset;
			break;
        case State::Imported:
            global.address=layout_.text_address+shared_.stub(global.offset);
            break;
		case State::Linker:
			if(global.offset==kGotBase) global.address=layout_.data_address+got_base_;
            else if(global.offset==kTlsTemplate) global.address=layout_.tls_address;
            else if(global.offset==kTlsTemplateLimit) global.address=layout_.tls_address+tls_file_bytes_;
            else if(global.offset==kTlsBlock) global.address=layout_.bss_address+tls_block_offset_;
            else if(global.offset==kTlsPointer) global.address=layout_.bss_address+tls_pointer_offset_;
            else if(global.offset==kTlsAlignment) global.address=tls_align_; // absolute value, never dereferenced
            else global.address=layout_.rodata_address+array_bounds_[global.offset];
			break;
		case State::Weak:
		case State::Strong:
		{
			const Symbol& symbol = objects_[global.object].symbols[global.symbol];
			if (symbol.section == object::kAbsoluteSection)
				global.address = symbol.value;
			else
			{
				const Location& location = location_[global.object][symbol.section];
				if(location.segment==kTls)
                    global.address=static_cast<uint64_t>(static_cast<int64_t>(location.offset+symbol.value)-static_cast<int64_t>(tls_memory_bytes_));
                else global.address = segment_address(location.segment) + location.offset + symbol.value;
			}
			break;
		}
		default:
			global.address = 0;
			break;
		}
		if (global.got != kNoSlot)
		{
			for (unsigned k = 0; k < 8; ++k)
				data_[global.got + k] = static_cast<uint8_t>(global.address >> (8 * k));
		}
	}
}

bool Linker::slides(uint32_t object, uint32_t symbol) const
{
	if (!symbol)
		return false;
	const auto g = global_of_[object][symbol];
	if (g != kNone)
	{
		const auto& global = globals_[g];
		if (global.state == State::Undefined)
			return false;
		if (global.state == State::Common || global.state == State::Linker || global.state == State::Imported)
			return true;
		return objects_[global.object].symbols[global.symbol].section != object::kAbsoluteSection;
	}
	return objects_[object].symbols[symbol].section != object::kAbsoluteSection;
}

bool Linker::apply(uint32_t object, const Relocation& relocation, uint8_t* field, uint64_t place, uint64_t room)
{
    if(target_==Target::Linux && relocation_device_==::native::link::RelocationDevice::cpu &&
       (relocation.type==object::R_X86_64_TPOFF32 || relocation.type==object::R_X86_64_GOTTPOFF)) {
        if(!has_tls_ || room<4) return fail("static TLS relocation outside valid storage");
        int64_t offset=0;
        if(!tls_offset(object,relocation.symbol,offset)) return false;
        uint64_t value=0;
        if(relocation.type==object::R_X86_64_TPOFF32) {
            const __int128 adjusted=static_cast<__int128>(offset)+relocation.addend;
            if(adjusted<INT32_MIN || adjusted>INT32_MAX) return fail("static TLS thread-pointer displacement out of range");
            value=static_cast<uint64_t>(adjusted);
        } else {
            const auto g=global_of_[object][relocation.symbol];
            uint64_t slot=kNoSlot;
            if(g!=kNone) slot=globals_[g].got;
            else if(const auto* found=local_got_.find((uint64_t(object)<<32)|relocation.symbol)) slot=*found;
            if(slot==kNoSlot || slot>data_.size() || data_.size()-slot<8)
                return fail("static TLS GOT slot is absent");
            const auto bits=static_cast<uint64_t>(offset);
            for(unsigned k=0;k<8;++k) data_[slot+k]=static_cast<uint8_t>(bits>>(8*k));
            unsigned width=0;
            if(!::native::link::compute_x86_relocation(relocation.type,layout_.data_address+slot,relocation.addend,place,0,width,value) || width!=4)
                return fail("static TLS GOT displacement out of range");
        }
        for(unsigned k=0;k<4;++k) field[k]=static_cast<uint8_t>(value>>(8*k));
        ++stats_.runtime_tls_relocations;
        return true;
    }
	uint64_t symbol = 0;
	if (relocation.type != object::R_X86_64_NONE && !target_address(object, relocation.symbol, symbol))
		return false;
	if (got_relocation(relocation.type))
	{
		const uint32_t g = global_of_[object][relocation.symbol];
		uint64_t slot;
		if (g != kNone)
			slot = globals_[g].got;
		else
		{
			slot = *local_got_.find((static_cast<uint64_t>(object) << 32) | relocation.symbol);
			for (unsigned k = 0; k < 8; ++k)
				data_[slot + k] = static_cast<uint8_t>(symbol >> (8 * k));
		}
		if (target_ == Target::AArch64MacOS && slides(object, relocation.symbol))
			layout_.rebases.push_back(layout_.data_address + slot);
		symbol = layout_.data_address + slot;
	}
	if (target_ == Target::AArch64MacOS && relocation.type == aarch64::Abs64 && slides(object, relocation.symbol))
	{
		if (place < layout_.rodata_address)
			return fail("Mach-O pointer rebase in executable text");
		layout_.rebases.push_back(place);
	}
	// The GOT-based forms (psABI 4.4.1): GOTOFF64 is S + A - GOT, GOTPC*
	// GOT + A - P.
	if (target_model::is_aarch64(target_))
		return aarch64::apply_relocation(relocation.type, field, room, symbol + relocation.addend, place, error_);
	const uint64_t got = layout_.data_address + got_base_;
    if(target_==Target::Linux && relocation_device_==::native::link::RelocationDevice::cpu) {
        unsigned width=0; uint64_t value=0;
        if(!::native::link::compute_x86_relocation(relocation.type,symbol,relocation.addend,place,got,width,value))
            return fail(objects_[object].path+": relocation value out of range or unsupported for "+std::string(objects_[object].symbol_name(relocation.symbol)));
        if(width>room) return fail(objects_[object].path+": relocation outside its section");
        for(unsigned k=0;k<width;++k) field[k]=static_cast<uint8_t>(value>>(8*k));
        return true;
    }

	if (relocation.type == object::R_X86_64_GOTOFF64)
		symbol -= got;
	else if (relocation.type == object::R_X86_64_GOTPC32 || relocation.type == object::R_X86_64_GOTPC64)
		symbol = got;
	const uint64_t value = symbol + static_cast<uint64_t>(relocation.addend);
	const int64_t relative = static_cast<int64_t>(value - place);
	unsigned bytes = 0;
	uint64_t stored = value;
	bool fits = true;
	switch (relocation.type)
	{
	case object::R_X86_64_NONE:
		return true;
	case object::R_X86_64_64:
		bytes = 8;
		break;
	case object::R_X86_64_GOTOFF64:
		bytes = 8;
		break;
	case object::R_X86_64_PC64:
	case object::R_X86_64_GOTPC64:
		bytes = 8;
		stored = static_cast<uint64_t>(relative);
		break;
	case object::R_X86_64_PC32:
	case object::R_X86_64_PLT32:
	case object::R_X86_64_GOTPC32:
	case object::R_X86_64_GOTPCREL:
	case object::R_X86_64_GOTPCRELX:
	case object::R_X86_64_REX_GOTPCRELX:
		bytes = 4;
		stored = static_cast<uint64_t>(relative);
		fits = relative >= INT32_MIN && relative <= INT32_MAX;
		break;
	case object::R_X86_64_32:
		bytes = 4;
		fits = value <= UINT32_MAX;
		break;
	case object::R_X86_64_32S:
		bytes = 4;
		fits = static_cast<int64_t>(value) >= INT32_MIN && static_cast<int64_t>(value) <= INT32_MAX;
		break;
	case object::R_X86_64_16:
		bytes = 2;
		fits = value <= UINT16_MAX || (static_cast<int64_t>(value) < 0 && static_cast<int64_t>(value) >= INT16_MIN);
		break;
	case object::R_X86_64_PC16:
		bytes = 2;
		stored = static_cast<uint64_t>(relative);
		fits = relative >= INT16_MIN && relative <= INT16_MAX;
		break;
	case object::R_X86_64_8:
		bytes = 1;
		fits = value <= UINT8_MAX || (static_cast<int64_t>(value) < 0 && static_cast<int64_t>(value) >= INT8_MIN);
		break;
	case object::R_X86_64_PC8:
		bytes = 1;
		stored = static_cast<uint64_t>(relative);
		fits = relative >= INT8_MIN && relative <= INT8_MAX;
		break;
	default:
		return fail(objects_[object].path + ": unsupported relocation type " + std::to_string(relocation.type));
	}
	if (bytes > room)
		return fail(objects_[object].path + ": relocation outside its section");
	if (!fits)
		return fail(objects_[object].path + ": relocation value out of range for " +
			std::string(objects_[object].symbol_name(relocation.symbol)));
	for (unsigned k = 0; k < bytes; ++k)
		field[k] = static_cast<uint8_t>(stored >> (8 * k));
	return true;
}

bool Linker::relocate_device_section(uint32_t object_index, uint32_t section_index,
	std::vector<uint8_t>& segment, uint64_t base, uint64_t size, DeviceRelocationBatch& report, bool& applied)
{
	applied = false;
	const auto& file = objects_[object_index];
	const auto& relocations = file.sections[section_index].relocations;
	const bool arm = target_ == Target::AArch64Linux;
	if (target_ != Target::Linux && !arm)
	{
		report.reason = "device relocation is limited to Linux x86-64/AArch64 numeric ELF sections";
		return true;
	}
	std::vector<std::pair<uint64_t, uint64_t>> ranges;
	ranges.reserve(relocations.size());
    std::map<std::uint64_t, const Relocation*> arm_positions;
    if (arm) for (const auto& relocation : relocations) arm_positions.emplace(relocation.offset, &relocation);
	for (const auto& relocation : relocations)
	{
		if (arm && (relocation.type == aarch64::AdrPrelPage21 || relocation.type == aarch64::AddLo12)) {
            const bool page = relocation.type == aarch64::AdrPrelPage21;
            if ((page && relocation.offset > UINT64_MAX - 4) || (!page && relocation.offset < 4)) { report.reason = "unpaired AArch64 address relocation"; return true; }
            const auto partner = arm_positions.find(page ? relocation.offset + 4 : relocation.offset - 4);
            if (partner == arm_positions.end() || partner->second->type != (page ? aarch64::AddLo12 : aarch64::AdrPrelPage21) ||
                partner->second->symbol != relocation.symbol || partner->second->addend != relocation.addend) {
                report.reason = "unpaired AArch64 address relocation remains on the original CPU path"; return true;
            }
        }
        const uint64_t width = arm ? (relocation.type == aarch64::Abs64 || relocation.type == aarch64::Prel64 ? 8 : (relocation.type == aarch64::Abs32 || relocation.type == aarch64::Prel32 || relocation.type == aarch64::LdPrelLo19 || relocation.type == aarch64::AdrPrelLo21 || relocation.type == aarch64::Call26 || relocation.type == aarch64::Jump26 || relocation.type == aarch64::AdrPrelPage21 || relocation.type == aarch64::AddLo12 || relocation.type == aarch64::CondBranch19 || relocation.type == aarch64::TestBranch14) ? 4 : 0) :
			relocation.type == object::R_X86_64_64 || relocation.type == object::R_X86_64_PC64 ? 8 :
			(relocation.type == object::R_X86_64_32 || relocation.type == object::R_X86_64_32S || relocation.type == object::R_X86_64_PC32 || relocation.type == object::R_X86_64_PLT32) ? 4 : 0;
		if (width == 0)
		{
			report.reason = "relocation type " + std::to_string(relocation.type) + " uses the existing CPU linker";
			return true;
		}
		if (relocation.offset >= size || width > size-relocation.offset)
		{
			report.reason = "relocation field outside its section retains the original CPU diagnostic";
			return true;
		}
		ranges.push_back(std::make_pair(relocation.offset, relocation.offset+width));
	}
	// The scalar CPU linker permits ordered overlapping writes. Device records
	// are independent, so retain that original ordering whenever ranges overlap.
	std::sort(ranges.begin(), ranges.end());
	for (size_t i = 1; i < ranges.size(); ++i)
		if (ranges[i].first < ranges[i-1].second)
		{
			report.reason = "overlapping relocation fields require ordered CPU application";
			return true;
		}
	std::vector<::native::link::ResolvedRelocation> resolved;
	resolved.reserve(relocations.size());
	for (const auto& relocation : relocations)
	{
		uint64_t symbol = 0;
		if (!target_address(object_index, relocation.symbol, symbol))
		{
			report.reason = error_;
			return false;
		}
		uint64_t value = 0;
		if (relocation.addend >= 0)
		{
			const uint64_t amount = static_cast<uint64_t>(relocation.addend);
			if (symbol > UINT64_MAX-amount)
			{
				report.reason = "S+A modular wrap remains on the original CPU path";
				return true;
			}
			value = symbol+amount;
		}
		else
		{
			const uint64_t amount = static_cast<uint64_t>(-(relocation.addend+1))+1;
			if (symbol < amount)
			{
				report.reason = "S+A modular wrap remains on the original CPU path";
				return true;
			}
			value = symbol-amount;
		}
		if (arm ? relocation.type != aarch64::Abs64 && relocation.type != aarch64::Abs32 && relocation.type != aarch64::AdrPrelPage21 && relocation.type != aarch64::AddLo12 : relocation.type != object::R_X86_64_64 && relocation.type != object::R_X86_64_32 && relocation.type != object::R_X86_64_32S)
		{
			if (relocation.offset > UINT64_MAX-base)
			{
				report.reason = "PC address arithmetic remains on the original CPU path";
				return true;
			}
			const uint64_t place = base+relocation.offset;
			const bool relative64 = arm ? relocation.type == aarch64::Prel64 : relocation.type == object::R_X86_64_PC64;
			if (!relative64 && ((value >= place && value-place > static_cast<uint64_t>(INT32_MAX)) ||
				(value < place && place-value > static_cast<uint64_t>(INT32_MAX)+1)))
			{
				report.reason = arm ? "PREL32 range handling retains the original CPU diagnostic" : "PC32 range handling retains the original CPU diagnostic";
				return true;
			}
		}
		resolved.push_back(::native::link::ResolvedRelocation{relocation.offset, symbol, relocation.addend, relocation.type});
	}
	const auto& location = location_[object_index][section_index];
	if (location.offset > segment.size() || size > segment.size()-location.offset)
		return fail(file.path + ": relocated section is outside its placed segment");
	std::vector<uint8_t> bytes(segment.begin()+location.offset, segment.begin()+location.offset+size);
	report.eligible = true;
	report.attempted = true;
	const auto result = ::native::link::apply_native_relocations(bytes, resolved, base, relocation_device_,
		arm ? ::native::link::RelocationArchitecture::aarch64 : ::native::link::RelocationArchitecture::x86_64);
	if (!result)
	{
		report.reason = result.error;
		if (relocation_device_ == ::native::link::RelocationDevice::gpu)
			return fail(file.path + ": GPU relocation stage: " + result.error);
		return true;
	}
	std::copy(bytes.begin(), bytes.end(), segment.begin()+location.offset);
	report.used = result.used;
	report.completed = true;
	report.fallback = result.used == ::native::link::RelocationDevice::cpu;
	if (report.fallback)
	{
		report.reason = "automatic numeric relocation dispatch selected CPU";
		++stats_.device_relocation_fallback_sections;
		stats_.device_relocation_cpu += relocations.size();
		stats_.device_relocation_pc64_cpu += report.pc_relative64;
	}
	else
	{
		stats_.device_relocation_gpu += relocations.size();
		stats_.device_relocation_pc64_gpu += report.pc_relative64;
	}
	stats_.relocations += relocations.size();
	applied = true;
	return true;
}

bool Linker::observe_obligation_site(uint32_t o,uint32_t s,const Relocation& r,
    const uint8_t* field,uint64_t place)
{
    auto& proof=stats_.obligation;
    const auto& m=proof.input.machine;
    const auto& binding=proof.provider;
    const auto& provider=objects_[binding.provider];
    const auto& alloc=provider.symbols[binding.allocate];
    const auto& release=provider.symbols[binding.release];
    const uint32_t callers[]={proof.input.caller,proof.input.caller,binding.provider,binding.provider};
    const uint32_t sections[]={m.range.section,m.range.section,alloc.section,release.section};
    const uint64_t offsets[]={m.range.offset+15,m.range.offset+35,alloc.value+10,release.value+5};
    const uint32_t imports[]={m.allocation_symbol,m.release_symbol,binding.runtime_allocate_import,binding.runtime_release_import};
    const char* const callee[]={"malloc","free","cxcrt_allocate","cxcrt_deallocate"};
    for(unsigned i=0;i<4;++i) {
        if(o!=callers[i]||s!=sections[i]||r.offset!=offsets[i])continue;
        auto& row=proof.sites[i];
        if(row.observed||r.symbol!=imports[i]||r.type!=object::R_X86_64_PLT32||r.addend!=-4||
            location_[o][s].segment!=kText||place<=layout_.text_address||
            place-layout_.text_address>text_.size()||text_.size()-(place-layout_.text_address)<4||
            text_[place-layout_.text_address-1]!=0xe8)
            return fail("runtime obligation relocation site differs");
        const uint32_t g=global_of_[o][r.symbol];
        if(g==kNone||g>=globals_.size())return fail("runtime obligation unresolved global");
        const auto& selected=globals_[g];
        if(selected.object>=objects_.size()||selected.symbol>=objects_[selected.object].symbols.size())
            return fail("runtime obligation selected definition absent");
        const auto& actual=objects_[selected.object];
        const auto& def=actual.symbols[selected.symbol];
        if(std::strcmp(actual.string(def.name),callee[i])!=0||
           def.type!=object::SymbolType::Function||def.visibility!=object::Visibility::Default||
           def.alternate_entry||!def.section||def.section>=actual.sections.size()||
           !def.size||location_[selected.object][def.section].segment!=kText||
           actual.sections[def.section].group!=object::kNoGroup||
           def.value>actual.sections[def.section].size||
           def.size>actual.sections[def.section].size-def.value)
            return fail("runtime obligation selected definition shape differs");
        if(i<2) {
            if(selected.state!=State::Strong||selected.object!=binding.provider||
               selected.symbol!=(i==0?binding.allocate:binding.release)||def.binding!=Binding::Global)
                return fail("runtime obligation selected provider interposition");
        } else {
            if(selected.state!=State::Strong||def.binding!=Binding::Global||
               selected.object!=binding.runtime||
               selected.symbol!=(i==2?binding.runtime_allocate:binding.runtime_release))
                return fail("runtime obligation selected stdio allocator interposition");
        }
        if(!::native::link::native_allocation_relative_call_target(field,4,place,selected.address))
            return fail("runtime obligation resolved call field differs");
        row.object=o;row.section=s;row.offset=r.offset;row.target_object=selected.object;
        row.target_symbol=selected.symbol;row.place=place;row.target=selected.address;
        for(unsigned j=0;j<4;++j)row.field[j]=field[j];
        row.observed=true;
        return true;
    }
    return true;
}
bool Linker::validate_obligation_image(const std::string& output)
{
    auto& proof=stats_.obligation;
    if(!stats_.validated_inputs||!stats_.validated_image||stats_.runtime.mapped_allocation)
        return fail("runtime obligation image lacks native link proof");
    std::ifstream image(output,std::ios::binary);
    if(!image)return fail("runtime obligation image unavailable");
    for(auto& row:proof.sites) {
        if(!row.observed||row.place<=layout_.text_address||
           row.place-layout_.text_address>text_.size()||
           text_.size()-(row.place-layout_.text_address)<4||
           row.place-layout_.text_address>UINT64_MAX-layout_.text_offset)
            return fail("runtime obligation site was not physically resolved");
        const uint64_t offset=row.place-layout_.text_address;
        row.image_offset=layout_.text_offset+offset;
        if(!row.image_offset||row.image_offset>stats_.executable_bytes||
           stats_.executable_bytes-row.image_offset<4||
           text_[offset-1]!=0xe8)
            return fail("runtime obligation image field outside text");
        uint8_t bytes[5]{};
        image.seekg(static_cast<std::streamoff>(row.image_offset-1));
        if(!image.read(reinterpret_cast<char*>(bytes),5)||bytes[0]!=0xe8)
            return fail("runtime obligation image call not present");
        for(unsigned j=0;j<4;++j)
            if(bytes[j+1]!=row.field[j]||bytes[j+1]!=text_[offset+j])
                return fail("runtime obligation image field differs");
        if(!::native::link::native_allocation_relative_call_target(bytes+1,4,row.place,row.target))
            return fail("runtime obligation image target differs");
    }
    proof.closed=true;
    return true;
}
bool Linker::relocate()
{
	for (uint32_t o = 0; o < objects_.size(); ++o)
	{
		const ObjectFile& file = objects_[o];
		for (uint32_t s = 1; s < file.sections.size(); ++s)
		{
			const Location& location = location_[o][s];
			const std::vector<Relocation>& relocations = file.sections[s].relocations;
			if (location.segment == kNoSegment || relocations.empty())
				continue;
			std::vector<uint8_t>* buffer = segment_buffer(location.segment);
			if (buffer == nullptr)
				return fail(file.path + ": relocations in zero-filled storage");
			const uint64_t base = segment_address(location.segment) + location.offset;
			const uint64_t size = file.sections[s].size;
			DeviceRelocationBatch* report = nullptr;
			if (relocation_device_ != ::native::link::RelocationDevice::cpu)
			{
				stats_.device_batches.push_back(DeviceRelocationBatch());
				report = &stats_.device_batches.back();
				report->object = file.path;
				report->section = file.string(file.sections[s].name);
				report->architecture = target_model::is_aarch64(target_) ? "aarch64" :
					target_model::describe(target_).architecture == target_model::Architecture::X86_64 ? "x86_64" : "other";
				report->relocations = relocations.size();
				report->pc_relative64 = std::count_if(relocations.begin(),relocations.end(),[&](const Relocation& entry) {
					return target_model::is_aarch64(target_) ? entry.type == aarch64::Prel64 : entry.type == object::R_X86_64_PC64;
				});
				report->requested = relocation_device_;
				bool applied = false;
				if (!relocate_device_section(o, s, *buffer, base, size, *report, applied))
					return false;
				if (applied)
					continue;
				report->fallback = true;
				++stats_.device_relocation_fallback_sections;
			}
			for (const Relocation& relocation : relocations)
			{
                if(target_==Target::Linux && relocation_device_==::native::link::RelocationDevice::cpu && relocation.type==object::R_X86_64_NONE) {++stats_.relocations;continue;}
				if (relocation.offset >= size)
					return fail(file.path + ": relocation outside its section");
				if (!apply(o, relocation, buffer->data() + (location.segment==kTls?tls_template_offset_:0) + location.offset + relocation.offset,
						base + relocation.offset, size - relocation.offset))
					return false;
                if(stats_.obligation.requested &&
                   !observe_obligation_site(o,s,relocation,buffer->data()+(location.segment==kTls?tls_template_offset_:0)+location.offset+relocation.offset,
                        base+relocation.offset))return false;
				++stats_.relocations;
			}
			if (report)
				report->completed = true;
		}
	}
	return true;
}

bool Linker::link(const std::string& output)
{
    stats_.shared={};
    if (shared_inputs_) {
        if (target_!=Target::Linux || !startup_ || !default_libraries_ || stats_.obligation.requested ||
            relocation_device_!=::native::link::RelocationDevice::cpu)
            return fail("shared ABI requires a regular Linux x86-64 CPU link with the native runtime");
        if (!shared_.read(*shared_inputs_,error_)) return false;
    }
	const cxc::support::PhaseMark start = cxc::support::phase_now();
	stats_.device_symbol_cpu = stats_.device_symbol_gpu = stats_.device_symbol_candidates = stats_.device_symbol_fallbacks = 0;
	stats_.device_symbol_batch = DeviceSymbolBatch();
	if (relocation_device_ != ::native::link::RelocationDevice::cpu)
	{
		auto& batch = stats_.device_symbol_batch;
		const auto architecture = target_model::describe(target_).architecture;
		batch.architecture = architecture == target_model::Architecture::AArch64 ? "aarch64" :
			architecture == target_model::Architecture::X86_64 ? "x86_64" : "other";
		batch.requested = relocation_device_;
		batch.objects = objects_.size();
		collect_initial_symbols_ = initial_symbols_eligible(batch.reason);
		batch.eligible = collect_initial_symbols_;
		if (!collect_initial_symbols_)
		{
			batch.fallback = true;
			++stats_.device_symbol_fallbacks;
		}
	}
	objects_.reserve(objects_.size() + 2);
	global_of_.resize(objects_.size());
	kept_.resize(objects_.size());
	location_.resize(objects_.size());
	for (uint32_t o = 0; o < objects_.size(); ++o)
	{
		if (!add_object(o))
			return false;
	}
	collect_initial_symbols_ = false;
	if (stats_.device_symbol_batch.eligible)
	{
		if (!select_initial_symbols()) return false;
	}
	else if (relocation_device_ != ::native::link::RelocationDevice::cpu)
	{
		stats_.device_symbol_batch.names = globals_.size();
		stats_.device_symbol_batch.completed = true;
	}
	if (!add_runtime() || (shared_.active() && !bind_shared()) || !check_undefined())
		return false;
	if (!layout())
		return false;
    if (shared_.active() && !shared_.place(text_,data_,kMaxFileBytes,error_)) return false;
	assign_addresses();
    if (shared_.active() && !shared_.resolve(layout_,text_,data_,error_)) return false;
	if (!relocate())
		return false;
	uint32_t* entry = names_.find(key_of(kEntrySymbol));
	if (!entry && target_ == Target::AArch64MacOS && !startup_)
		entry = names_.find(key_of("main"));
	if (entry == nullptr || globals_[*entry].state == State::Undefined)
		return fail("no process entry");
    const bool checked=target_==Target::Linux && relocation_device_==::native::link::RelocationDevice::cpu;
    if(checked) {
        const auto& g=globals_[*entry];
        if((g.state!=State::Strong && g.state!=State::Weak) ||
           g.object>=objects_.size() || g.symbol>=objects_[g.object].symbols.size())
            return fail("process entry is not a text definition");
        const auto& sym=objects_[g.object].symbols[g.symbol];
        if(sym.section>=objects_[g.object].sections.size() ||
           location_[g.object][sym.section].segment!=kText ||
           sym.value>=objects_[g.object].sections[sym.section].size ||
           g.address<layout_.text_address || g.address-layout_.text_address>=text_.size())
            return fail("process entry is not a text definition");
        stats_.validated_inputs=stats_.input_objects_checked==objects_.size();
        if(!stats_.validated_inputs) return fail("native linker input proof incomplete");
        stats_.entry_address=g.address;
        if(has_tls_ && (!stats_.runtime.tls_startup || objects_[g.object].path!="<runtime library>"))
            return fail("static TLS native startup was not selected");
    }
	stats_.objects = objects_.size();
	stats_.symbols = globals_.size();
	stats_.text_bytes = text_.size();
	stats_.rodata_bytes = rodata_.size();
	stats_.data_bytes = data_.size();
	stats_.bss_bytes = bss_;
	const bool written = write_executable_file(
		output, layout_, text_, rodata_, data_, bss_, globals_[*entry].address, error_);
    bool valid=written;
    if(written && checked) {
        valid=::native::link::validate_x86_link_image(output,layout_,stats_.entry_address,
            text_.size(),rodata_.size(),data_.size(),bss_,stats_.executable_bytes,error_);
        if (valid && shared_.active()) valid=shared_.verify(output,layout_,text_,data_,error_);
        stats_.validated_image=valid;
        if(valid && stats_.obligation.requested)valid=validate_obligation_image(output);
    }
	stats_.link_ms = cxc::support::milliseconds_since(start);
	return valid;
}

} // namespace

bool link_executable(std::vector<object::ObjectFile>& objects, const std::string& output, std::string& error,
	LinkStats* stats, Target target, bool startup, bool default_libraries, ::native::link::RelocationDevice relocation_device,
    const ::native::link::SharedInputs* shared)
{
	if (target_model::is_wasm(target))
	{
		error = "native executable linking requires a native target";
		return false;
	}
	LinkStats local;
	Linker linker(objects, stats != nullptr ? *stats : local, error, target, startup, default_libraries, relocation_device, shared);
	return linker.link(output);
}

} // namespace native

