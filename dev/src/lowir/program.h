#pragma once

#include <cstdint>
#include <memory>
#include "support/data_item_offset_cache.h"
#include <vector>

#include "ir_symbol_model.h"
#include "lowir/instruction.h"
#include "lowir/debug_info.h"
#include "lowir/local_kinds.h"
#include "lowir/name_table.h"
#include "lowir/types.h"
#include "support/memory/arena.h"
#include "target_model.h"

// The typed LowIR program model (lowir.md). Producers construct it directly
// (FunctionBuilder, lowir/builder.h); the text reader and writer are adapters
// for the explicit `lowir` tool. Entities are dense ids into vectors owned by
// the program or by one function body, and names are interned NameIds, so
// cross references never go through spellings.
namespace lowir {

struct AssemblyModule;

// ---------------------------------------------------------------------------
// Function bodies

// Temporaries are single-definition values. The first parameter_count
// temporaries of a body are its parameters (def == kNoId); the others are
// defined by the instruction `def` (kNoId while only forward referenced).
// A temporary's name is its spelling, unless it is an inlined copy
// (TempKind::Inlined, lowir/local_kinds.h), whose printed name derives
// from it.
struct Temp
{
	NameId name;
	Type type;
	InstId def;
	TempKind kind;
};

// A slot's name; or, for a kind other than Plain, what its generated name
// derives from: the source name a shadow, range-for variable or inlined
// copy shares (`name`), an unnamed parameter's position (`index`).
// C library functions the optimizer understands.
enum class MathFunction : uint8_t
{
	None,
	Fabs, // fabs, fabsf
	Abs,  // abs, labs, llabs
	Pow,  // pow, powf
	Sqrt, // sqrt, sqrtf
	Sin,  // sin, sinf
	Cos   // cos, cosf
};

// Hosted C non-local control functions. Other return-twice services need
// conservative frame/inlining treatment but do not use the setjmp ABI.
enum class NonlocalFunction : uint8_t
{
	None,
	Setjmp,
	Longjmp,
	ReturnsTwice
};

// Instructions of a block form a list through Instruction::next. A block
// of a kind other than Plain prints its kind's name (an inlined copy's
// derives from the name of the block it copies).
struct Block
{
	NameId name;
	InstId first;
	InstId last;
	BlockKind kind;
};

// The spelling a temporary, block or slot has of its own: 0 for one of a
// presentation kind, whose name (if any) is only what its printed name
// derives from.
inline NameId own_name(const Temp& temp)
{
	return temp.kind == TempKind::Plain ? temp.name : 0;
}
inline NameId own_name(const Block& block)
{
	return block.kind == BlockKind::Plain ? block.name : 0;
}
inline NameId own_name(const Slot& slot)
{
	return slot.kind == SlotKind::Plain ? slot.name : 0;
}

// Per-argument ABI facts, ordered by instruction id. Native object classes
// describe a call's unnamed object argument or a va_arg result. A scalar
// argument type preserves the passed view when optimizations replace a
// typed value with an untyped literal. A shape describes an object before
// target ABI classification. Copy these facts with their instruction.
struct ArgumentFacts
{
	ArgumentFacts(InstId call, uint32_t argument, uint8_t classes, TypeKind type = TypeKind::Void)
		: call(call), argument(argument), classes(classes), kind(static_cast<uint8_t>(type)), count(0)
	{}
	ArgumentFacts(InstId call, uint32_t argument, uint8_t classes, ir_model::AggregateShape shape)
		: call(call), argument(argument), classes(classes), kind(0x80 | static_cast<uint8_t>(shape.element)),
		  count(shape.count)
	{}
	TypeKind type() const { return (kind & 0x80) != 0 ? TypeKind::Void : static_cast<TypeKind>(kind); }
	ir_model::AggregateShape shape() const
	{
		ir_model::AggregateShape result;
		if ((kind & 0x80) != 0)
		{
			result.element = static_cast<ir_model::AggregateElement>(kind & 0x7f);
			result.count = count;
		}
		return result;
	}
	InstId call;
	uint32_t argument;
	uint8_t classes;
	uint8_t kind;
	uint16_t count;
};

// The body of a function definition. `layout` is the block order; blocks
// may be created before they are placed. Operand lists longer than an
// instruction's inline operands live in `operands`, literals in `literals`,
// debug locations in `locations`.
struct CodeLabel
{
	SymbolId symbol;
	BlockId block;
};

struct FunctionBody
{
	uint32_t parameter_count = 0;
	uint8_t construction_state = 0; // batched body: untouched, open, committed
	uint8_t pointer_bytes = 8;
	Type pointer_type() const { return Type::pointer(pointer_bytes); }
	std::vector<Temp> temps;
	std::vector<Slot> slots;
	std::vector<Block> blocks;
	std::vector<BlockId> layout;
	std::vector<Instruction> instructions;
	std::vector<Value> operands;
	std::vector<Literal> literals;
	std::vector<DebugLocation> locations;
	std::vector<ArgumentFacts> argument_facts;
	// Named code addresses. Their blocks have no phis: every indirect
	// incoming edge must agree on the same machine state.
	std::vector<CodeLabel> code_labels;

