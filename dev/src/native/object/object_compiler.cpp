#include "native/object/native_strict_abi.h"
#include "native/object/native_strict_parser_forward.h"
#include "gpu_compile/native_strict_parser_lowir.hpp"
#include "native/object/native_program_caller_abi.hpp"
#include "native/object/native_program_candidate_machine.hpp"
#include "native/object/native_program_entry_abi.hpp"
#include "native/object/host_builtins.h"
#include "native/object/object_compiler.h"
#include "native/object/gpu_leaf.h"
#include "opt/optimizer.h"

#include "lowir/assembly.h"
#include "lowir/startup_sections.h"

#include <algorithm>
#include "support/phase_clock.h"
#include <cstring>

#include "native/backend_error.h"
#include "native/asm/module.h"
#include "native/image/global_data.h"
#include "native/image/image.h"
#include "native/object/function_census.h"
#include "native/object/dwarf_lines.h"
#include "native/object/host_unwind.h"
#include "native/runtime/runtime.h"
#include "native/target.h"
#include "support/flat_map.h"
#include "support/internal_error.h"

namespace native {

using object::Binding;
using object::ObjectFile;
using object::SectionKind;
using object::SymbolType;

namespace {

uint64_t align_up(uint64_t value, uint64_t align)
{
	return (value + align - 1) & ~(align - 1);
}

// Where an image symbol was placed: an object section (0: undefined).
struct Placement
{
	uint32_t section;
	uint64_t offset;
	uint64_t size;
};

// One encoded function's bytes in the image's code buffer and the object
// section they went to.
struct CodeRange
{
	uint32_t symbol;
	uint64_t start;
	uint64_t end;
	uint32_t section;
	uint64_t base;
	bool dropped; // an unreferenced unit-local function (prune_functions)
};

// A data relocation recorded before the object symbols exist.
struct PendingRelocation
{
	uint32_t section;
	uint64_t offset;
	uint32_t type;
	uint32_t target; // image symbol
	int64_t addend;
};

// Host EH: one function's tables until placement (runs of the pools),
// with its code range (an index in ranges_).
struct UnwindEntry
{
	uint32_t range;
	uint32_t code_bytes; // excludes trailing jump-table data in the function's range
	uint32_t cfi_first;
	uint32_t cfi_count;
	uint32_t lsda_first;
	uint32_t lsda_count; // 0: no LSDA
	uint32_t types_first;
	uint32_t types_count;
};

// Host EH: a pc-relative relocation of .eh_frame or .gcc_except_table
// recorded before the object symbols exist, against a DW.ref cell (an
// index in cells_) or a section's symbol.
struct UnwindRelocation
{
	uint32_t section;
	uint64_t offset;
	uint32_t cell; // kNoId: target_section's symbol
	uint32_t target_section;
	int64_t addend;
};

struct WordHash32
{
	size_t operator()(uint32_t key) const { return key; }
};

const uint32_t kNoCell = 0xffffffffu;

} // namespace

class ObjectCompiler
{
public:
	ObjectCompiler(lowir::Program& program, ObjectStats& stats, EhModel eh_model, int optimization_level,
		bool position_independent, Target target, bool red_zone, bool function_sections, X86CodeOptions code_options,
		cxc::gpu_compile::Device compile_device);

	// Selects and encodes one function definition.
	void function(lowir::SymbolId symbol);
	void check_i386_function(lowir::SymbolId symbol) const;
	void finish(ObjectFile& out);

private:
	// The program's jump thunk defining `symbol`, or null (the program's
	// list indexed as it grows: the lowering adds a thunk before its body).
	const lowir::JumpThunk* jump_thunk(lowir::SymbolId symbol);
	const lowir::JumpThunk* equivalent_entry(lowir::SymbolId symbol);
	void declare_symbols();
	bool emit_device_leaf(lowir::SymbolId symbol);
	void emit_remaining();
	bool local_function(uint32_t image_symbol) const;
	void prune_functions();
	void place_text();
	void place_inline_modules();
	void place_globals();
	void place_constants();
	void place_startup();
	void record_unwind(uint32_t range, bool encoded, const UnwindFacts* generated = nullptr);
	void place_unwind();
	uint32_t cell(uint32_t image_symbol);
	void add_unwind_relocations();
	uint32_t section_symbol(uint32_t section);
	void add_symbols();
	void add_assembly_symbols();
	void add_aliases();
	void add_relocations();
	void add_groups();
	void place_debug();
	uint32_t object_symbol(uint32_t image_symbol);
	// A function another object may define or interpose.
	bool nonlocal_function(uint32_t image_symbol);
	uint32_t shared_section(const char* name, SectionKind kind);
	uint32_t own_section(const char* name, lowir::SymbolId symbol, SectionKind kind, uint32_t& spelling);
	uint32_t separate_section(const char* name, SectionKind kind, uint32_t& spelling);
	uint32_t shared_relro_section();
	uint32_t shared_unlikely_section();
	uint32_t named_section(lowir::NameId name, SectionKind kind);
	lowir::NameId object_name(lowir::SymbolId symbol) const;
	bool comdat_definition(lowir::SymbolId symbol) const;
	uint32_t define_alias(lowir::NameId name, uint32_t target, uint32_t declaration = 0);
	// Image symbols' slots in the per-symbol tables: the program's, then
	// the image's own.
	uint32_t slot(uint32_t image_symbol) const
	{
		return image_symbol < Image::kLocalSymbols ? image_symbol
												   : program_symbols_ + (image_symbol - Image::kLocalSymbols);
	}

