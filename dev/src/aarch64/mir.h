#pragma once

#include "aarch64/opcodes.h"
#include "aarch64/link.h"
#include "lowir/program.h"
#include "machine/exception_layout.h"
#include "native/object/object_file.h"

namespace native {
class AssemblyEnvironment;
struct InlineAssemblyModule;
}
namespace lowir {
struct AssemblyGlobal;
}
namespace assembly {
struct SymbolUse;
}

namespace aarch64 {

// Registers and immediates remain separate until block placement.
enum class Op : uint32_t
{
#define A64_OPCODE(name, bits) name = bits,
	CPPGM_AARCH64_OPCODES(A64_OPCODE)
#undef A64_OPCODE
};

enum class Fixup : uint16_t
{
	None,
	Block,
	Resume,
	Assembly,
	Call = Call26,
	Jump = Jump26,
	Page = AdrPrelPage21,
	PageOffset = AddLo12,
	GotPage = aarch64::GotPage,
	GotLoad = GotLo12,
	TlsPage = TlsGotPage,
	TlsGotLoad = TlsGotLo12,
	TlsHi = TlsAddHi12,
	TlsLo = TlsAddLo12,
	TlvPage = DarwinTlvPage,
	TlvLoad = DarwinTlvLo12,
	ByteOffset = Ldst8Lo12,
	HalfOffset = Ldst16Lo12,
	WordOffset = Ldst32Lo12,
	DoubleOffset = Ldst64Lo12,
	QuadOffset = Ldst128Lo12
};

struct Instruction
{
	Op op;
	unsigned rd, rn, rm;
	uint32_t field;
	Fixup fixup;
	bool preserve_fenv;
	uint32_t target;
	int32_t addend;
};

enum class FrameRule
{
	Register,
	Offset,
	Save,
	Restore,
	RememberState,
	RestoreState
};
struct FrameEvent
{
	uint32_t pc;
	FrameRule rule;
	unsigned reg, offset;
};

struct Function
{
	std::vector<FrameEvent> frame_events;
	std::unique_ptr<machine::ExceptionLayout> exceptions;
	std::vector<machine::ExceptionCallSite> sites;
	std::vector<uint32_t> pads;
	bool needs_resume = false;
	void frame_rule(FrameRule rule, unsigned reg = 0, unsigned offset = 0);
	std::vector<Instruction> code;
	struct AssemblyPacket
	{
		std::string listing;
		std::shared_ptr<const native::InlineAssemblyModule> module;
	};
	std::vector<AssemblyPacket> assembly;
	std::vector<lowir::SymbolId> assembly_symbols;
	std::vector<uint32_t> labels;
	uint32_t last_bound = ~0u;
	void emit(Op op, unsigned rd = 0, unsigned rn = 0, unsigned rm = 0, uint32_t field = 0);
	void reference(Op op, Fixup fixup, uint32_t target, unsigned rd = 0, unsigned rn = 0);
	void bind(uint32_t label);
};

struct AssemblyPlacement
{
	std::shared_ptr<const native::InlineAssemblyModule> module;
	uint32_t section;
	uint64_t offset;
};

void prepare_global_assembly(const lowir::Program& program, const lowir::AssemblyGlobal& entry, uint64_t unique,
	std::string& source, std::vector<assembly::SymbolUse>& uses);
void emit_file_assembly(
	const lowir::Program& program, const std::vector<uint32_t>& symbols, native::object::ObjectFile& object);
// An explicit size describes a frameless body emitted outside the selector.
void emit_unwind(const Function& function, uint32_t symbol, uint32_t shared_code_symbol, uint32_t shared_section,
	const std::vector<uint32_t>& symbols, native::object::ObjectFile& object, bool darwin,
	uint64_t actual_code_bytes = uint64_t(-1));
uint32_t external_symbol(native::object::ObjectFile& object, const char* name);
uint32_t add_section_symbol(native::object::ObjectFile& object, uint32_t section);
void dump_function(const Function& function, const lowir::Program& program, const char* name, std::string& dump);

struct BitTest
{
	uint32_t pc, bit;
};
void fold_bit_tests(Function& function, const std::vector<BitTest>& tests);
void remove_instructions(Function& function, const std::vector<uint32_t>& removed);
void insert_instructions(
	Function& function, const std::vector<uint32_t>& places, const std::vector<Instruction>& added);
void relax_branches(Function& function);
void pack_tables(Function& function);
constexpr uint32_t kLeafKept = 0xfcu | (7u << 12);
bool orders_memory(const lowir::FunctionBody& body);
void pair_accesses(Function& function, uint32_t first, std::vector<BitTest>& tests, bool ordered);
void forward_reloads(Function& function, uint32_t first, unsigned base, const std::vector<uint8_t>& homes,
	std::vector<BitTest>& tests, bool thunks);
void share_edge_moves(Function& function, std::vector<BitTest>& tests);
void copy_short_tests(Function& function);
void simplify_branches(Function& function);
void return_directly(Function& function);
void drop_repeated_compares(Function& function);
void conditional_compares(Function& function, const std::vector<uint64_t>& block_frequency);

struct BranchEstimate
{
	uint32_t yes = lowir::kNoId, no = lowir::kNoId;
	uint64_t to_yes = 0, to_no = 0;
};
void orient_branches(Function& function, const std::vector<BranchEstimate>& estimates);

inline unsigned nzcv_satisfying(unsigned condition)
{
	static const unsigned flags[] = { 4, 0, 2, 0, 8, 0, 1, 0, 2, 0, 0, 8, 0, 4 };
	return flags[condition];
}

void place_short_loops(const Function& function, native::object::Section& text);
void encode(const Function& function, const std::vector<uint32_t>& symbols, native::object::ObjectFile& object,
	uint32_t section, uint32_t resume = lowir::kNoId, std::vector<AssemblyPlacement>* placements = nullptr);

} // namespace aarch64