	DebugLocation location_of(const Instruction& inst) const
	{
		return inst.location == 0 ? DebugLocation{ 0, 0, 0 } : locations[inst.location - 1];
	}
};

// ---------------------------------------------------------------------------
// Signatures and symbols

// `classes=` on a parameter, a variadic argument or a va_arg result and
// `result_classes=` on a boundary, as `obj<bytes x align>` carries no
// field types: the x86-64 psABI classification (3.2.3) of a direct object
// (or of an i128 holding a member function pointer's pair, or a v128),
// which the lowering states from the class's layout and a call boundary
// follows: ObjectClassBits and EightbyteClass of ir_symbol_model.h.

// The named-value metadata (role, linkage, binding, storage and the
// SymbolFlag bits) is the scaffold's record; the names are interned.
struct SymbolMetadata : ir_model::SymbolFacts
{
	NameId object = 0;
	NameId section = 0;
	SymbolId tls_for = kNoId;
};

enum class SymbolKind : uint8_t
{
	// Referenced but not (yet) declared or defined.
	Unresolved,
	GlobalDeclaration,
	FunctionDeclaration,
	GlobalDefinition,
	FunctionDefinition
};

inline bool is_function_kind(SymbolKind kind)
{
	return kind == SymbolKind::FunctionDeclaration || kind == SymbolKind::FunctionDefinition;
}
inline bool is_global_kind(SymbolKind kind)
{
	return kind == SymbolKind::GlobalDeclaration || kind == SymbolKind::GlobalDefinition;
}

// The LowIR text lists symbols one kind at a time in this order, each kind
// in program order.
const SymbolKind kWrittenSymbolKinds[] = { SymbolKind::GlobalDeclaration, SymbolKind::FunctionDeclaration,
	SymbolKind::GlobalDefinition, SymbolKind::FunctionDefinition };

struct Symbol
{
	NameId name;
	SymbolKind kind;
	// Index into Program::globals or Program::functions.
	uint32_t detail;
	SymbolMetadata metadata;
};

// GlobalInit and DataItemKind are lowir_model.h's.
struct DataItem
{
	DataItemKind kind;
	Type type;
	Constant constant;
	SymbolId address;
	// The address addend or the byte count of `zero`.
	int64_t amount;

	bool has_address() const { return kind == DataItemKind::Address || kind == DataItemKind::UnalignedAddress; }
	uint64_t placement_alignment(Type storage) const
	{
		return kind == DataItemKind::UnalignedAddress || kind == DataItemKind::Zero ? 1 : data_alignment(storage);
	}
};

struct Global
{
	// A scalar global's type; a structured global's storage type when it
	// states one (an object type: its minimum alignment and span).
	bool typed;
	Type type;
	GlobalInit init;
	Constant constant;
	SymbolId address;
	int64_t addend;
	uint32_t first_item;
	uint32_t item_count;
};

struct Function
{
	// kNoId only for an address-only declaration, never a definition.
	SignatureId signature;
	DebugLocation location;
	std::unique_ptr<FunctionBody> body; // null for a declaration
};

struct ObjectAlias
{
	NameId object;
	SymbolId target;
};

// Explicit host imports and public export names. The function symbol owns
// the complete ABI signature; its linking name is a separate identity.
struct FunctionBinding
{
	SymbolId symbol;
	NameId module; // imports only; 0 is the empty module name
	NameId name;   // 0 is a valid empty field name
	bool imported;
};

// Two ABI entries of one source function with equivalent behavior and no
// required distinct address identity. Each keeps its object name and binding;
// a consumer may ignore the proof, share code, or forward to the target.
struct EquivalentEntry
{
	SymbolId symbol;
	SymbolId target;
};

// ---------------------------------------------------------------------------
// Program

// One LowIR unit. Symbols are created on first reference, so a use may
// precede the declaration or definition (in a later input file, for
// example); `order` records declarations and definitions as they are made,
// the presentation order within each top-level phase.
// A jump thunk (Program::jump_thunks): `this` (parameter `this_index`)
// moved by `adjustment`, then, when `vcall_offset` is nonzero, by the
// value at that offset from the address point of the table it then
// points to (Itanium 2.5.3's virtual adjustment), and a jump to `target`.
struct JumpThunk
{
	SymbolId symbol;
	SymbolId target;
	uint32_t this_index;
	int64_t adjustment;
	int64_t vcall_offset;
};

// A definition's writes visible to its caller are confined to bytes
// [0, bytes) of one incoming pointer. No statement about reads, capture,
// aliasing or non-memory effects; bytes == 0 means no bounded proof.
struct FunctionWrites
{
	uint32_t parameter = kNoId;
	uint64_t bytes = 0;
};

struct Program
{
	Program();
	~Program();
	target_model::Target target = target_model::Target::Linux;
	bool explicit_target = false;
	bool deferred_constant_probes = false;
	ExceptionAbi exception_abi = ExceptionAbi::Opaque;
	Type pointer_type() const { return Type::pointer(target_model::data_layout(target).pointer_bytes); }
	Type wasm_page_type() const
	{
		return Type::scalar(target == target_model::Target::Wasm64 ? TypeKind::I64 : TypeKind::U32);
	}