	lowir::Program& program_;
	ObjectFile* out_ = nullptr;
	ObjectStats& stats_;
	cxc::gpu_compile::Device compile_device_;
	uint64_t device_leaf_functions_ = 0;
	uint64_t device_leaf_instructions_ = 0;
	std::unique_ptr<DwarfLines> debug_;
	Image image_;
	RuntimeSymbols runtime_;
	Selector selector_;
	FunctionEmitter emitter_;
	Function mir_;
	bool assembly_text_;
	bool code16gcc_;
	std::vector<CodeString> assembly_strings_;
	struct InlineFunctionModule
	{
		InlineModuleLocation site;
		size_t function;
	};
	std::vector<InlineFunctionModule> inline_modules_;
	std::vector<uint8_t> emitted_;           // per program symbol
	std::vector<uint32_t> jump_thunk_index_; // per program symbol: 1 + its jump thunk, 0 none
	size_t jump_thunks_indexed_ = 0;
	bool share_entries_;
	bool entries_indexed_ = false;
	FlatMap<uint32_t, uint32_t, WordHash32> equivalent_targets_;
	lowir::JumpThunk shared_entry_;
	std::vector<lowir::EquivalentEntry> shared_aliases_;
	std::vector<uint8_t> pruned_; // per program symbol: a function prune_functions left out (empty when none)
	std::vector<std::pair<lowir::SymbolId, lowir::SymbolId>> code_labels_;
	std::vector<const char*> runtime_names_; // the first image-local symbols
	uint32_t program_symbols_ = 0;
	std::vector<Placement> placement_;
	std::vector<uint32_t> object_symbol_;
	std::vector<uint32_t> by_name_; // NameId -> non-local object symbol
	std::vector<CodeRange> ranges_;
	std::vector<NativeStrictTransferPlan> strict_transfers_;
	std::vector<PendingRelocation> pending_;
	std::vector<uint32_t> grouped_; // image symbols with their own COMDAT section
	// Host EH tables: per function, the pools, the DW.ref cells (target
	// image symbol, object symbol and section), their index, the
	// relocations awaiting symbols, each section's symbol and the extra
	// members of COMDAT groups (image symbol, section).
	EhModel eh_model_;
	bool position_independent_;
	bool kernel_model_;
	bool unwind_tables_;
	bool function_sections_; // -ffunction-sections (ELF): no function shares its section
	bool cold_sections_;     // O1+ (ELF): cold functions (cold=yes) go to .text.unlikely
	std::vector<UnwindEntry> unwind_;
	std::vector<uint8_t> cfi_pool_;
	std::vector<uint8_t> lsda_pool_;
	std::vector<LsdaTypeField> type_fields_;
	LsdaScratch lsda_scratch_;
	std::string spelling_; // scratch: an internal or DW.ref symbol's name
	struct Cell
	{
		uint32_t target;
		uint32_t symbol;
		uint32_t section;
		bool shared;
	};
	std::vector<Cell> cells_;
	FlatMap<uint32_t, uint32_t, WordHash32> cell_index_;
	std::vector<UnwindRelocation> unwind_relocations_;
	std::vector<uint32_t> section_symbols_;
	std::vector<std::pair<uint32_t, uint32_t>> group_members_;
	std::pair<lowir::NameId, lowir::NameId> host_builtins_[kHostBuiltinCount];
	uint32_t personality_ = 0;
	uint32_t text_ = 0;
	uint32_t rodata_ = 0;
	uint32_t data_ = 0;
	uint32_t bss_ = 0;
	uint32_t relro_ = 0;
	uint32_t unlikely_ = 0;
	uint32_t tdata_ = 0;
	uint32_t tbss_ = 0;
	uint32_t section_names_[11] = {}; // by SectionKind
	uint32_t relro_name_ = 0;
	uint32_t unlikely_name_ = 0;
	// Sections named by globals' section= metadata (name -> section, 0
	// none; sized on the first).
	std::vector<uint32_t> named_sections_;
};

ObjectCompiler::ObjectCompiler(lowir::Program& program, ObjectStats& stats, EhModel eh_model, int optimization_level,
	bool position_independent, Target target, bool red_zone, bool function_sections, X86CodeOptions code_options,
	cxc::gpu_compile::Device compile_device)
	: program_(program), stats_(stats), compile_device_(compile_device), selector_(program), emitter_(image_, runtime_, stats.emit),
	  assembly_text_(code_options.assembly_text), code16gcc_(code_options.code16gcc),
	  share_entries_(optimization_level >= 1), eh_model_(eh_model), position_independent_(position_independent),
	  kernel_model_(code_options.kernel_model),
	  unwind_tables_(code_options.unwind_tables && !target_model::is_i386(target)),
	  function_sections_(function_sections && target == Target::Linux),
	  cold_sections_(optimization_level >= 1 && target == Target::Linux)
{
	image_.target = target;
    if(stats_.parser_forward&&(stats_.parser_abi||stats_.parser_forward->bound||
       !stats_.parser_forward->lowir||!stats_.parser_forward->provider||
       !stats_.parser_forward->provider->observed()))
        throw BackendError("Strict forwarder needs one already verified same-process parser provider");
    if((stats_.parser_abi||stats_.parser_forward)&&(!stats_.strict_machine||optimization_level!=0||target!=Target::Linux||
        eh_model!=EhModel::Course||compile_device!=cxc::gpu_compile::Device::cpu||
        stats_.candidate_machine||stats_.arithmetic_abi||stats_.program_caller_abi.observed()||
        (stats_.parser_abi&&(stats_.parser_abi->bound||!stats_.parser_abi->contracts))||
        code_options.assembly_text||
        stats_.provisional_allocation_abi.function!=UINT32_MAX||
        stats_.provisional_allocation_abi.allocate!=UINT32_MAX||stats_.provisional_allocation_abi.release!=UINT32_MAX||
        stats_.expected_provider_abi_entries||stats_.abi_functions||stats_.abi_calls||
        stats_.abi_parameter_checks||stats_.abi_return_checks||stats_.abi_register_arguments||
        stats_.abi_stack_arguments||stats_.abi_stack_argument_bytes))
        throw BackendError("Strict parser needs isolated O0 Linux x64 Course CPU emission");
    if(stats_.parser_abi||stats_.parser_forward)for(const auto& provider:stats_.expected_provider_abi)
        if(provider.function!=UINT32_MAX)throw BackendError("Strict parser cannot share a provider profile");
    if(stats_.arithmetic_abi&&(!stats_.strict_machine||optimization_level!=0||target!=Target::Linux||
        eh_model!=EhModel::Course||compile_device!=cxc::gpu_compile::Device::cpu||
        stats_.candidate_machine||code_options.assembly_text))
        throw BackendError("Strict arithmetic needs ordinary O0 Linux x64 Course CPU emission");
	selector_.set_target(target);
    selector_.set_static_elf_tls(target==Target::Linux);
	if (target_model::is_i386(target))
		selector_.set_i386_abi(code_options.regparm, code_options.stack_alignment, code_options.code16gcc);
	selector_.set_eh_model(eh_model);
	selector_.set_position_independent(position_independent);
	selector_.set_optimization_level(optimization_level);
	emitter_.set_eh_model(eh_model);
	emitter_.set_red_zone(red_zone);
	emitter_.set_code_options(code_options);
	selector_.set_sse2(code_options.sse2 && !target_model::is_i386(target));
	selector_.set_jump_tables(code_options.jump_tables && !target_model::is_i386(target));
	selector_.set_kernel_model(code_options.kernel_model);
	for (unsigned k = 0; k < kHostBuiltinCount; ++k)
		host_builtins_[k] = std::make_pair(0u, 0u);
	declare_symbols();
	if (target_model::is_i386(target) && position_independent)
	{
		runtime_.i386_got = image_.add_symbol();
		runtime_names_.push_back("_GLOBAL_OFFSET_TABLE_");
	}
	if (code_options.indirect_branch == IndirectBranch::ExternalThunk)
	{
		const char* const thunks[] = { "__x86_indirect_thunk_rax", "__x86_indirect_thunk_rcx",
			"__x86_indirect_thunk_rdx", "__x86_indirect_thunk_rbx", "__x86_indirect_thunk_rsp",
			"__x86_indirect_thunk_rbp", "__x86_indirect_thunk_rsi", "__x86_indirect_thunk_rdi",
			"__x86_indirect_thunk_r8", "__x86_indirect_thunk_r9", "__x86_indirect_thunk_r10",
			"__x86_indirect_thunk_r11", "__x86_indirect_thunk_r12", "__x86_indirect_thunk_r13",
			"__x86_indirect_thunk_r14", "__x86_indirect_thunk_r15" };
		runtime_.indirect_thunk_base = image_.add_symbol();
		runtime_names_.push_back(thunks[0]);
		for (unsigned k = 1; k < kGprCount; ++k)
		{
			image_.add_symbol();
			runtime_names_.push_back(thunks[k]);
		}
	}
}

lowir::NameId ObjectCompiler::object_name(lowir::SymbolId symbol) const
{
	const lowir::Symbol& s = program_.symbols[symbol];
	const lowir::NameId name = s.metadata.object != 0 ? s.metadata.object : s.name;
	for (unsigned k = 0; s.metadata.object != 0 && k < kHostBuiltinCount; ++k)
		if (host_builtins_[k].first == name)
			return host_builtins_[k].second;
	return name;
}

bool ObjectCompiler::comdat_definition(lowir::SymbolId symbol) const
{
	// A vague-linkage definition, which every unit needing it emits: its
	// own section in a COMDAT group. A GNU weak one, which a strong
	// definition replaces, stays in the shared section.
	const lowir::Symbol& s = program_.symbols[symbol];
	return (s.kind == lowir::SymbolKind::FunctionDefinition || s.kind == lowir::SymbolKind::GlobalDefinition ||
			   lowir::find_assembly_function(program_, symbol)) &&
		s.metadata.binding == ir_model::SBM_WEAK && (s.metadata.flags & lowir::SF_REPLACEABLE) == 0;
}

uint32_t ObjectCompiler::shared_section(const char* name, SectionKind kind)
{
	uint32_t& index = kind == SectionKind::Text ? text_
		: kind == SectionKind::Rodata           ? rodata_
		: kind == SectionKind::Data             ? data_
		: kind == SectionKind::TlsData          ? tdata_
		: kind == SectionKind::TlsBss           ? tbss_
												: bss_;
	if (index == 0)
		index = out_->add_section(name, kind, 1);
	return index;
}

uint32_t ObjectCompiler::own_section(const char* name, lowir::SymbolId symbol, SectionKind kind, uint32_t& spelling)
{
	// COMDAT members share their section name (the group's signature
	// identifies them): one string however many groups.
	grouped_.push_back(symbol);
	return separate_section(name, kind, spelling);
}

// A section of one definition: the sections of a name share its string.
uint32_t ObjectCompiler::separate_section(const char* name, SectionKind kind, uint32_t& spelling)
{
	if (spelling == 0)
		spelling = out_->add_string(name, std::strlen(name));
	return out_->add_section(spelling, kind, 1);
}

uint32_t ObjectCompiler::shared_relro_section()
{
	if (relro_ == 0)
		relro_ = out_->add_section(".data.rel.ro", SectionKind::Data, 1);
	return relro_;
}

uint32_t ObjectCompiler::shared_unlikely_section()
{
	if (unlikely_ == 0)
		unlikely_ = out_->add_section(".text.unlikely", SectionKind::Text, 1);
	return unlikely_;
}

uint32_t ObjectCompiler::named_section(lowir::NameId name, SectionKind kind)
{
	uint32_t priority = 0;
	const char* spelling = program_.spelling(name);
	if (kind != SectionKind::Text && lowir::initializer_section(spelling, priority))
		kind = SectionKind::InitArray;
	else if (kind != SectionKind::Text && lowir::finalizer_section(spelling, priority))
		kind = SectionKind::FiniArray;
	// pa27 README 9: a global's section= name is its ELF section, shared
	// by every global naming it (writable if any of them is), PROGBITS
	// even for zero bytes, as GNU as makes an unknown-named section.
	if (named_sections_.size() <= name)
		named_sections_.resize(program_.names.size() > name ? program_.names.size() : name + 1, 0);
	uint32_t& index = named_sections_[name];
	if (index == 0)
		index = out_->add_section(program_.spelling(name), kind, 1);
	else if (kind != out_->sections[index].kind &&
		(kind == SectionKind::Text || out_->sections[index].kind == SectionKind::Text ||
			kind == SectionKind::Metadata || kind == SectionKind::MetadataStrings ||
			out_->sections[index].kind == SectionKind::Metadata ||
			out_->sections[index].kind == SectionKind::MetadataStrings))
		throw BackendError("incompatible properties for a named section");
	else if (kind == SectionKind::Data)
		out_->sections[index].kind = SectionKind::Data;
	return index;
}

void ObjectCompiler::declare_symbols()
{
    runtime_.eh_thread_local = image_.target == Target::Linux && eh_model_ == EhModel::Course;
	const char* const names[] = { kEhTopSymbol, kEhPayloadSymbol, kEhSelectorSymbol, kEhDispatchSymbol,
		kEhUncaughtSymbol, kEhCatchSymbol };
	uint32_t* const slots[] = { &runtime_.eh_top, &runtime_.eh_payload, &runtime_.eh_selector, &runtime_.eh_dispatch,
		&runtime_.eh_uncaught, &runtime_.eh_catch };
	for (unsigned k = 0; k < 6; ++k)
	{
		*slots[k] = image_.add_symbol();
		runtime_names_.push_back(names[k]);
	}
	for (unsigned k = 0; k < 4; ++k)
	{
		runtime_.wide_division[k] = image_.add_symbol();
		runtime_names_.push_back(kWideDivisionSymbols[k]);
	}
	for (unsigned k = 0; k < 12; ++k)
	{
		runtime_.float_conversion[k] = image_.add_symbol();
		runtime_names_.push_back(kFloatConversionSymbols[k]);
	}
	// The host EH runtime (host objects).
	runtime_.unwind_resume = image_.add_symbol();
	runtime_names_.push_back("_Unwind_Resume");
	personality_ = image_.add_symbol();
	runtime_names_.push_back("__gxx_personality_v0");
	if (image_.target == Target::MacOS && eh_model_ == EhModel::Host)
	{
		runtime_.tlv_lookup = image_.add_symbol();
		runtime_names_.push_back("__cppgm_tlv_address");
	}
}

const lowir::JumpThunk* ObjectCompiler::jump_thunk(lowir::SymbolId symbol)
{
	for (; jump_thunks_indexed_ < program_.jump_thunks.size(); ++jump_thunks_indexed_)
	{
		const lowir::SymbolId thunk = program_.jump_thunks[jump_thunks_indexed_].symbol;
		if (thunk >= jump_thunk_index_.size())
			jump_thunk_index_.resize(std::max<size_t>(thunk + 1, jump_thunk_index_.size() * 2), 0);
		jump_thunk_index_[thunk] = static_cast<uint32_t>(jump_thunks_indexed_ + 1);
	}
	return symbol < jump_thunk_index_.size() && jump_thunk_index_[symbol] != 0
		? &program_.jump_thunks[jump_thunk_index_[symbol] - 1]
		: share_entries_ ? equivalent_entry(symbol)
						 : nullptr;
}

const lowir::JumpThunk* ObjectCompiler::equivalent_entry(lowir::SymbolId symbol)
{
	// O1+ retains the unit through inlining, so entry proofs are complete
	// before selection. O0 streams definitions before these facts are final.
	if (!entries_indexed_)
	{
		for (const lowir::EquivalentEntry& entry : program_.equivalent_entries)
		{
			const lowir::Symbol& source = program_.symbols[entry.symbol];
			const lowir::Symbol& target = program_.symbols[entry.target];
			// Equal nonreplaceable bindings may share the proved implementation,
			// including vague-linkage entries and their COMDAT exports.
			if (source.kind == lowir::SymbolKind::FunctionDefinition &&
				target.kind == lowir::SymbolKind::FunctionDefinition &&
				source.metadata.binding == target.metadata.binding &&
				source.metadata.section == target.metadata.section &&
				(source.metadata.binding == ir_model::SBM_STRONG || source.metadata.binding == ir_model::SBM_WEAK) &&
				((source.metadata.flags | target.metadata.flags) & lowir::SF_REPLACEABLE) == 0 &&
				(image_.target != Target::MacOS ||
					(source.metadata.tls_for == lowir::kNoId) == (target.metadata.tls_for == lowir::kNoId)) &&
				program_.same_entry_abi(entry.symbol, entry.target))
				equivalent_targets_.insert(entry.symbol, entry.target);
		}
		entries_indexed_ = true;
		share_entries_ = equivalent_targets_.size() != 0;
	}
	const uint32_t* target = equivalent_targets_.find(symbol);
	if (target == nullptr)
		return nullptr;
	shared_entry_ = lowir::JumpThunk{ symbol, *target, 0, 0, 0 };
	return &shared_entry_;
}

void ObjectCompiler::check_i386_function(lowir::SymbolId symbol) const
{
	const lowir::Function& function = program_.functions[program_.symbols[symbol].detail];
	const lowir::Signature& signature = program_.signatures[function.signature];
	auto scalar = [](lowir::Type type) {
		return type.is_void() || type.is_pointer() || (type.is_integer() && lowir::integer_bits(type.kind()) <= 32);
	};
	if (!scalar(signature.result) && signature.result.kind() != lowir::TypeKind::I64)
		throw BackendError("unsupported i386 return type");
	const lowir::FunctionBody& body = *function.body;
	for (lowir::BlockId block : body.layout)
		for (lowir::InstId id = body.blocks[block].first; id != lowir::kNoId; id = body.instructions[id].next)
		{
			const lowir::Instruction& inst = body.instructions[id];
			const bool pair = inst.type.kind() == lowir::TypeKind::I64 &&
				(inst.op == lowir::Opcode::Call || inst.op == lowir::Opcode::Return || inst.op == lowir::Opcode::Load ||
					inst.op == lowir::Opcode::Store || inst.op == lowir::Opcode::Copy ||
					inst.op == lowir::Opcode::VaArg);
			if (!scalar(inst.type) && !pair && !inst.type.is_object() && inst.op != lowir::Opcode::Index)
				throw BackendError(std::string("unsupported i386 operation type: ") +
					lowir::spelling(inst.type.kind()) + " in " + program_.spelling(program_.symbols[symbol].name) +
					" at opcode " + std::to_string(static_cast<unsigned>(inst.op)));
			if (inst.op == lowir::Opcode::Throw || inst.op == lowir::Opcode::Resume ||
				(inst.op >= lowir::Opcode::EhTry && inst.op <= lowir::Opcode::EhEnd))
				throw BackendError("i386 C exception handling is not implemented");
		}
}

bool ObjectCompiler::emit_device_leaf(lowir::SymbolId symbol)
{
	using cxc::gpu_compile::Device;
	if (compile_device_ == Device::cpu)
		return false;
	// Assembly views need the existing instruction/inline-module record. Census
	// mode likewise keeps its normal MIR account rather than inventing one.
	if (assembly_text_ || code16gcc_ || stats_.census || target_model::is_i386(image_.target))
	{
		++stats_.device_leaf_fallbacks;
		return false;
	}
	const auto phase = stats_.clocks ? cxc::support::phase_now() : cxc::support::PhaseMark();
	const auto generated = generate_leaf_object_code(program_, symbol, image_.target, compile_device_);
	if (stats_.clocks)
		stats_.encode_ms += cxc::support::milliseconds_since(phase);
	if (generated.state == LeafObjectState::Unsupported)
	{
		++stats_.device_leaf_fallbacks;
		return false;
	}
	if (generated.state == LeafObjectState::DeviceError)
		throw BackendError(std::string("GPU leaf encoding failed for ") + program_.spelling(program_.symbols[symbol].name) + ": " + generated.reason);
	if (generated.symbol != symbol || generated.bytes.empty())
		throw BackendError("leaf device stage did not return owned function bytes");
	auto& text = image_.text();
	while (text.size() % 16 != 0)
		text.push_back(0xcc);
	const uint64_t base = text.size();
	text.insert(text.end(), generated.bytes.begin(), generated.bytes.end());
	image_.define(symbol, Section::Text, base);
	image_.align_code(symbol, 16);
	ranges_.push_back(CodeRange{symbol, base, text.size(), 0, 0, false});
	++device_leaf_functions_;
	device_leaf_instructions_ += generated.lowir_instructions;
	stats_.emit.code_bytes += generated.bytes.size();
    stats_.emit.returns += generated.return_instructions;
	if (generated.used == Device::gpu)
		++stats_.device_leaf_gpu;
	else
	{
		++stats_.device_leaf_cpu;
		if (compile_device_ == Device::automatic)
			++stats_.device_leaf_fallbacks;
	}
	if (!generated.locations.empty())
	{
		if (!debug_)
			debug_.reset(new DwarfLines());
		Function machine;
		machine.symbol = symbol;
		machine.omit_frame_pointer = true;
		const auto& function = program_.functions[program_.symbols[symbol].detail];
		debug_->append(symbol, static_cast<uint32_t>(generated.bytes.size()), function.location,
			generated.locations, machine, 0);
	}
	if (symbol >= emitted_.size())
		emitted_.resize(std::max<size_t>(symbol+1, emitted_.size()*2), 0);
	emitted_[symbol] = 1;
	if (eh_model_ == EhModel::Host)
		record_unwind(static_cast<uint32_t>(ranges_.size()-1), false);
	return true;
}

void ObjectCompiler::function(lowir::SymbolId symbol)
{
    const auto* candidate=stats_.candidate_machine;
    using cxc::gpu_compile::NativeProgramEntryRole;
    const auto candidate_role=candidate?candidate->role(program_,stats_.program_caller_abi,symbol):NativeProgramEntryRole::none;
    if(candidate&&(!stats_.strict_machine||candidate_role==NativeProgramEntryRole::none||
        compile_device_!=cxc::gpu_compile::Device::cpu||eh_model_!=EhModel::Course||
        image_.target!=Target::Linux||jump_thunk(symbol)))
        throw BackendError("candidate machine role or placement identity");

	if (target_model::is_i386(image_.target))
	{
		opt::legalize_i386_word_pairs(program_, symbol);
		check_i386_function(symbol);
	}
	// Darwin's C++ TLS wrappers preserve every GPR except RAX and RDI.
	// The body may call arbitrary initializers, so save these at entry.
	const uint32_t extra_preserved = image_.target == Target::MacOS && eh_model_ == EhModel::Host &&
			program_.symbols[symbol].metadata.tls_for != lowir::kNoId
		? kCallerSavedGprs & ~((1u << RAX) | (1u << RDI))
		: 0;
	// A jump thunk is its adjustment and a jump (no frame: the CIE's rule
	// describes it), whatever its body.
	if (const lowir::JumpThunk* thunk = extra_preserved == 0 ? jump_thunk(symbol) : nullptr)
	{
		if (thunk == &shared_entry_)
			// Both definitions are retained roots in the shared text section.
			// Keep their independent names without an extra jump or FDE.
			shared_aliases_.push_back(lowir::EquivalentEntry{ symbol, thunk->target });
		else
		{
			emit_jump_thunk(image_, symbol, thunk->target, thunk->this_index == 0 ? RDI : RSI, thunk->adjustment,
				thunk->vcall_offset);
			ranges_.push_back(CodeRange{ symbol, image_.symbol(symbol).offset, image_.text().size(), 0, 0, false });
			if (eh_model_ == EhModel::Host)
				record_unwind(static_cast<uint32_t>(ranges_.size() - 1), false);
		}
		if (symbol >= emitted_.size())
			emitted_.resize(std::max<size_t>(symbol + 1, emitted_.size() * 2), 0);
		emitted_[symbol] = 1;
		return;
	}
	if (extra_preserved == 0 && emit_device_leaf(symbol))
		return;
    const bool observe_caller=!stats_.strict_machine&&stats_.program_caller_abi.observed()&&
        stats_.program_caller_abi.caller==symbol;
    const bool observe_entry=!stats_.strict_machine&&native_program_entry_role(stats_.program_caller_abi,symbol)!=
        cxc::gpu_compile::NativeProgramEntryRole::none;
    mir_.record_abi_calls=stats_.strict_machine||observe_caller||observe_entry;
    auto check_abi=[&] {
        if(observe_caller)stats_.selected_caller_abi=observe_native_program_caller_abi(stats_.program_caller_abi,mir_);
        if(observe_entry)collect_native_program_entry_abi(stats_.program_entry_abi,
            observe_native_program_entry_abi(program_,stats_.program_caller_abi,symbol,mir_));
        if(!stats_.strict_machine)return;
        NativeProgramCandidateAbiBoundary candidate_boundary;
        const NativeProgramCandidateAbiBoundary* scoped=nullptr;
        if(candidate) {
            candidate_boundary=candidate->observe(program_,stats_.program_caller_abi,symbol,mir_);
            if(!candidate_boundary.observed())
                throw BackendError(std::string("candidate selected ABI: ")+candidate_boundary.error());
            collect_native_program_entry_abi(stats_.program_entry_abi,candidate_boundary.entry());
            if(candidate_role==NativeProgramEntryRole::caller)stats_.selected_caller_abi=candidate_boundary.calls();
            if(candidate_role!=NativeProgramEntryRole::provider)scoped=&candidate_boundary;
        }
        const auto* allocation=stats_.provisional_allocation_abi.function==symbol?
            &stats_.provisional_allocation_abi:nullptr;
        const NativeStrictExpectedProviderAbiIdentity* provider=nullptr;
        for(const auto& selected:stats_.expected_provider_abi) {
            if(selected.function!=symbol)continue;
            if(provider)throw BackendError("duplicate selected provider own ABI identity");
            provider=&selected;
        }
        if(candidate&&((candidate_role==NativeProgramEntryRole::provider)!=(provider!=nullptr)||allocation))
            throw BackendError("candidate own provider ABI identity");
        if((stats_.parser_abi||stats_.parser_forward)&&(allocation||provider||candidate))
            throw BackendError("Strict parser cannot share another ABI authority");
        auto proof=stats_.parser_forward?
            ValidateNativeStrictParserForwardAbi(program_,symbol,mir_,*stats_.parser_forward):
            stats_.parser_abi?
            ValidateNativeStrictParserAbi(program_,symbol,mir_,*stats_.parser_abi->contracts):
            ValidateNativeStrictAbi(program_,symbol,mir_,allocation,provider,scoped,stats_.arithmetic_abi);
        if(provider&&proof.supported())++stats_.expected_provider_abi_entries;
        stats_.abi_functions+=proof.functions;
        stats_.abi_calls+=proof.calls;
        stats_.abi_parameter_checks+=proof.parameter_checks;
        stats_.abi_return_checks+=proof.return_checks;
        stats_.abi_register_arguments+=proof.register_arguments;
        stats_.abi_stack_arguments+=proof.stack_arguments;
        stats_.abi_stack_argument_bytes+=proof.stack_argument_bytes;
        if(!proof.supported())
            throw BackendError(std::string("unsupported native ABI proof for ")+program_.spelling(program_.symbols[symbol].name)+": "+proof.unsupported);
        strict_transfers_.push_back(std::move(proof.transfers));
    };
	if (!stats_.clocks && !stats_.census)
	{
		selector_.select(symbol, mir_, extra_preserved);
        check_abi();
		emitter_.emit(mir_);
	}
	else
	{
		const SelectStats before = selector_.stats();
		cxc::support::PhaseMark phase = cxc::support::phase_now();
		selector_.select(symbol, mir_, extra_preserved);
		stats_.select_ms += cxc::support::milliseconds_since(phase);
		if (stats_.census)
			append_function_census(program_, mir_, before, selector_.stats(), stats_.census_lines);
        check_abi();
		phase = cxc::support::phase_now();
		emitter_.emit(mir_);
		stats_.encode_ms += cxc::support::milliseconds_since(phase);
	}
	const auto& strings = emitter_.assembly_strings();
	if (!strings.empty())
		assembly_strings_.insert(assembly_strings_.end(), strings.begin(), strings.end());
	for (const auto& site : emitter_.inline_modules())
		inline_modules_.push_back(InlineFunctionModule{ site, ranges_.size() });
	ranges_.push_back(CodeRange{ symbol, image_.symbol(symbol).offset, image_.text().size(), 0, 0, false });
	for (const lowir::CodeLabel& label : mir_.code_labels)
		code_labels_.push_back(std::make_pair(label.symbol, symbol));
	if (!target_model::is_i386(image_.target) && !emitter_.locations().empty())
	{
		if (!debug_)
			debug_.reset(new DwarfLines());
		const lowir::Function& function = program_.functions[program_.symbols[symbol].detail];
		debug_->append(symbol, static_cast<uint32_t>(ranges_.back().end - ranges_.back().start), function.location,
			emitter_.locations(), mir_, emitter_.frame_base());
	}
	if (symbol >= emitted_.size())
		emitted_.resize(std::max<size_t>(symbol + 1, emitted_.size() * 2), 0);
	emitted_[symbol] = 1;
	if (eh_model_ == EhModel::Host)
		record_unwind(static_cast<uint32_t>(ranges_.size() - 1), true);
}

// Host EH: the function just encoded (or, without MIR, a TLS wrapper: a
// leaf the CIE's rule describes) gets its FDE instructions and LSDA.
void ObjectCompiler::record_unwind(uint32_t range, bool encoded, const UnwindFacts* generated)
{
	if (!unwind_tables_)
		return;
	UnwindEntry entry = UnwindEntry();
	entry.range = range;
	entry.code_bytes = static_cast<uint32_t>(ranges_[range].end - ranges_[range].start);
	entry.cfi_first = static_cast<uint32_t>(cfi_pool_.size());
	entry.lsda_first = static_cast<uint32_t>(lsda_pool_.size());
	entry.types_first = static_cast<uint32_t>(type_fields_.size());
	bool lsda = false;
	if (encoded)
	{
		const UnwindFacts& facts = emitter_.unwind();
		entry.code_bytes = facts.size;
		const size_t before = lsda_pool_.size();
		lsda = encode_lsda(facts.calls, facts.pads, mir_.eh, lsda_pool_, type_fields_, lsda_scratch_);
		encode_frame_instructions(facts, lsda, cfi_pool_);
		entry.lsda_count = static_cast<uint32_t>(lsda_pool_.size() - before);
		stats_.landings += mir_.eh.landings.size();
		stats_.lsdas += lsda ? 1 : 0;
	}
	else if (generated != nullptr)
		encode_frame_instructions(*generated, false, cfi_pool_);
	entry.cfi_count = static_cast<uint32_t>(cfi_pool_.size()) - entry.cfi_first;
	entry.types_count = static_cast<uint32_t>(type_fields_.size()) - entry.types_first;
	unwind_.push_back(entry);
}

void ObjectCompiler::emit_remaining()
{
	// Definitions no sink delivered, in program order, their bodies
	// released once encoded.
	for (size_t i = 0; i < program_.order.size(); ++i)
	{
		const lowir::SymbolId s = program_.order[i];
		const lowir::Symbol& symbol = program_.symbols[s];
		if (symbol.kind != lowir::SymbolKind::FunctionDefinition || (s < emitted_.size() && emitted_[s]))
			continue;
		function(s);
		program_.functions[symbol.detail].body.reset();
	}
	stats_.select = selector_.stats();
	stats_.select.functions += device_leaf_functions_;
	stats_.select.lowir_instructions += device_leaf_instructions_;
	// A declared thread-local wrapper returns its object's address.
	for (lowir::SymbolId s = 0; s < program_.symbols.size(); ++s)
	{
		const lowir::Symbol& symbol = program_.symbols[s];
		if (lowir::find_assembly_function(program_, s))
			continue;
		if (symbol.kind == lowir::SymbolKind::FunctionDeclaration &&
			(symbol.metadata.role == ir_model::SR_CPU_QUERY || symbol.metadata.role == ir_model::SR_XSTATE_QUERY))
		{
			if (image_.symbol(s).section != Section::Undefined)
				continue;
			UnwindFacts facts;
			if (symbol.metadata.role == ir_model::SR_CPU_QUERY)
				emit_cpu_query(image_, s, facts);
			else
				emit_xstate_query(image_, s, facts);
			ranges_.push_back(CodeRange{ s, image_.symbol(s).offset, image_.text().size(), 0, 0, false });
			if (eh_model_ == EhModel::Host)
				record_unwind(static_cast<uint32_t>(ranges_.size() - 1), false, &facts);
			continue;
		}
		if (symbol.kind != lowir::SymbolKind::FunctionDeclaration || symbol.metadata.tls_for == lowir::kNoId ||
			image_.symbol(s).section != Section::Undefined)
			continue;
		UnwindFacts facts;
		const bool darwin = image_.target == Target::MacOS && eh_model_ == EhModel::Host;
		emit_tls_wrapper(image_, s, symbol.metadata.tls_for, darwin ? &facts : nullptr,image_.target==Target::Linux);
		ranges_.push_back(CodeRange{ s, image_.symbol(s).offset, image_.text().size(), 0, 0, false });
		if (eh_model_ == EhModel::Host)
			record_unwind(static_cast<uint32_t>(ranges_.size() - 1), false, darwin ? &facts : nullptr);
	}
}

bool ObjectCompiler::local_function(uint32_t image_symbol) const
{
	// A function no other object can name (a local symbol, object_symbol):
	// internal, or a thread-local wrapper the unit defines for itself.
	const lowir::Symbol& s = program_.symbols[image_symbol];
	if ((s.metadata.role != ir_model::SR_NONE && s.metadata.role != ir_model::SR_CPU_QUERY &&
			s.metadata.role != ir_model::SR_XSTATE_QUERY) ||
		(s.metadata.flags & lowir::SF_OBJECT_ROOT) != 0)
		return false;
	return s.metadata.binding == ir_model::SBM_INTERNAL ||
		(s.kind == lowir::SymbolKind::FunctionDeclaration && !lowir::find_assembly_function(program_, image_symbol));
}

void ObjectCompiler::prune_functions()
{
	// pa27 README 7: a unit-local function no emitted code or data reaches
	// is left out of the object. The roots are the functions other objects
	// can name or the startup runs, and every function a global's data
	// addresses (globals are all kept); reachability follows the kept
	// functions' code references. Linear in functions and references.
	const std::vector<CodeFixup>& fixups = image_.code_fixups();
	std::vector<uint32_t> range_of(program_.symbols.size(), lowir::kNoId);
	std::vector<uint32_t> first_fixup(ranges_.size() + 1, 0);
	size_t f = 0;
	for (uint32_t r = 0; r < ranges_.size(); ++r)
	{
		range_of[ranges_[r].symbol] = r;
		while (f < fixups.size() && fixups[f].offset < ranges_[r].start)
			++f;
		first_fixup[r] = static_cast<uint32_t>(f);
		ranges_[r].dropped = true;
	}
	first_fixup[ranges_.size()] = static_cast<uint32_t>(fixups.size());
	for (const auto& label : code_labels_)
		range_of[label.first] = range_of[label.second];
	std::vector<uint32_t> work;
	auto reach = [&](uint32_t image_symbol) {
		if (image_symbol >= range_of.size() || range_of[image_symbol] == lowir::kNoId)
			return;
		CodeRange& range = ranges_[range_of[image_symbol]];
		if (!range.dropped)
			return;
		range.dropped = false;
		work.push_back(range_of[image_symbol]);
	};
	const auto* assembly = program_.assembly.get();
	const bool opaque_assembly = assembly && (!assembly->globals.empty() || !assembly->functions.empty());
	for (const CodeRange& range : ranges_)
	{
		if (!local_function(range.symbol) || (opaque_assembly && program_.literal_assembly_root(range.symbol)))
			reach(range.symbol);
	}
	if (assembly)
	{
		const auto reach_symbols = [&](const std::vector<lowir::Value>& operands) {
			for (const auto& operand : operands)
				if (operand.kind == lowir::ValueKind::Symbol)
					reach(operand.index);
		};
		for (const auto& global : assembly->globals)
			reach_symbols(global.arguments);
		for (const auto& function : assembly->functions)
			reach_symbols(function.body->operands);
		for (const auto& module : inline_modules_)
			for (uint32_t id = 1; id < module.site.module->inputs.size(); ++id)
				reach(module.site.module->inputs[id]);
	}
	for (size_t i = 0; i < program_.order.size(); ++i)
	{
		const lowir::Symbol& symbol = program_.symbols[program_.order[i]];
		if (symbol.kind != lowir::SymbolKind::GlobalDefinition)
			continue;
		const lowir::Global& global = program_.globals[symbol.detail];
		if (global.init == lowir::GlobalInit::Address)
			reach(global.address);
		else if (global.init == lowir::GlobalInit::Data)
			for (uint32_t k = 0; k < global.item_count; ++k)
			{
				const lowir::DataItem& item = program_.data_items[global.first_item + k];
				if (item.has_address())
					reach(item.address);
			}
	}
	// An alias is a second name of its target's code. Another object uses
	// it only where it can name the target (a root above); this one does
	// through a declaration of that name (define_alias).
	bool local_target = false;
	for (const lowir::ObjectAlias& alias : program_.aliases)
		local_target = local_target ||
			(range_of[alias.target] != lowir::kNoId && ranges_[range_of[alias.target]].dropped);
	if (local_target)
	{
		std::vector<uint8_t> declared(program_.names.size(), 0);
		for (lowir::SymbolId s = 0; s < program_.symbols.size(); ++s)
			if (program_.symbols[s].kind == lowir::SymbolKind::FunctionDeclaration)
				declared[object_name(s)] = 1;
		for (const lowir::ObjectAlias& alias : program_.aliases)
			if (declared[alias.object])
				reach(alias.target);
	}
	while (!work.empty())
	{
		const uint32_t r = work.back();
		work.pop_back();
		for (uint32_t k = first_fixup[r]; k < first_fixup[r + 1] && fixups[k].offset < ranges_[r].end; ++k)
			reach(fixups[k].target);
	}
	for (const CodeRange& range : ranges_)
	{
		if (!range.dropped)
			continue;
		++stats_.pruned_functions;
		pruned_.resize(program_.symbols.size(), 0);
		pruned_[range.symbol] = 1;
	}
}

void ObjectCompiler::place_text()
{
	program_symbols_ = static_cast<uint32_t>(program_.symbols.size());
	placement_.assign(program_symbols_ + image_.local_count(), Placement());
	const std::vector<uint8_t>& code = image_.text();
	size_t text_string = 0;
	for (CodeRange& range : ranges_)
	{
		if (range.dropped)
			continue;
		const bool comdat = range.symbol < program_.symbols.size() && comdat_definition(range.symbol);
		const lowir::NameId explicit_section = range.symbol < program_.symbols.size()
			? program_.symbols[range.symbol].metadata.section
			: 0;
		if (explicit_section != 0)
		{
			uint32_t spelling = 0;
			range.section = comdat
				? own_section(program_.spelling(explicit_section), range.symbol, SectionKind::Text, spelling)
				: named_section(explicit_section, SectionKind::Text);
		}
		else
		{
			// Keep unannotated cold code apart from the rest.
			const bool cold = cold_sections_ && range.symbol < program_.symbols.size() &&
				(program_.symbols[range.symbol].metadata.flags & lowir::SF_COLD) != 0;
			const char* name = cold ? ".text.unlikely" : ".text";
			uint32_t& spelling = cold ? unlikely_name_ : section_names_[static_cast<unsigned>(SectionKind::Text)];
			range.section = comdat   ? own_section(name, range.symbol, SectionKind::Text, spelling)
				: function_sections_ ? separate_section(name, SectionKind::Text, spelling)
				: cold               ? shared_unlikely_section()
									 : shared_section(".text", SectionKind::Text);
		}
		object::Section& section = out_->sections[range.section];
		const ImageSymbol& symbol = image_.symbol(range.symbol);
		const uint32_t align = symbol.code_align;
		section.align = std::max<uint64_t>(section.align, std::max(align, symbol.code_window));
		range.base = align_up(section.bytes.size(), align);
		if (symbol.code_window > align)
		{
			// Shared and COMDAT packing must retain the encoded function's
			// position within a cache line, not just its minimum alignment.
			range.base += (range.start - range.base) & (symbol.code_window - 1);
		}
		section.bytes.resize(range.base, 0xcc);
		section.bytes.insert(section.bytes.end(), code.begin() + range.start, code.begin() + range.end);
		section.size = section.bytes.size();
		while (text_string < assembly_strings_.size() && assembly_strings_[text_string].offset < range.end)
		{
			const CodeString& span = assembly_strings_[text_string++];
			if (span.offset >= range.start)
				out_->assembly_strings.push_back(
					object::AssemblyString{ range.section, range.base + span.offset - range.start, span.size });
		}
		placement_[slot(range.symbol)] = Placement{ range.section, range.base, range.end - range.start };
	}
	for (const lowir::EquivalentEntry& alias : shared_aliases_)
		placement_[slot(alias.symbol)] = placement_[slot(alias.target)];
	for (const auto& label : code_labels_)
	{
		const Placement owner = placement_[slot(label.second)];
		placement_[slot(label.first)] = Placement{ owner.section,
			owner.offset + image_.symbol(label.first).offset - image_.symbol(label.second).offset, 0 };
	}
}

// The floating constants end the read-only data: at its start in a small
// program they share page offsets with the writable data at its own start,
// and a load of one right after a store of that data waits on the store
// (the processor compares the low 12 bits of the addresses).
void ObjectCompiler::place_constants()
{
	if (image_.rodata().empty())
		return;
	const uint32_t rodata = shared_section(".rodata", SectionKind::Rodata);
	object::Section& section = out_->sections[rodata];
	const uint64_t base = align_up(section.size, 16);
	section.bytes.resize(base, 0);
	section.bytes.insert(section.bytes.end(), image_.rodata().begin(), image_.rodata().end());
	section.size = section.bytes.size();
	section.align = std::max<uint64_t>(section.align, 16);
	for (uint32_t k = 0; k < image_.local_count(); ++k)
	{
		const uint32_t s = Image::kLocalSymbols + k;
		if (image_.symbol(s).section == Section::Rodata)
			placement_[slot(s)] = Placement{ rodata, base + image_.symbol(s).offset, 0 };
	}
}

void ObjectCompiler::place_inline_modules()
{
	if (inline_modules_.empty())
		return;
	for (const auto& module : inline_modules_)
		if (!ranges_[module.function].dropped)
			for (uint32_t id = 1; id < module.site.module->inputs.size(); ++id)
				object_symbol(module.site.module->inputs[id]);
	InlineModulePlacement placement(*out_);
	for (const auto& module : inline_modules_)
	{
		const InlineModuleLocation& site = module.site;
		const CodeRange& range = ranges_[module.function];
		if (!range.dropped)
			placement.append(
				*site.module, range.section, range.base + site.offset - range.start, object_symbol_, site.exit_offsets);
	}
}

void ObjectCompiler::place_globals()
{
	std::vector<GlobalAddress> addresses;
	const uint32_t pointer_relocation = object::x86_absolute_relocation(program_.pointer_type().pointer_bytes());
	for (size_t i = 0; i < program_.order.size(); ++i)
	{
		const lowir::SymbolId s = program_.order[i];
		const lowir::Symbol& symbol = program_.symbols[s];
		if (symbol.kind != lowir::SymbolKind::GlobalDefinition)
			continue;
		const lowir::Global& global = program_.globals[symbol.detail];
		const bool readonly = symbol.metadata.storage == ir_model::GSM_READONLY;
		const bool metadata = symbol.metadata.storage == ir_model::GSM_METADATA ||
			symbol.metadata.storage == ir_model::GSM_METADATA_STRINGS;
		// A host object's read-only data holding addresses (vtables, type
		// information) is relocated by the loader: .data.rel.ro, which a
		// position-independent link makes read-only after relocation (no
		// text relocations).
		const bool relro = readonly && eh_model_ == EhModel::Host && global_has_addresses(program_, global);
		SectionKind kind = readonly && !relro
			? SectionKind::Rodata
			: (!relro && global_is_zero(program_, global) ? SectionKind::Bss : SectionKind::Data);
		// A host object's thread-local object is the thread's: its initial
		// bytes in .tdata (.tbss when zero), offsets in the TLS block.
		if ((eh_model_ == EhModel::Host || image_.target==Target::Linux) && symbol.metadata.storage == ir_model::GSM_THREAD_LOCAL)
			kind = kind == SectionKind::Bss ? SectionKind::TlsBss : SectionKind::TlsData;
		if (metadata)
		{
			if (symbol.metadata.section == 0)
				throw BackendError("metadata storage requires a named section");
			kind = symbol.metadata.storage == ir_model::GSM_METADATA_STRINGS ? SectionKind::MetadataStrings
																			 : SectionKind::Metadata;
		}
		static const char* const shared_names[] = { "", ".text", ".rodata", ".data", ".bss", "", "", ".tdata", ".tbss",
			"", "" };
		const unsigned k = static_cast<unsigned>(kind);
		const char* name = relro ? ".data.rel.ro" : shared_names[k];
		uint32_t index;
		if (symbol.metadata.section != 0)
		{
			if(kind==SectionKind::TlsData || kind==SectionKind::TlsBss)
                throw BackendError("named thread-local sections are outside the static TLS contract");
			// A named section holds its globals' bytes (no COMDAT group: a
			// weak one is a plain weak symbol there).
			index = named_section(symbol.metadata.section,
				metadata                 ? kind
					: readonly && !relro ? SectionKind::Rodata
										 : SectionKind::Data);
			kind = out_->sections[index].kind;
		}
		else if (relro)
			index = comdat_definition(s) ? own_section(name, s, kind, relro_name_) : shared_relro_section();
		else
			index = comdat_definition(s) ? own_section(name, s, kind, section_names_[k]) : shared_section(name, kind);
		object::Section& section = out_->sections[index];
		uint32_t align = 1;
		uint64_t size = global_size(program_, global, align);
		// An empty section contribution is not a C++ object: no minimum
		// byte or implicit object alignment may separate its neighbours.
		if (metadata && !global.typed && global.init == lowir::GlobalInit::Data && global.item_count == 0)
		{
			size = 0;
			align = 1;
		}
		if (align > section.align)
			section.align = align;
		const uint64_t offset = align_up(section.size, align);
		section.size = offset + size;
		placement_[slot(s)] = Placement{ index, offset, size };
		if (kind == SectionKind::Bss || kind == SectionKind::TlsBss)
			continue;
		section.bytes.resize(section.size, 0);
		addresses.clear();
		write_global(program_, global, section.bytes, offset, addresses);
		for (const GlobalAddress& address : addresses)
			pending_.push_back(PendingRelocation{
				index, offset + address.offset, pointer_relocation, address.target, address.addend });
	}
}

void ObjectCompiler::place_startup()
{
	// Every object's initialization runs before `main` in link order, its
	// finalization after it in reverse order.
	for (lowir::SymbolId s = 0; s < program_.symbols.size(); ++s)
	{
		const lowir::Symbol& symbol = program_.symbols[s];
		if (symbol.kind != lowir::SymbolKind::FunctionDefinition && !lowir::find_assembly_function(program_, s))
			continue;
		const uint8_t role = symbol.metadata.role;
		if (role != ir_model::SR_INIT && role != ir_model::SR_FINI)
			continue;
		const bool init = role == ir_model::SR_INIT;
		const uint32_t index = out_->add_section(
			init ? ".init_array" : ".fini_array", init ? SectionKind::InitArray : SectionKind::FiniArray, 8);
		out_->sections[index].bytes.assign(8, 0);
		out_->sections[index].size = 8;
		pending_.push_back(PendingRelocation{ index, 0, object::R_X86_64_64, s, 0 });
	}
}

// Reserve the indirection cell. Its target's final object binding decides
// whether it can be shared, after all definitions and aliases are placed.
uint32_t ObjectCompiler::cell(uint32_t image_symbol)
{
	if (const uint32_t* known = cell_index_.find(image_symbol))
		return *known;
	const uint32_t index = static_cast<uint32_t>(cells_.size());
	cells_.push_back(Cell{ image_symbol, 0, 0, false });
	cell_index_.insert(image_symbol, index);
	return index;
}

// Host EH: the LSDAs (each 4-aligned; a COMDAT function's in a
// .gcc_except_table section of its own group), then .eh_frame: a CIE per
// kind of FDE used, an FDE per function in code order.
void ObjectCompiler::place_unwind()
{
	if (eh_model_ != EhModel::Host || unwind_.empty())
		return;
	std::vector<uint32_t> lsda_section(unwind_.size(), 0);
	std::vector<uint64_t> lsda_offset(unwind_.size(), 0);
	uint32_t shared_lsda = 0;
	uint32_t lsda_name = 0;
	bool any_lsda = false;
	bool plain = false;
	for (const UnwindEntry& entry : unwind_)
		if (!ranges_[entry.range].dropped)
			(entry.lsda_count != 0 ? any_lsda : plain) = true;
	const uint32_t personality_cell = any_lsda ? cell(personality_) : kNoCell;
	for (size_t u = 0; u < unwind_.size(); ++u)
	{
		const UnwindEntry& entry = unwind_[u];
		if (entry.lsda_count == 0 || ranges_[entry.range].dropped)
			continue;
		const CodeRange& range = ranges_[entry.range];
		const bool comdat = range.symbol < program_symbols_ && comdat_definition(range.symbol);
		if (lsda_name == 0)
			lsda_name = out_->add_string(".gcc_except_table", 17);
		uint32_t index;
		if (comdat)
		{
			index = out_->add_section(lsda_name, SectionKind::Rodata, 4);
			group_members_.push_back(std::make_pair(range.symbol, index));
		}
		else
		{
			if (shared_lsda == 0)
				shared_lsda = out_->add_section(lsda_name, SectionKind::Rodata, 4);
			index = shared_lsda;
		}
		object::Section& section = out_->sections[index];
		const uint64_t offset = align_up(section.bytes.size(), 4);
		section.bytes.resize(offset, 0);
		section.bytes.insert(section.bytes.end(), lsda_pool_.begin() + entry.lsda_first,
			lsda_pool_.begin() + entry.lsda_first + entry.lsda_count);
		section.size = section.bytes.size();
		lsda_section[u] = index;
		lsda_offset[u] = offset;
		for (uint32_t t = 0; t < entry.types_count; ++t)
		{
			const LsdaTypeField& field = type_fields_[entry.types_first + t];
			unwind_relocations_.push_back(UnwindRelocation{ index, offset + field.offset, cell(field.type), 0, 0 });
		}
		stats_.unwind_bytes += entry.lsda_count;
	}
	const uint32_t frame = out_->add_section(".eh_frame", SectionKind::Rodata, 8);
	std::vector<uint8_t>& bytes = out_->sections[frame].bytes;
	uint32_t plain_cie = 0;
	uint32_t personality_cie = 0;
	if (plain)
	{
		plain_cie = static_cast<uint32_t>(bytes.size());
		encode_cie(false, bytes);
	}
	if (any_lsda)
	{
		personality_cie = static_cast<uint32_t>(bytes.size());
		const uint32_t field = encode_cie(true, bytes);
		unwind_relocations_.push_back(UnwindRelocation{ frame, field, personality_cell, 0, 0 });
	}
	for (size_t u = 0; u < unwind_.size(); ++u)
	{
		const UnwindEntry& entry = unwind_[u];
		const CodeRange& range = ranges_[entry.range];
		if (range.dropped)
			continue;
		const bool lsda = entry.lsda_count != 0;
		uint32_t pc_field = 0;
		uint32_t lsda_field = 0;
		encode_fde(lsda ? personality_cie : plain_cie, entry.code_bytes, lsda, cfi_pool_.data() + entry.cfi_first,
			entry.cfi_count, bytes, pc_field, lsda_field);
		unwind_relocations_.push_back(
			UnwindRelocation{ frame, pc_field, kNoCell, range.section, static_cast<int64_t>(range.base) });
		if (lsda)
			unwind_relocations_.push_back(
				UnwindRelocation{ frame, lsda_field, kNoCell, lsda_section[u], static_cast<int64_t>(lsda_offset[u]) });
	}
	out_->sections[frame].size = bytes.size();
	stats_.unwind_bytes += bytes.size();
	// The tables are placed: the pools are released.
	std::vector<uint8_t>().swap(cfi_pool_);
	std::vector<uint8_t>().swap(lsda_pool_);
	std::vector<LsdaTypeField>().swap(type_fields_);
}

uint32_t ObjectCompiler::section_symbol(uint32_t section)
{
	if (section >= section_symbols_.size())
		section_symbols_.resize(out_->sections.size(), 0);
	if (section_symbols_[section] == 0)
	{
		object::Symbol symbol;
		symbol.type = SymbolType::Section;
		symbol.section = section;
		section_symbols_[section] = out_->add_symbol(symbol);
	}
	return section_symbols_[section];
}

// A non-local target has the same identity in every object. Give its
// indirection cell a hidden weak COMDAT definition, so a host linker can
// merge the cells and CIEs that refer to them. Local RTTI remains private.
void ObjectCompiler::add_unwind_relocations()
{
	for (Cell& c : cells_)
	{
		// Darwin's indirect pcrel fields reach a GOT slot directly. ELF
		// instead materializes a hidden DW.ref cell in each object.
		if (image_.target == Target::MacOS)
			continue;
		const uint32_t target = object_symbol(c.target);
		c.shared = out_->symbols[target].binding != Binding::Local;
		object::Symbol symbol;
		spelling_.assign("DW.ref.");
		spelling_ += out_->symbol_name(target);
		symbol.name = out_->add_string(spelling_);
		symbol.type = SymbolType::Object;
		if (c.shared)
		{
			symbol.binding = Binding::Weak;
			symbol.visibility = object::Visibility::Hidden;
			spelling_.insert(0, ".data.");
			c.section = out_->add_section(spelling_.c_str(), SectionKind::Data, 8);
		}
		else
			c.section = shared_section(".data", SectionKind::Data);
		object::Section& section = out_->sections[c.section];
		if (section.align < 8)
			section.align = 8;
		symbol.section = c.section;
		symbol.value = align_up(section.size, 8);
		symbol.size = 8;
		section.size = symbol.value + 8;
		section.bytes.resize(section.size, 0);
		section.relocations.push_back(object::Relocation{ symbol.value, object::R_X86_64_64, target, 0 });
		c.symbol = out_->add_symbol(symbol);
	}
	for (const UnwindRelocation& r : unwind_relocations_)
	{
		object::Relocation relocation;
		relocation.offset = r.offset;
		relocation.type = object::R_X86_64_PC32;
		relocation.symbol = r.cell != kNoCell ? cells_[r.cell].symbol : section_symbol(r.target_section);
		relocation.addend = r.addend;
		if (image_.target == Target::MacOS && r.cell != kNoCell)
		{
			relocation.type = object::R_X86_64_GOTPCREL;
			relocation.symbol = object_symbol(cells_[r.cell].target);
		}
		out_->sections[r.section].relocations.push_back(relocation);
	}
}

bool ObjectCompiler::nonlocal_function(uint32_t image_symbol)
{
	return image_symbol < Image::kLocalSymbols && lowir::is_function_kind(program_.symbols[image_symbol].kind) &&
		(placement_[slot(image_symbol)].section == 0 || !local_function(image_symbol)) &&
		!program_.has_local_elf_visibility(image_symbol);
}

uint32_t ObjectCompiler::object_symbol(uint32_t image_symbol)
{
	const uint32_t index = slot(image_symbol);
	if (object_symbol_[index] != 0)
		return object_symbol_[index];
	object::Symbol symbol;
	const Placement& place = placement_[index];
	symbol.section = place.section;
	symbol.value = place.offset;
	symbol.size = place.size;
	if (image_symbol >= Image::kLocalSymbols)
	{
		// The runtime's state and routines are undefined; constants are
		// unnamed locals.
		if (place.section == 0)
		{
			const char* name = runtime_names_[image_symbol - Image::kLocalSymbols];
			symbol.name = out_->add_string(name, std::strlen(name));
            symbol.binding = Binding::Global;
            if (runtime_.eh_thread_local &&
                (image_symbol == runtime_.eh_top || image_symbol == runtime_.eh_payload ||
                 image_symbol == runtime_.eh_selector))
                symbol.type = SymbolType::Tls;
        }
        else
            symbol.type = SymbolType::Object;
		return object_symbol_[index] = out_->add_symbol(symbol);
	}
	const lowir::Symbol& s = program_.symbols[image_symbol];
	const bool defined = place.section != 0;
	const uint8_t binding = s.metadata.binding;
	symbol.type = lowir::is_function_kind(s.kind) ? SymbolType::Function : SymbolType::Object;
	// A host object's undefined reference has no type (STT_NOTYPE, as GCC
	// and Clang write it: a static link binds an IFUNC such as memcpy only
	// through an untyped reference); a thread-local one stays STT_TLS.
	if (eh_model_ == EhModel::Host && !defined)
		symbol.type = SymbolType::None;
	if ((eh_model_ == EhModel::Host || image_.target==Target::Linux) && s.metadata.storage == ir_model::GSM_THREAD_LOCAL)
		symbol.type = SymbolType::Tls;
	// A weak declaration is a weak reference, which links as address 0
	// where no object defines it (the object-mode lowering declares
	// vague-linkage entities strong: see ProgramLowering::finish).
	symbol.binding = binding == ir_model::SBM_WEAK ? Binding::Weak : Binding::Global;
	symbol.visibility = static_cast<object::Visibility>(s.metadata.visibility);
	const bool raw = lowir::find_assembly_function(program_, image_symbol) != nullptr;
	if (((defined || raw) && binding == ir_model::SBM_INTERNAL) ||
		(defined && s.kind == lowir::SymbolKind::FunctionDeclaration && !raw))
		symbol.binding = Binding::Local;
	const lowir::NameId name = object_name(image_symbol);
	// One object symbol per non-local name: a definition completes an
	// earlier undefined reference of the same spelling.
	if (symbol.binding != Binding::Local && by_name_[name] != 0)
	{
		object::Symbol& existing = out_->symbols[by_name_[name]];
		if (defined && existing.section == object::kUndefinedSection)
		{
			symbol.name = existing.name;
			existing = symbol;
		}
		return object_symbol_[index] = by_name_[name];
	}
	if (symbol.binding == Binding::Local && s.metadata.object == 0)
	{
		spelling_.assign(1, '@');
		spelling_.append(program_.spelling(name), program_.names.length(name));
		symbol.name = out_->add_string(spelling_);
	}
	else
		symbol.name = out_->add_string(program_.spelling(name), program_.names.length(name));
	const uint32_t added = out_->add_symbol(symbol);
	if (symbol.binding != Binding::Local)
		by_name_[name] = added;
	return object_symbol_[index] = added;
}

uint32_t ObjectCompiler::define_alias(lowir::NameId name, uint32_t target, uint32_t declaration)
{
	object::Symbol alias = out_->symbols[target];
	const uint32_t existing_index = declaration != 0 ? declaration : by_name_[name];
	if (existing_index != 0)
	{
		object::Symbol& existing = out_->symbols[existing_index];
		if (existing.section == object::kUndefinedSection)
		{
			alias.name = existing.name;
			alias.binding = existing.binding;
			existing = alias;
		}
		return existing_index;
	}
	alias.name = out_->add_string(program_.spelling(name), program_.names.length(name));
	if (alias.binding == Binding::Local)
		return out_->add_symbol(alias);
	by_name_[name] = out_->add_symbol(alias);
	return by_name_[name];
}

void ObjectCompiler::add_symbols()
{
	// Host objects call the builtin routines by their host names.
	if (eh_model_ == EhModel::Host)
	{
		for (unsigned k = 0; k < kHostBuiltinCount; ++k)
		{
			const char* const* names = kHostBuiltins[k];
			const lowir::NameId name = program_.names.find(names[0], static_cast<uint32_t>(std::strlen(names[0])));
			if (name != 0)
				host_builtins_[k] = std::make_pair(
					name, program_.names.intern(names[1], static_cast<uint32_t>(std::strlen(names[1]))));
		}
	}
	object_symbol_.assign(placement_.size(), 0);
	by_name_.assign(program_.names.size() + 1, 0);
	// Definitions first, so references of the same spelling share them, in
	// placement order (the code in encoding order, then the globals): the
	// symbol table depends only on the program's definitions, not on the
	// order its symbols were first named (a LowIR reader's or a lowering's).
	for (const CodeRange& range : ranges_)
		if (!range.dropped)
			object_symbol(range.symbol);
	// Shared entries have no code range. Register them before globals too:
	// LowIR text groups globals before functions, unlike source order.
	for (const lowir::EquivalentEntry& alias : shared_aliases_)
		object_symbol(alias.symbol);
	for (size_t i = 0; i < program_.order.size(); ++i)
	{
		if (placement_[slot(program_.order[i])].section != 0)
			object_symbol(program_.order[i]);
	}
	add_assembly_symbols();
	if (!program_.assembly || program_.assembly->functions.empty())
		add_aliases();
}

void ObjectCompiler::add_assembly_symbols()
{
	if (!program_.assembly)
		return;
	for (const lowir::AssemblyFunction& function : program_.assembly->functions)
	{
		object_symbol(function.symbol);
		for (const lowir::Value value : function.body->operands)
			if (value.kind == lowir::ValueKind::Symbol)
				object_symbol(value.index);
	}
	for (const lowir::AssemblyGlobal& item : program_.assembly->globals)
		for (const lowir::Value value : item.arguments)
			if (value.kind == lowir::ValueKind::Symbol)
				object_symbol(value.index);
}

void ObjectCompiler::add_aliases()
{
	std::vector<uint32_t> declarations;
	// Typed declarations give aliases independent public/weak bindings even
	// when the target is internal and no instruction references the alias.
	if (!program_.aliases.empty())
	{
		std::vector<uint8_t> names(program_.names.size(), 0);
		declarations.assign(program_.names.size(), 0);
		for (const lowir::ObjectAlias& alias : program_.aliases)
			names[alias.object] = 1;
		for (lowir::SymbolId id : program_.order)
			if ((program_.symbols[id].kind == lowir::SymbolKind::FunctionDeclaration ||
					program_.symbols[id].kind == lowir::SymbolKind::GlobalDeclaration) &&
				names[object_name(id)])
			{
				const uint32_t declaration = object_symbol(id);
				// The alias gets its definition below. Its declared
				// linkage then applies to that definition.
				if (program_.symbols[id].metadata.binding == ir_model::SBM_INTERNAL)
					out_->symbols[declaration].binding = Binding::Local;
				declarations[object_name(id)] = declaration;
			}
	}

	// (A function left out has no other name either.)
	for (const lowir::ObjectAlias& alias : program_.aliases)
		if (alias.target >= pruned_.size() || !pruned_[alias.target])
			define_alias(alias.object, object_symbol(alias.target), declarations[alias.object]);
	for (lowir::SymbolId s = 0; s < program_.symbols.size(); ++s)
	{
		const lowir::Symbol& symbol = program_.symbols[s];
		if (placement_[slot(s)].section == 0 && !lowir::find_assembly_function(program_, s))
			continue;
		if ((symbol.metadata.flags & lowir::SF_KEEP_ALIAS) != 0 && symbol.metadata.object != 0 &&
			symbol.metadata.object != symbol.name)
			define_alias(symbol.name, object_symbol(s));
		// The process entry is `main` whatever its LowIR spelling.
		if (symbol.metadata.role == ir_model::SR_ENTRY && std::strcmp(out_->symbol_name(object_symbol(s)), "main") != 0)
		{
			object::Symbol entry = out_->symbols[object_symbol(s)];
			entry.name = out_->add_string("main", 4);
			entry.binding = Binding::Global;
			out_->add_symbol(entry);
		}
	}
}

void ObjectCompiler::add_relocations()
{
	// Code references: PC-relative from the field (the image's fixups are
	// relative to the instruction's end); calls and jumps take the PLT
	// form, addresses and operands PC32 (psABI 4.4). A host object takes
	// a non-local function's address from its GOT entry, including a
	// definition another module may interpose: its `lea` becomes
	// the `mov` load of the slot, R_X86_64_REX_GOTPCRELX (psABI 4.4.1),
	// which the linker relaxes back when the function is local.
	const std::vector<CodeFixup>& fixups = image_.code_fixups();
	size_t r = 0;
	for (const CodeFixup& fixup : fixups)
	{
		while (r < ranges_.size() && fixup.offset >= ranges_[r].end)
			++r;
		if (r == ranges_.size() || fixup.offset < ranges_[r].start)
			throw InternalError("code reference outside every function");
		const CodeRange& range = ranges_[r];
		if (range.dropped)
			continue;
		object::Relocation relocation;
		relocation.offset = range.base + (fixup.offset - range.start);
		relocation.symbol = object_symbol(fixup.target);
		if (target_model::is_i386(image_.target))
		{
			switch (fixup.kind)
			{
			case FixupKind::I386Got:
				relocation.type = object::R_I386_GOT;
				break;
			case FixupKind::I386GotPc:
				relocation.type = object::R_I386_GOTPC;
				break;
			case FixupKind::Address:
			case FixupKind::SignedAddress:
				relocation.type = fixup.absolute ? object::x86_absolute_relocation(fixup.end)
					: fixup.branch               ? object::R_X86_64_PLT32
												 : object::R_X86_64_PC32;
				break;
			default:
				throw BackendError("unsupported i386 code relocation");
			}
			relocation.addend = fixup.absolute ? fixup.addend : fixup.addend - fixup.end;
		}
		else if (fixup.absolute)
		{
			relocation.type = object::x86_absolute_relocation(fixup.end, fixup.kind == FixupKind::SignedAddress);
			relocation.addend = fixup.addend;
			const object::Symbol& target = out_->symbols[relocation.symbol];
			if (kernel_model_ && relocation.type == object::R_X86_64_32S && target.binding == Binding::Local &&
				target.type == SymbolType::Object && target.section > 0 && target.section < out_->sections.size() &&
				out_->sections[target.section].merge_size == 0 && !out_->sections[target.section].merge_strings)
			{
				// Keep the section and offset visible to object readers that
				// recognize a load from a statically addressed table.
				relocation.addend += static_cast<int64_t>(target.value);
				relocation.symbol = section_symbol(target.section);
			}
		}
		else if (fixup.kind == FixupKind::Got)
		{
			// The selector's GOT load of imported data (mov_got). A streamed
			// function selected before the unit defined the global took its
			// GOT entry; when the definition the unit ends up holding is
			// addressed directly (host_symbol_access on the final facts), the
			// load becomes the lea of its address, as the linker relaxes it
			// (psABI B.2: REX.W 8B /r -> 8D /r, same bytes otherwise), so the
			// object does not depend on where the unit defined it.
			relocation.type = object::R_X86_64_REX_GOTPCRELX;
			relocation.addend = static_cast<int64_t>(fixup.addend) - fixup.end;
			std::vector<uint8_t>& bytes = out_->sections[range.section].bytes;
			const uint64_t at = relocation.offset;
			if (fixup.addend == 0 && fixup.target < Image::kLocalSymbols &&
				placement_[slot(fixup.target)].section != 0 && !nonlocal_function(fixup.target) &&
				host_symbol_access(program_, fixup.target, position_independent_, kernel_model_) ==
					SymbolAccess::Direct &&
				at >= 3 && (bytes[at - 3] & 0xf8) == 0x48 && bytes[at - 2] == 0x8b && (bytes[at - 1] & 0xc7) == 0x05)
			{
				bytes[at - 2] = 0x8d;
				relocation.type = object::R_X86_64_PC32;
			}
		}
		else if (fixup.kind == FixupKind::Tlv)
		{
			relocation.type = object::R_MACHO_TLV;
			relocation.addend = static_cast<int64_t>(fixup.addend) - fixup.end;
		}
		else if (fixup.kind == FixupKind::TpOff)
		{
			relocation.type = object::R_X86_64_TPOFF32;
			relocation.addend = fixup.addend;
		}
		else if (fixup.kind == FixupKind::GotTpOff)
		{
			relocation.type = object::R_X86_64_GOTTPOFF;
			relocation.addend = static_cast<int64_t>(fixup.addend) - fixup.end;
		}
		else
		{
			relocation.type = fixup.branch ? object::R_X86_64_PLT32 : object::R_X86_64_PC32;
			relocation.addend = static_cast<int64_t>(fixup.addend) - fixup.end;
			if (!fixup.branch && eh_model_ == EhModel::Host && !kernel_model_ && nonlocal_function(fixup.target))
			{
				std::vector<uint8_t>& bytes = out_->sections[range.section].bytes;
				const uint64_t at = relocation.offset;
				// REX.W 8D /r with a RIP-relative ModRM (mod 00, r/m 101).
				if (at < 3 || (bytes[at - 3] & 0xf8) != 0x48 || bytes[at - 2] != 0x8d ||
					(bytes[at - 1] & 0xc7) != 0x05 || fixup.addend != 0)
					throw InternalError("a non-local function's address outside a lea");
				bytes[at - 2] = 0x8b;
				relocation.type = object::R_X86_64_REX_GOTPCRELX;
			}
		}
		out_->sections[range.section].relocations.push_back(relocation);
	}
	for (const PendingRelocation& pending : pending_)
	{
		object::Relocation relocation;
		relocation.offset = pending.offset;
		relocation.type = pending.type;
		relocation.symbol = object_symbol(pending.target);
		relocation.addend = pending.addend;
		out_->sections[pending.section].relocations.push_back(relocation);
	}
}

void ObjectCompiler::add_groups()
{
	// A group exporting aliases is a bundle. A foreign compiler may emit
	// only its primary name under that name's COMDAT key; selecting such
	// a group must not discard this bundle's additional ABI entry names.
	// Index the exported names once, then key each bundle by its entire
	// sorted export set. Different sets can coexist, while equal bundles
	// still coalesce, independently of their chosen implementation name.
	std::vector<std::vector<uint32_t>> exports(out_->sections.size());
	std::vector<uint8_t> grouped(out_->sections.size(), 0);
	for (uint32_t symbol : grouped_)
		grouped[placement_[slot(symbol)].section] = 1;
	for (uint32_t k = 0; k < out_->symbols.size(); ++k)
	{
		const object::Symbol& symbol = out_->symbols[k];
		if (symbol.section < grouped.size() && grouped[symbol.section] && symbol.binding != Binding::Local)
			exports[symbol.section].push_back(k);
	}
	for (const uint32_t symbol : grouped_)
	{
		object::Group group;
		group.signature = object_symbol(symbol);
		std::vector<uint32_t>& names = exports[placement_[slot(symbol)].section];
		if (image_.target == Target::Linux && names.size() > 1)
		{
			std::sort(names.begin(), names.end(),
				[&](uint32_t a, uint32_t b) { return std::strcmp(out_->symbol_name(a), out_->symbol_name(b)) < 0; });
			std::string key = "__cppgm_comdat_exports.";
			for (uint32_t name : names)
			{
				const char* text = out_->symbol_name(name);
				key += std::to_string(std::strlen(text));
				key += ':';
				key += text;
			}
			object::Symbol signature = out_->symbols[group.signature];
			signature.name = out_->add_string(key);
			signature.size = 0;
			signature.binding = Binding::Local;
			signature.type = object::SymbolType::None;
			group.signature = out_->add_symbol(signature);
		}
		group.sections.push_back(placement_[slot(symbol)].section);
		out_->sections[placement_[slot(symbol)].section].group = static_cast<uint32_t>(out_->groups.size());
		out_->groups.push_back(std::move(group));
	}
	// Host EH: a COMDAT function's LSDA section joins its group (members
	// pair in group order: grouped_ is in placement order).
	size_t g = 0;
	for (const std::pair<uint32_t, uint32_t>& member : group_members_)
	{
		while (g < grouped_.size() && grouped_[g] != member.first)
			++g;
		if (g == grouped_.size())
			throw InternalError("an LSDA of a function without its group");
		out_->groups[g].sections.push_back(member.second);
		out_->sections[member.second].group = static_cast<uint32_t>(g);
	}
	for (const Cell& c : cells_)
		if (c.shared)
		{
			object::Group group;
			group.signature = c.symbol;
			group.sections.push_back(c.section);
			out_->sections[c.section].group = static_cast<uint32_t>(out_->groups.size());
			out_->groups.push_back(std::move(group));
		}
}

void ObjectCompiler::place_debug()
{
	if (!debug_)
		return;
	std::vector<uint32_t> symbols(program_.symbols.size(), lowir::kNoId);
	for (const CodeRange& range : ranges_)
		if (!range.dropped && range.symbol < symbols.size())
			symbols[range.symbol] = object_symbol(range.symbol);
	debug_->write(*out_, program_, symbols);
}

void ObjectCompiler::finish(ObjectFile& out)
{
	out_ = &out;
	out.architecture = target_model::describe(image_.target).architecture;
	out.assembly_text = assembly_text_;
	emit_remaining();
	prune_functions();
	if (image_.target == Target::MacOS && eh_model_ == EhModel::Host)
	{
		bool needed = false;
		for (const CodeFixup& fixup : image_.code_fixups())
			needed = needed || fixup.kind == FixupKind::Tlv;
		if (needed)
		{
			UnwindFacts facts;
			emit_tlv_lookup(image_, runtime_.tlv_lookup, facts);
			ranges_.push_back(CodeRange{
				runtime_.tlv_lookup, image_.symbol(runtime_.tlv_lookup).offset, image_.text().size(), 0, 0, false });
			record_unwind(static_cast<uint32_t>(ranges_.size() - 1), false, &facts);
		}
	}
	place_text();
	place_globals();
	place_constants();
	place_startup();
	place_unwind();
	add_symbols();
	add_relocations();
	add_unwind_relocations();
	add_groups();
	place_debug();
	if (program_.assembly && (!program_.assembly->globals.empty() || !program_.assembly->functions.empty()))
		emit_assembly_items(out, program_, image_.target, object_symbol_, selector_.assembly_environment(), code16gcc_);
	if (program_.assembly && !program_.assembly->functions.empty())
		add_aliases();
	place_inline_modules();
    // Read only an already placed actual Program symbol identity. Calling
    // object_symbol() here could create a missing symbol, which is not proof.
    if(stats_.selected_caller_abi.observed()&&stats_.program_caller_abi.layout.observed()) {
        const auto symbol=stats_.program_caller_abi.layout.symbol;
        if(symbol<program_.symbols.size()&&symbol<object_symbol_.size()&&object_symbol_[symbol])
            stats_.program_layout_object_symbol=object_symbol_[symbol];
    }
    // Bind by emission index before pruning. A synthesized or missing range
    // cannot shift the ABI transcript onto another retained function.
    if(stats_.strict_machine&&strict_transfers_.size()!=ranges_.size())
        throw BackendError("native Strict emitted range lacks final MIR transfer plan");
    if((stats_.parser_abi||stats_.parser_forward)&&(ranges_.size()!=(stats_.parser_abi?7u:1u)||
       !stats_.pruned_machine_symbols.empty()||!stats_.retained_machine_ranges.empty()))
        throw BackendError("Strict parser must own every emitted range exactly once");
    if(stats_.arithmetic_abi&&(stats_.arithmetic_abi->functions.size()!=ranges_.size()||
       !stats_.pruned_machine_symbols.empty()||!stats_.retained_machine_ranges.empty()))
        throw BackendError("Strict arithmetic must own every emitted range exactly once");
    for(std::size_t i=0;i<ranges_.size();++i) {
        const auto& range=ranges_[i];
        if(stats_.strict_machine&&strict_transfers_[i].owner!=range.symbol)
            throw BackendError("native Strict emitted range and final MIR owner differ");
        if(range.dropped) {
            if(stats_.parser_abi||stats_.parser_forward)throw BackendError("Strict parser cannot drop checked owners");
            if(stats_.arithmetic_abi)throw BackendError("Strict arithmetic cannot drop checked owners");
            if(stats_.strict_machine||stats_.selected_caller_abi.observed()) stats_.pruned_machine_symbols.push_back(range.symbol);
            continue;
        }
        ++stats_.retained_functions;
        if(stats_.strict_machine||stats_.selected_caller_abi.observed())
            stats_.retained_machine_ranges.push_back({range.symbol,object_symbol(range.symbol),
                range.section,range.base,range.end-range.start});
        if(stats_.strict_machine) {
            auto& plan=strict_transfers_[i];
            for(auto& call:plan.calls) {
                // A missing fixup must not be repaired by creating a symbol.
                if(call.target>=program_.symbols.size()||call.target>=object_symbol_.size()||
                   !object_symbol_[call.target])
                    throw BackendError("native Strict final MIR target lacks placed object identity");
                call.object_symbol=object_symbol_[call.target];
            }
            stats_.retained_machine_ranges.back().transfers=std::move(plan);
        }
    }
    if(stats_.parser_forward&&!BindNativeStrictParserForward(program_,out,object_symbol_,
                                                              stats_.retained_machine_ranges,*stats_.parser_forward))
        throw BackendError("Strict parser forwarder lost its unique strong target or caller");
    if(stats_.parser_abi&&!BindNativeStrictParserMachine(program_,out,object_symbol_,
                                                         stats_.retained_machine_ranges,*stats_.parser_abi)) {
        throw BackendError("Strict parser placement differs from selected roles and direct edges");
    }
	stats_.sections = out.sections.size() - 1;
	stats_.symbols = out.symbols.size() - 1;
	for (const object::Section& section : out.sections)
		stats_.relocations += section.relocations.size();
}

ObjectBuilder::ObjectBuilder(lowir::Program& program, ObjectStats& stats, EhModel eh_model, int optimization_level,
	bool position_independent, Target target, bool red_zone, bool function_sections, X86CodeOptions code_options,
	cxc::gpu_compile::Device compile_device)
	: compiler_(new ObjectCompiler(program, stats, eh_model, optimization_level, position_independent, target, red_zone,
		  function_sections, code_options, compile_device))
{}

ObjectBuilder::~ObjectBuilder()
{
	delete compiler_;
}

void ObjectBuilder::append(const lowir::Program& program, lowir::SymbolId function)
{
	(void)program;
	compiler_->function(function);
}

void ObjectBuilder::finish(object::ObjectFile& out)
{
	compiler_->finish(out);
}

namespace {

// The literal of an i64 integer operand.
bool literal_offset(const lowir::FunctionBody& body, lowir::Value v, int64_t& out)
{
	if (!v.is(lowir::ValueKind::Integer))
		return false;
	out = static_cast<int64_t>(body.literals[v.index].low);
	return true;
}

// The definition of temporary `v` in `body`, or null.
const lowir::Instruction* defined(const lowir::FunctionBody& body, lowir::Value v)
{
	if (!v.is(lowir::ValueKind::Temp) || v.index >= body.temps.size() || body.temps[v.index].def == lowir::kNoId)
		return nullptr;
	return &body.instructions[body.temps[v.index].def];
}

// The jump thunk `symbol`'s body states (FunctionLowering::lower_thunk
// without a result adjustment): one block of `index i8 this, adjustment`
// (then `load ptr`, `index i8 _, vcall`, `load i64`, `index i8 this', _`;
// a virtual thunk without a fixed part starts at `load ptr this`), a call
// of the target passing every parameter in place with `this` adjusted, and
// the return of its result.
bool thunk_body(const lowir::Program& program, lowir::SymbolId symbol, lowir::JumpThunk& out)
{
	const lowir::FunctionBody& body = *program.functions[program.symbols[symbol].detail].body;
	if (body.layout.size() != 1)
		return false;
	const lowir::Block& block = body.blocks[body.layout[0]];
	const lowir::Instruction* call = nullptr;
	const lowir::Instruction* ret = nullptr;
	for (lowir::InstId i = block.first; i != lowir::kNoId; i = body.instructions[i].next)
	{
		const lowir::Instruction& inst = body.instructions[i];
		if (inst.op == lowir::Opcode::Call)
		{
			if (call != nullptr)
				return false;
			call = &inst;
		}
		else if (inst.op == lowir::Opcode::Return)
			ret = &inst;
		else if (inst.op != lowir::Opcode::Index && inst.op != lowir::Opcode::Load)
			return false;
	}
	if (call == nullptr || ret == nullptr || !call->ops[0].is(lowir::ValueKind::Symbol) ||
		call->extra_count != body.parameter_count ||
		!(ret->ops[0].is(lowir::ValueKind::None) ||
			(call->result != lowir::kNoId && ret->ops[0] == lowir::Value::temp(call->result))))
		return false;
	out = lowir::JumpThunk{ symbol, call->ops[0].index, lowir::kNoId, 0, 0 };
	for (uint32_t k = 0; k < call->extra_count; ++k)
	{
		const lowir::Value argument = body.operands[call->extra_first + k];
		if (argument == lowir::Value::temp(k))
			continue;
		if (out.this_index != lowir::kNoId || k > 1)
			return false;
		out.this_index = k;
		// [index i8 (index i8 this, a), (load i64 (index i8 (load ptr (index i8 this, a)), vcall))]
		const lowir::Instruction* outer = defined(body, argument);
		if (outer == nullptr || outer->op != lowir::Opcode::Index)
			return false;
		const lowir::Instruction* fixed = outer;
		if (!outer->ops[1].is(lowir::ValueKind::Integer))
		{
			const lowir::Instruction* offset = defined(body, outer->ops[1]);
			const lowir::Instruction* row = offset != nullptr && offset->op == lowir::Opcode::Load
				? defined(body, offset->ops[0])
				: nullptr;
			const lowir::Instruction* table = row != nullptr && row->op == lowir::Opcode::Index
				? defined(body, row->ops[0])
				: nullptr;
			fixed = defined(body, outer->ops[0]);
			if (table == nullptr || table->op != lowir::Opcode::Load || !(table->ops[0] == outer->ops[0]) ||
				!literal_offset(body, row->ops[1], out.vcall_offset) || out.vcall_offset == 0)
				return false;
			if (outer->ops[0] == lowir::Value::temp(k))
				continue;
		}
		if (fixed == nullptr || fixed->op != lowir::Opcode::Index || !(fixed->ops[0] == lowir::Value::temp(k)) ||
			!literal_offset(body, fixed->ops[1], out.adjustment))
			return false;
	}
	return out.this_index != lowir::kNoId;
}

} // namespace

void recover_jump_thunks(lowir::Program& program, EhModel eh_model)
{
	if (!program.jump_thunks.empty())
		return;
	for (lowir::SymbolId symbol : program.order)
	{
		const lowir::Symbol& s = program.symbols[symbol];
		if (s.kind != lowir::SymbolKind::FunctionDefinition || s.metadata.object == 0)
			continue;
		const char* object = program.spelling(s.metadata.object);
		if (std::strncmp(object, "_ZTh", 4) != 0 && std::strncmp(object, "_ZTv", 4) != 0)
			continue;
		const lowir::Signature& signature = program.signatures[program.functions[s.detail].signature];
		if (eh_model != EhModel::Host && signature.boundary.arity != ir_model::CAM_VARIADIC)
			continue;
		lowir::JumpThunk thunk;
		if (thunk_body(program, symbol, thunk))
			program.jump_thunks.push_back(thunk);
	}
}

#include "native/object/native_strict_parser_export.inc"

bool compile_object(lowir::Program& program, object::ObjectFile& out, std::string& error, ObjectStats* stats,
	EhModel eh_model, int optimization_level, bool position_independent, Target target, bool red_zone,
	bool function_sections, X86CodeOptions code_options, cxc::gpu_compile::Device compile_device)
{
	const auto architecture = target_model::describe(target).architecture;
	if ((architecture != target_model::Architecture::X86_64 && architecture != target_model::Architecture::I386) ||
		target_model::describe(program.target).architecture != architecture)
	{
		error = "x86 object emission requires an x86 target and layout";
		return false;
	}
	ObjectStats local;
	try
	{
		ObjectBuilder builder(program, stats != nullptr ? *stats : local, eh_model, optimization_level,
			position_independent, target, red_zone, function_sections, code_options, compile_device);
		builder.finish(out);
	}
	catch (const BackendError& e)
	{
		// LowIR outside the native subset; an InternalError (a compiler
		// bug, not an error of the program) leaves for the tool to report.
		error = e.what();
		return false;
	}
	return true;
}

} // namespace native