	Program(const Program&) = delete;
	Program& operator=(const Program&) = delete;

	// The symbol named `name`, created Unresolved if new.
	SymbolId symbol_for(NameId name);
	// kNoId if no symbol has the name.
	SymbolId find_symbol(NameId name) const { return name < symbol_by_name.size() ? symbol_by_name[name] : kNoId; }

	// Give an Unresolved symbol its declaration or definition. The caller
	// checks that the symbol is Unresolved.
	void declare_global(SymbolId symbol, SymbolKind kind, const Global& global);
	void declare_function(SymbolId symbol, SymbolKind kind, SignatureId signature);

	SignatureId add_signature(const Signature& signature);
	// Calling-ABI equality for valid function symbols; parameter names and
	// inferred effect/alias promises do not change the calling convention.
	bool same_entry_abi(SymbolId first, SymbolId second) const;
	// The same physical call ABI comparison for an explicit call-site signature
	// and a resolved function signature. Semantic effect promises are separate.
	bool same_signature_abi(SignatureId first, SignatureId second) const;
	const Parameter* parameters_of(const Signature& signature) const
	{
		return parameters.data() + signature.first_parameter;
	}

	const char* spelling(NameId name) const { return names.spelling(name); }

	// The boundary a call crosses: its explicit signature, else a direct
	// callee's (an Unresolved callee's forward boundary, if a producer
	// stated one); null for an indirect call without a signature.
	const Signature* call_boundary(const Instruction& call) const;
	// Per symbol: a defined function the optimizer proved writes no memory
	// its callers can see (empty until then, and never written out).
	std::vector<uint8_t> read_only_functions;
	// Derived from typed definitions, like read_only_functions; not written
	// out. Calls still write memory, but may invalidate a known byte range.
	std::vector<FunctionWrites> function_writes;
	// Per symbol: bit k is set when no copy of pointer parameter k (k < 64)
	// of a defined function outlives a call: the function reads and writes
	// through the address, compares it, and passes it on only to parameters
	// that do not keep it either. Derived like read_only_functions; not
	// written out.
	std::vector<uint64_t> unkept_parameters;
	// Per symbol: a declaration of an allocation function; empty until the
	// optimizer looks the names up once.
	std::vector<uint8_t> allocation_functions;
	// The boundary of a function referenced before it is declared or
	// defined (a producer streaming definitions to a back end states it:
	// the declaration or definition that follows has the same).
	void set_forward_boundary(SymbolId symbol, SignatureId signature);
	SignatureId forward_boundary(SymbolId symbol) const
	{
		return symbol < forward_boundaries.size() ? forward_boundaries[symbol] : kNoId;
	}
	// The binding and storage of the declaration that follows for a global
	// referenced before it is declared or defined, as a streaming producer
	// states them (the unit's definition, if one follows, supersedes them),
	// and whether the unit defines it; SBM_DEFAULT and GSM_DEFAULT when none
	// were stated.
	void set_forward_global(SymbolId symbol, uint8_t binding, uint8_t storage, bool defined);
	uint8_t forward_binding(SymbolId symbol) const;
	uint8_t forward_storage(SymbolId symbol) const;
	bool forward_defined(SymbolId symbol) const;
	// True if control does not continue past `inst` to the next block: a
	// terminator, or a call whose boundary is return=noreturn. Such a call
	// may end a block, but unlike a terminator it may also be followed by
	// (unreachable) instructions.
	bool may_end_block(const Instruction& inst) const;
	// True if `inst` is a direct call of a function stated cold=yes (GNU
	// cold).
	bool cold_call(const Instruction& inst) const;
	// True if `inst` is a call the static estimates take to be rarely
	// reached: a return=noreturn call or a cold call.
	bool rare_call(const Instruction& inst) const;
	// Whether `symbol` computes strlen (C 7.24.6.3, C++11 21.7): the
	// compiler's builtin (object=cppgm_builtin_strlen) or the C library's
	// strlen (a reserved name, C++11 17.6.4.3.2). Callers check the call's
	// shape.
	bool strlen_function(SymbolId symbol) const;
	// Whether `symbol` is the compiler's builtin memcpy
	// (object=cppgm_builtin_memcpy).
	bool builtin_memcpy(SymbolId symbol) const;
	// Whether `symbol` is memset or memcpy (C 7.24.6.1, 7.24.2.1): the
	// compiler's builtin or the C library's (reserved names).
	bool memset_function(SymbolId symbol) const;
	bool memcpy_function(SymbolId symbol) const;
	bool memmove_function(SymbolId symbol) const;
	bool memcmp_function(SymbolId symbol) const; // C 7.24.4.1
	// The C library math function `symbol` declares (not defines).
	MathFunction math_function(SymbolId symbol) const;
	MathFunction declared_math_function(SymbolId symbol, const SymbolMetadata& metadata) const;
	NonlocalFunction nonlocal_function(SymbolId symbol) const;
	// Whether `symbol` is the runtime's trap (`object=cppgm_builtin_trap`,
	// __builtin_trap), which the back end encodes as a trap instruction.
	bool trap_function(SymbolId symbol) const;
	// ELF C definitions named only by literal assembly text use `used`.
	bool literal_assembly_root(SymbolId symbol) const;
	// Whether ELF visibility binds a reference within this link.
	bool has_local_elf_visibility(SymbolId symbol) const;

	std::unique_ptr<DebugInfo> debug;
	std::unique_ptr<AssemblyModule> assembly;
	Arena arena;
	NameTable names;
	std::vector<Symbol> symbols;
	std::vector<SymbolId> symbol_by_name;
	std::vector<SymbolId> order;
	std::vector<Global> globals;
	std::vector<DataItem> data_items;
	// Sparse byte positions for large immutable initializer spans, keyed by
	// first item and item count. Built only when the optimizer reads a span.
	mutable DataItemOffsetCache data_item_offsets;
	std::vector<Function> functions;
	std::vector<Signature> signatures;
	std::vector<Parameter> parameters;
	std::vector<ObjectAlias> aliases;
	std::vector<FunctionBinding> function_bindings;
	std::vector<EquivalentEntry> equivalent_entries;
	std::vector<SignatureId> forward_boundaries;
	std::vector<uint8_t> forward_globals;
	// Object mode, not in the LowIR text: thunks the object back end emits
	// as `this` adjusted in its register and a jump to the target, so the
	// arguments past a variadic function's fixed ones stay where the caller
	// put them (Itanium 5.1.4.2's thunks as GCC emits them). The body each
	// still has (a forwarding call) states the same adjustment for any
	// other reader of the program.
	std::vector<JumpThunk> jump_thunks;
};

// Puts the program's order in the written one (kWrittenSymbolKinds), which
// a program read from its LowIR text has, so a consumer that follows the
// order gives the same output from the text as from the program.
void order_as_written(Program& program);

// Numbers a body's temporaries as its definitions come: the parameters,
// then the results in layout order (as the optimizer leaves a body,
// opt::compact_body). A reader numbers a temporary where the text first
// names it, which is before its definition for a phi's operand along a
// back edge; numbered so, a program read from its text has the ids it had.
void number_temps_as_defined(FunctionBody& body);

// A consumer of function definitions as a producer completes them (in
// order); the producer releases each body after the append. A consumer
// that selects code (`needs_boundaries`) is given every direct callee's
// boundary first (Program::set_forward_boundary).
class DefinitionSink
{
public:
	virtual ~DefinitionSink() {}
	virtual void append(const Program& program, SymbolId function) = 0;
	// The definitions' final order, by append index, if not that of the
	// appends (the LowIR view's presentation order; an object's layout keeps
	// its appends' order and is never asked).
	virtual void reorder(const std::vector<uint32_t>& appends) { (void)appends; }
	virtual bool needs_boundaries() const { return false; }
	// Whether it reads Program::jump_thunks (an object back end): a jump
	// thunk then needs no body; another consumer is given the body.
	virtual bool reads_jump_thunks() const { return false; }
};

// Resolve typed alias declarations to definitions; preserve their distinct
// object names and bindings. An empty canonical table means source identities.
// Returns a conflicting/cyclic alias declaration, or kNoId.
SymbolId object_alias_targets(
	const Program& program, const std::vector<SymbolId>& canonical, std::vector<SymbolId>& targets);

} // namespace lowir
