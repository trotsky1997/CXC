#include "native/link/runtime_library.h"

#include <cstring>
#include <algorithm>

#include "lowir/program.h"
#include "native/image/image.h"
#include "native/link/runtime_support.h"
#include "native/object/object_compiler.h"
#include "native/runtime/runtime.h"
#include "../../../../sdk/runtime/include/cx/native_thread_control_abi.hpp"

namespace native {

const char kInitArrayStart[] = "__cppgm_init_array_start";
const char kInitArrayEnd[] = "__cppgm_init_array_end";
const char kFiniArrayStart[] = "__cppgm_fini_array_start";
const char kFiniArrayEnd[] = "__cppgm_fini_array_end";
const char kEntrySymbol[] = "_start";
const char kTlsTemplateStart[]="__cppgm_tls_template_start";
const char kTlsTemplateEnd[]="__cppgm_tls_template_end";
const char kTlsBlockStart[]="__cppgm_tls_block_start";
const char kTlsThreadPointer[]="__cppgm_tls_thread_pointer";
const char kTlsTemplateAlignment[]="__cppgm_tls_template_alignment";
const char kFinishThreadSymbol[]="__cppgm_finish_thread";

using object::Binding;
using object::ObjectFile;
using object::SectionKind;
using object::SymbolType;

namespace {

// Members encoded directly (machine-level) and the LowIR ones
// (native/link/runtime_support.h) after them.
enum Member : uint8_t
{
	kEntry,       // _start, __cppgm_exit, the exit handler list
	kEhCore,      // the handler stack state and dispatcher
	kSystem,      // __cppgm_mmap, __cppgm_munmap, __cppgm_mremap
	kTerminate,   // std::terminate, __cxa_pure_virtual, abort
	kTypeVtables, // the type_info classes' vtables
	kBuiltins,    // string builtins, by name
	kFundamental, // fundamental types' type information, by name
	kSupport      // + SupportMember
};

const uint32_t kSupportOffset = kSupport;
const uint32_t kMembers = kSupportOffset + kSupportMembers;

struct Provided
{
	const char* name;
	uint32_t member;
};

const char* const kTypeVtableNames[] = {
	"_ZTVN10__cxxabiv117__class_type_infoE",
	"_ZTVN10__cxxabiv120__si_class_type_infoE",
	"_ZTVN10__cxxabiv121__vmi_class_type_infoE",
	"_ZTVN10__cxxabiv123__fundamental_type_infoE",
	"_ZTVN10__cxxabiv119__pointer_type_infoE",
	"_ZTVN10__cxxabiv129__pointer_to_member_type_infoE",
	"_ZTVN10__cxxabiv120__function_type_infoE",
	"_ZTVN10__cxxabiv117__array_type_infoE",
	"_ZTVN10__cxxabiv116__enum_type_infoE",
};
const unsigned kFundamentalVtable = 3;
const unsigned kPointerVtable = 4;

const Provided kProvided[] = {
	{ kEntrySymbol, kEntry },
	{ "__cppgm_exit", kEntry },
	{ "__cppgm_atexit_head", kEntry },
    { "__cppgm_thread_atexit_head", kSupportOffset + kExitHandlers },
    { kFinishThreadSymbol, kSupportOffset + kExitHandlers },
    { "__cppgm_worker_reserve", kSupportOffset + kExitHandlers },
    { "__cppgm_worker_release", kSupportOffset + kExitHandlers },
	{ "__dso_handle", kEntry },
    { "environ", kEntry },
	{ kEhTopSymbol, kEhCore },
	{ kEhPayloadSymbol, kEhCore },
	{ kEhSelectorSymbol, kEhCore },
	{ kEhDispatchSymbol, kEhCore },
	{ kEhUncaughtSymbol, kEhCore },
	{ "__cppgm_mmap", kSystem },
	{ "__cppgm_munmap", kSystem },
	{ "__cppgm_mremap", kSystem },
	{ "_ZSt9terminatev", kTerminate },
	{ "__cxa_pure_virtual", kTerminate },
	{ "__cxa_deleted_virtual", kTerminate },
	{ "abort", kTerminate },
	{ "cppgm_builtin_strlen", kBuiltins },
	{ "cppgm_builtin_memcpy", kBuiltins },
	{ "cppgm_builtin_memmove", kBuiltins },
	{ "cppgm_builtin_memset", kBuiltins },
	{ "cppgm_builtin_memcmp", kBuiltins },
	// The C names freestanding GCC/Clang code calls (their -ffreestanding
	// contract).
	{ "strlen", kBuiltins },
	{ "memcpy", kBuiltins },
	{ "memmove", kBuiltins },
	{ "memset", kBuiltins },
	{ "memcmp", kBuiltins },
	{ "__cxa_thread_atexit_impl", kSupportOffset + kExitHandlers },
};

// Members a member's code refers to.
const uint32_t kDependencies[kMembers][4] = {
	{ kMembers, kMembers, kMembers, kMembers },                          // kEntry
	{ kMembers, kMembers, kMembers, kMembers },                          // kEhCore
	{ kMembers, kMembers, kMembers, kMembers },                          // kSystem
	{ kMembers, kMembers, kMembers, kMembers },                          // kTerminate
	{ kMembers, kMembers, kMembers, kMembers },                          // kTypeVtables
	{ kMembers, kMembers, kMembers, kMembers },                          // kBuiltins
	{ kTypeVtables, kMembers, kMembers, kMembers },                      // kFundamental
	{ kSystem, kTerminate, kMembers, kMembers },                         // kAllocation
	{ kSupportOffset + kAllocation, kEntry, kTerminate, kMembers },      // kExitHandlers
	{ kSupportOffset + kAllocation, kEhCore, kTerminate, kTypeVtables }, // kExceptions
	{ kTypeVtables, kMembers, kMembers, kMembers },                      // kDynamicCast
	{ kSupportOffset + kExceptions, kTypeVtables, kMembers, kMembers },  // kBadCast
	{ kMembers, kMembers, kMembers, kMembers },                          // kWideDivision
	{ kMembers, kMembers, kMembers, kMembers },                          // kFloatConversion
	{ kSupportOffset + kExceptions, kMembers, kMembers, kMembers },     // kUncaughtExceptions
};

// Itanium 5.1.5 builtin types the runtime describes (libsupc++'s set):
// void, wchar_t, bool, the character and integer types, __int128, the
// floating types, nullptr_t, char16_t and char32_t.
bool fundamental_type(const char* code, size_t length)
{
	if (length == 1)
		return std::strchr("vwbcahstijlmxynofde", code[0]) != nullptr;
	return length == 2 && code[0] == 'D' && (code[1] == 'n' || code[1] == 's' || code[1] == 'i');
}

// A fundamental type, or a pointer to one (cv-qualified: K const, V
// volatile, VK both): its pointer qualification flags (Itanium 2.9.5p7)
// and the pointee's code. Returns false for other types.
bool runtime_type(const char* code, unsigned& flags, const char*& pointee, bool& pointer)
{
	const size_t length = std::strlen(code);
	pointer = false;
	flags = 0;
	pointee = code;
	if (fundamental_type(code, length))
		return true;
	if (code[0] != 'P')
		return false;
	pointer = true;
	pointee = code + 1;
	if (*pointee == 'V')
	{
		flags |= 2;
		++pointee;
	}
	if (*pointee == 'K')
	{
		flags |= 1;
		++pointee;
	}
	return fundamental_type(pointee, std::strlen(pointee));
}

// `_ZTI<type>` or `_ZTS<type>` of a runtime type: its type code.
const char* runtime_type_name(const char* name, bool& information)
{
	if (std::strncmp(name, "_ZTI", 4) != 0 && std::strncmp(name, "_ZTS", 4) != 0)
		return nullptr;
	information = name[3] == 'I';
	unsigned flags;
	const char* pointee;
	bool pointer;
	return runtime_type(name + 4, flags, pointee, pointer) ? name + 4 : nullptr;
}

uint32_t member_of(const char* name)
{
	for (const Provided& provided : kProvided)
	{
		if (std::strcmp(provided.name, name) == 0)
			return provided.member;
	}
	for (const char* vtable : kTypeVtableNames)
	{
		if (std::strcmp(vtable, name) == 0)
			return kTypeVtables;
	}
	bool information;
	if (runtime_type_name(name, information) != nullptr)
		return kFundamental;
	const SupportMember support = support_member_of(name);
	return support == kSupportMembers ? kMembers : kSupportOffset + support;
}

// The machine-level members, encoded into one image whose symbols carry
// object names (unnamed ones are locals: labels and constants).
class CoreBuilder
{
public:
	uint32_t named(const std::string& name);
    void define_data(uint32_t symbol, Section section, uint64_t bytes, uint64_t align);
    void tls(uint32_t symbol, uint64_t bytes, uint64_t align) {
        tls_.push_back({symbol,bytes,align});
    }
	void to_object(ObjectFile& out) const;

	Image image;

private:
    struct TlsState { uint32_t symbol; uint64_t bytes, align; };
    std::vector<TlsState> tls_;
    std::vector<std::string> names_;
};

uint32_t CoreBuilder::named(const std::string& name)
{
	for (size_t i = 0; i < names_.size(); ++i)
	{
		if (names_[i] == name)
			return Image::kLocalSymbols + static_cast<uint32_t>(i);
	}
	names_.push_back(name);
	return image.add_symbol();
}

void CoreBuilder::define_data(uint32_t symbol, Section section, uint64_t bytes, uint64_t align)
{
	image.define(symbol, section, image.reserve(section, bytes, align));
}

void CoreBuilder::to_object(ObjectFile& out) const
{
	const uint32_t text = out.add_section(".text", SectionKind::Text, 16);
	const uint32_t rodata = out.add_section(".rodata", SectionKind::Rodata, 16);
	const uint32_t data = out.add_section(".data", SectionKind::Data, 16);
	const uint32_t bss = out.add_section(".bss", SectionKind::Bss, 64);
	out.sections[text].bytes = image.text();
	out.sections[rodata].bytes = image.rodata();
	out.sections[data].bytes = image.data();
	for (const uint32_t s : { text, rodata, data })
		out.sections[s].size = out.sections[s].bytes.size();
	out.sections[bss].size = image.bss_size();
    // Every generated state symbol is a genuine ELF TLS identity; no
    // BSS address may satisfy a thread-pointer-relative reference.
    uint32_t tbss=0;
    uint64_t tls_bytes=0, tls_align=1;
    for (const auto& state:tls_)
        if (state.bytes) tls_align=std::max(tls_align,state.align);
    for (const auto& state:tls_)
        if (state.bytes && !tbss) tbss=out.add_section(".tbss",SectionKind::TlsBss,tls_align);
    std::vector<uint32_t> symbol_of(image.local_count(), 0);
	for (uint32_t i = 0; i < image.local_count(); ++i)
	{
		const ImageSymbol& from = image.symbol(Image::kLocalSymbols + i);
		object::Symbol symbol;
		symbol.section = from.section == Section::Text ? text
			: from.section == Section::Rodata          ? rodata
			: from.section == Section::Data            ? data
			: from.section == Section::Bss             ? bss
													   : object::kUndefinedSection;
		symbol.value = from.offset;
        symbol.type = from.section == Section::Text ? SymbolType::Function : SymbolType::Object;
        bool tls=false;
        for(const auto& state:tls_) if(state.symbol==Image::kLocalSymbols+i) {
            tls=true;
            if(state.bytes) {
                tls_bytes=(tls_bytes+state.align-1)&~(state.align-1);
                symbol.section=tbss;symbol.value=tls_bytes;symbol.size=state.bytes;
                tls_bytes+=state.bytes;
            }
            break;
        }
		if (i < names_.size() && !names_[i].empty())
		{
			symbol.name = out.add_string(names_[i]);
			symbol.binding = symbol.section == object::kUndefinedSection ? Binding::Global : Binding::Weak;
			if (symbol.section == object::kUndefinedSection)
				symbol.type = SymbolType::None;
		}
        if(tls) symbol.type=SymbolType::Tls;
        symbol_of[i] = out.add_symbol(symbol);
    }
    if(tbss) out.sections[tbss].size=tls_bytes;
    for (const CodeFixup& fixup : image.code_fixups())
	{
		object::Relocation relocation;
		relocation.offset = fixup.offset;
		relocation.symbol = symbol_of[fixup.target - Image::kLocalSymbols];
		relocation.type = fixup.absolute
			? object::x86_absolute_relocation(fixup.end, fixup.kind == FixupKind::SignedAddress)
			: object::R_X86_64_PC32;
        relocation.addend = fixup.absolute ? fixup.addend : static_cast<int64_t>(fixup.addend) - fixup.end;
        if(fixup.kind==FixupKind::TpOff) {
            relocation.type=object::R_X86_64_TPOFF32;
            relocation.addend=fixup.addend;
        }
		out.sections[text].relocations.push_back(relocation);
	}
	for (const DataFixup& fixup : image.data_fixups())
	{
		object::Relocation relocation;
		relocation.offset = fixup.offset;
		relocation.symbol = symbol_of[fixup.target - Image::kLocalSymbols];
		relocation.type = object::R_X86_64_64;
		relocation.addend = fixup.addend;
		out.sections[fixup.section == Section::Rodata ? rodata : data].relocations.push_back(relocation);
	}
}

void align_code(Image& image)
{
	while (image.text().size() % 16 != 0)
		image.text().push_back(0xcc);
}

void begin(CoreBuilder& core, uint32_t symbol)
{
	align_code(core.image);
	core.image.define(symbol, Section::Text, core.image.text().size());
}

void emit_syscall(Assembler& a)
{
	a.byte(0x0f);
	a.byte(0x05);
}

// _start: the initialization arrays in order, main(argc, argv, envp), then
// __cppgm_exit with its result. __dso_handle: the DSO identity
// __cxa_atexit registrations name (Itanium 3.3.5). __cppgm_exit(status): the
// thread's exit functions (__cxa_thread_atexit's: its thread-local objects
// are destroyed before any object of static storage duration, 3.6.3p1),
// then the exit handlers (atexit's and __cxa_atexit's), each a list of
// {function, next, argument} nodes, most recent first; the finalization
// arrays last to first, then exit_group(status).
void emit_entry(CoreBuilder& core,bool static_tls,bool thread_exit,bool environment,bool system_abi)
{
	Image& image = core.image;
	Assembler a(image.text());
	const uint32_t start = core.named(kEntrySymbol);
	const uint32_t exit = core.named("__cppgm_exit");
	const uint32_t head = core.named("__cppgm_atexit_head");
	core.define_data(head, Section::Bss, 8, 8);
	const uint32_t thread_head = (core.image.target!=Target::Linux || thread_exit) ? core.named("__cppgm_thread_atexit_head") : 0;
    if(core.image.target==Target::Linux) {
        if(thread_exit) core.tls(thread_head,8,8);
    } else core.define_data(thread_head, Section::Bss, 8, 8);
	core.define_data(core.named("__dso_handle"), Section::Bss, 8, 8);
	begin(core, start);
	const uint32_t init_loop = a.new_label();
	const uint32_t init_done = a.new_label();
	a.mov_rr(R12, RSP);
    if (system_abi) {
        // Linux x86-64 process entry. Forward ld.so's finalizer, the
        // original argv and stack boundary to libc before any user code.
        const auto launch=core.named("__cppgm_system_main");
        a.mov_rr(R9,RDX);
        a.mov_ri(R8,0);
        a.mov_ri(RCX,0);
        a.mov_load(RSI,RM::m(R12,0),8,false);
        a.lea(RDX,RM::m(R12,8));
        a.lea(RDI,RM::rip(launch,0));
        a.alu_ri(4,RM::r(RSP),-16,8);
        a.push(RAX);
        a.push(RSP);
        a.call_symbol(core.named("__libc_start_main"));
        a.byte(0x0f);a.byte(0x0b);
        begin(core,launch);
        a.lea(R12,RM::m(RSI,-8));
        a.alu_ri(4,RM::r(RSP),-16,8);
    }
    if(environment) {
        // Linux lays envp immediately after argv[argc]. Publish the
        // original pointers before the first dynamic initializer.
        const uint32_t symbol=core.named("environ");
        core.define_data(symbol, Section::Bss, 8, 8);
        a.mov_load(RDX,RM::m(R12,0),8,false);
        a.lea(RAX,RM::m(R12,16,RDX,8));
        a.mov_store(RM::rip(symbol,0),RAX,8);
    }
    if(static_tls && !system_abi) {
        // The initial native thread owns a separate zero-filled TLS block.
        // Copy the real ELF template, establish its Variant II thread pointer,
        // and fail before entering user code if the kernel cannot install FS.
        a.lea(RSI,RM::rip(core.named(kTlsTemplateStart),0));
        a.lea(RDI,RM::rip(core.named(kTlsBlockStart),0));
        a.lea(RCX,RM::rip(core.named(kTlsTemplateEnd),0));
        a.alu_rr(5,RCX,RM::r(RSI),8);
        a.byte(0xfc); // cld
        a.byte(0xf3);a.byte(0xa4); // rep movsb
        a.lea(RSI,RM::rip(core.named(kTlsThreadPointer),0));
        using namespace cx::native::thread_abi;
        a.mov_store(RM::m(RSI,self_offset),RSI,8); // FS:0 self pointer
        a.mov_store_imm(RM::m(RSI,storage_offset),0,8);
        a.mov_store_imm(RM::m(RSI,floor_offset),0,8);
        a.mov_store(RM::m(RSI,ceiling_offset),R12,8);
        a.mov_ri(RDI,0x1002); // ARCH_SET_FS
        a.mov_ri(RAX,158); // Linux x86-64 arch_prctl
        emit_syscall(a);
        const uint32_t initialized=a.new_label();
        a.op(0,true,0x85,1,RAX,RM::r(RAX));
        a.jcc_short(CC_E,initialized);
        a.mov_ri(RDI,127);
        emit_exit(a,RDI,image.target);
        a.byte(0x0f);a.byte(0x0b); // no fallthrough after failed setup
        a.bind(initialized);
    }
	// Darwin's process-entry stack need not have call-site alignment.
	// Keep argc/argv at the original address while aligning every call.
	if (image.target == Target::MacOS)
		a.alu_ri(4, RM::r(RSP), -16, 8);
	a.lea(RBX, RM::rip(core.named(kInitArrayStart), 0));
	a.lea(R13, RM::rip(core.named(kInitArrayEnd), 0));
	a.bind(init_loop);
	a.alu_rr(7, RBX, RM::r(R13), 8); // cmp rbx, r13
	a.jcc_short(CC_AE, init_done);
	a.call_rm(RM::m(RBX, 0));
	a.alu_ri(0, RM::r(RBX), 8, 8);
	a.jmp_short(init_loop);
	a.bind(init_done);
	a.mov_load(RDI, RM::m(R12, 0), 8, false);
	a.lea(RSI, RM::m(R12, 8));
	a.lea(RDX, RM::m(R12, 16, RDI, 8));
	a.call_symbol(core.named("main"));
	a.op(0, false, 0x8b, 1, RDI, RM::r(RAX)); // mov edi, eax
	a.call_symbol(exit);
	a.resolve_labels();
	begin(core, exit);
	const uint32_t fini_loop = a.new_label();
	const uint32_t done = a.new_label();
	a.push(RBP);
	a.op(0, false, 0x8b, 1, R12, RM::r(RDI)); // mov r12d, edi
	// Each list popped one node at a time (a function may register more).
    const uint32_t lists[2] = { thread_head, head };
    if(image.target==Target::Linux && thread_exit) {
        // Exactly one initial/worker-aware process shutdown owner; no
        // destructor may run while an unjoined Worker lease is active.
        a.call_symbol(core.named("__cppgm_begin_process_exit"));
        a.call_symbol(core.named(kFinishThreadSymbol));
        a.call_symbol(core.named("__cppgm_finish_process"));
    }
    for (unsigned i=image.target==Target::Linux?2u:0u; i<2; ++i)
    {
        const uint32_t list=lists[i];
		const uint32_t pop = a.new_label();
		const uint32_t empty = a.new_label();
		a.bind(pop);
		a.mov_load(RAX, RM::rip(list, 0), 8, false);
		a.op(0, true, 0x85, 1, RAX, RM::r(RAX)); // test rax, rax
		a.jcc_short(CC_E, empty);
		a.mov_load(RCX, RM::m(RAX, 8), 8, false);
		a.mov_store(RM::rip(list, 0), RCX, 8);
		a.mov_load(RDI, RM::m(RAX, 16), 8, false);
		a.call_rm(RM::m(RAX, 0));
		a.jmp_short(pop);
		a.bind(empty);
	}
	a.lea(RBX, RM::rip(core.named(kFiniArrayEnd), 0));
	a.lea(R13, RM::rip(core.named(kFiniArrayStart), 0));
	a.bind(fini_loop);
	a.alu_rr(7, RBX, RM::r(R13), 8);
	a.jcc_short(CC_BE, done);
	a.alu_ri(5, RM::r(RBX), 8, 8);
	a.call_rm(RM::m(RBX, 0));
	a.jmp_short(fini_loop);
	a.bind(done);
    if (system_abi) {
        a.mov_rr(RDI,R12);
        a.call_symbol(core.named("exit"));
        a.byte(0x0f);a.byte(0x0b);
    } else emit_exit(a,R12,core.image.target);
	a.resolve_labels();
	image.add_code_fixups(a.fixups(), 0);
}

void emit_eh_core(CoreBuilder& core)
{
	RuntimeSymbols runtime;
	runtime.eh_top = core.named(kEhTopSymbol);
	runtime.eh_payload = core.named(kEhPayloadSymbol);
	runtime.eh_selector = core.named(kEhSelectorSymbol);
	runtime.eh_dispatch = core.named(kEhDispatchSymbol);
	runtime.eh_uncaught = core.named(kEhUncaughtSymbol);
    runtime.eh_thread_local=core.image.target==Target::Linux;
    if(runtime.eh_thread_local) {
        core.tls(runtime.eh_top,8,8);
        core.tls(runtime.eh_payload,16,16);
        core.tls(runtime.eh_selector,8,8);
    } else {
        core.define_data(runtime.eh_top, Section::Bss, 8, 8);
        core.define_data(runtime.eh_payload, Section::Bss, 16, 16);
        core.define_data(runtime.eh_selector, Section::Bss, 8, 8);
    }
	emit_dispatcher(core.image, runtime);
}

// Drain only this thread's list. This entry is called after the worker
// callback frame has returned; an active/caught/in-flight exception is
// a violated thread-boundary invariant, not a transferable exception.
void emit_finish_thread(CoreBuilder& core,bool eh_core,bool exceptions)
{
    Image& image=core.image;
    begin(core,core.named(kFinishThreadSymbol));
    Assembler a(image.text());
    const auto head=core.named("__cppgm_thread_atexit_head");
    const auto top=eh_core?core.named(kEhTopSymbol):0;
    const auto caught=exceptions?core.named("__cppgm_eh_caught"):0;
    const auto flight=exceptions?core.named("__cppgm_eh_in_flight"):0;
    if(exceptions) {core.tls(caught,0,8);core.tls(flight,0,8);}
    const auto trap=a.new_label(),pop=a.new_label(),done=a.new_label();
    auto check=[&](uint32_t symbol) {
        a.mov_load(RAX,RM::tls(symbol),8,false);
        a.op(0,true,0x85,1,RAX,RM::r(RAX));
        a.jcc(CC_NE,trap);
    };
    a.push(RBX); // preserve caller's RBX; align both callback and release
    if(eh_core) check(top);
    if(exceptions) {check(caught);check(flight);}
    a.bind(pop);
    a.mov_load(RBX,RM::tls(head),8,false);
    a.op(0,true,0x85,1,RBX,RM::r(RBX));
    a.jcc_short(CC_E,done);
    a.mov_load(RCX,RM::m(RBX,8),8,false);
    a.mov_store(RM::tls(head),RCX,8);
    a.mov_load(RDI,RM::m(RBX,16),8,false);
    a.call_rm(RM::m(RBX,0));
    a.mov_rr(RDI,RBX);
    a.call_symbol(core.named("__cppgm_release"));
    a.jmp_short(pop);
    a.bind(done);
    if(eh_core) check(top);
    if(exceptions) {check(caught);check(flight);}
    a.pop(RBX); a.byte(0xc3);
    a.bind(trap);
    a.call_symbol(core.named("_ZSt9terminatev"));
    a.byte(0x0f);a.byte(0x0b);
    a.resolve_labels();
    image.add_code_fixups(a.fixups(),0);
}

// Linux x64: exact futex wait/wake for an eight-byte static guard's
// low 32-bit pending word. No process-wide exception/guard lock.
void emit_guard_syscalls(CoreBuilder& core)
{
    Assembler a(core.image.text());
    begin(core,core.named("__cppgm_guard_tid"));
    a.mov_ri(RAX,186);emit_syscall(a);a.ret(); // gettid
    for(unsigned wake=0;wake<2;++wake) {
        begin(core,core.named(wake?"__cppgm_guard_wake":"__cppgm_guard_wait"));
        a.mov_ri(RSI,wake?129:128); // FUTEX_WAKE_PRIVATE / FUTEX_WAIT_PRIVATE
        a.mov_ri(RDX,wake?0x7fffffff:0x100);
        a.mov_ri(R10,0);a.mov_ri(R8,0);a.mov_ri(R9,0);
        a.mov_ri(RAX,202);emit_syscall(a);a.ret();
    }
    core.image.add_code_fixups(a.fixups(),0);
}

// Linux process registration: producers only publish fully initialized
// nodes with CAS. After the active-worker seal, one consumer pops a node
// at a time, releases it after its callback, and sees new registrations
// made by the current callback. There is no shared EH or allocator lock.
void emit_process_list(CoreBuilder& core)
{
    Assembler a(core.image.text());
    const RM head=RM::rip(core.named("__cppgm_atexit_head"),0);
    begin(core,core.named("__cppgm_process_atexit_push"));
    const auto retry=a.new_label();
    a.mov_load(RAX,head,8,false);
    a.bind(retry);
    a.mov_store(RM::m(RDI,8),RAX,8);
    a.op(0xf0,true,0x0fb1,2,RDI,head); // lock cmpxchg [head],rdi
    a.jcc_short(CC_NE,retry);
    a.ret();
    a.resolve_labels();
    begin(core,core.named("__cppgm_finish_process"));
    const auto pop=a.new_label(),done=a.new_label(),invalid=a.new_label();
    a.push(RBX);
    // Consume the one closed-process state before any process callback.
    // A second drain or unsealed caller cannot enter.
    a.mov_ri(RAX,-1);a.mov_ri(RCX,-2);
    a.op(0xf0,true,0x0fb1,2,RCX,RM::rip(core.named("__cppgm_worker_state"),0));
    a.jcc_short(CC_NE,invalid);
    a.bind(pop);
    a.mov_load(RAX,head,8,false);
    a.op(0,true,0x85,1,RAX,RM::r(RAX));
    a.jcc_short(CC_E,done);
    a.mov_rr(RBX,RAX);
    a.mov_load(RCX,RM::m(RBX,8),8,false);
    a.op(0xf0,true,0x0fb1,2,RCX,head);
    a.jcc_short(CC_NE,pop);
    a.mov_load(RDI,RM::m(RBX,16),8,false);
    a.call_rm(RM::m(RBX,0));
    a.mov_rr(RDI,RBX);
    a.call_symbol(core.named("__cppgm_release"));
    a.jmp_short(pop);
    a.bind(done);
    a.pop(RBX);a.ret();
    a.bind(invalid);
    a.call_symbol(core.named("_ZSt9terminatev"));
    a.byte(0x0f);a.byte(0x0b);
    a.resolve_labels();
    core.image.add_code_fixups(a.fixups(),0);
}

// Darwin has no mremap. Allocate first, preserve the original on failure,
// copy min(old,new) bytes, then unmap the original allocation.
void emit_macos_remap(CoreBuilder& core)
{
	begin(core, core.named("__cppgm_mremap"));
	Assembler a(core.image.text());
	const uint32_t done = a.new_label();
	const uint32_t copy = a.new_label();
	for (Reg reg : { RBP, RBX, R12, R13, R14 })
		a.push(reg);
	a.mov_rr(RBX, RDI);
	a.mov_rr(R12, RSI);
	a.mov_rr(R13, RDX);
	a.mov_rr(RDI, RDX);
	a.call_symbol(core.named("__cppgm_mmap"));
	a.op(0, true, 0x85, 1, RAX, RM::r(RAX));
	a.jcc_short(CC_E, done);
	a.mov_rr(R14, RAX);
	a.mov_rr(RDI, RAX);
	a.mov_rr(RSI, RBX);
	a.mov_rr(RCX, R12);
	a.alu_rr(7, RCX, RM::r(R13), 8);
	a.jcc_short(CC_BE, copy);
	a.mov_rr(RCX, R13);
	a.bind(copy);
	a.byte(0xf3);
	a.byte(0xa4); // rep movsb
	a.mov_rr(RDI, RBX);
	a.mov_rr(RSI, R12);
	a.call_symbol(core.named("__cppgm_munmap"));
	a.mov_rr(RAX, R14);
	a.bind(done);
	for (Reg reg : { R14, R13, R12, RBX, RBP })
		a.pop(reg);
	a.ret();
	a.resolve_labels();
	core.image.add_code_fixups(a.fixups(), 0);
}

// __cppgm_mmap(bytes): fresh zeroed read-write pages, or null.
// __cppgm_munmap(address, bytes). __cppgm_mremap(address, bytes, new_bytes):
// the mapping grown, perhaps moved, or null.
void emit_system(CoreBuilder& core)
{
	const bool macos = core.image.target == Target::MacOS;
	Assembler a(core.image.text());
	begin(core, core.named("__cppgm_mmap"));
	const uint32_t done = a.new_label();
	const uint32_t failed = a.new_label();
	a.mov_rr(RSI, RDI);
	a.op(0, false, 0x33, 1, RDI, RM::r(RDI)); // xor edi, edi
	a.mov_ri(RDX, 3);                         // PROT_READ | PROT_WRITE
	a.mov_ri(R10, macos ? 0x1002 : 0x22);     // MAP_PRIVATE | MAP_ANONYMOUS
	a.mov_ri(R8, -1);
	a.op(0, false, 0x33, 1, R9, RM::r(R9)); // xor r9d, r9d
	a.mov_ri(RAX, macos ? 0x20000c5 : 9);
	emit_syscall(a);
	if (macos)
	{
		a.jcc_short(CC_B, failed); // Darwin reports errno with CF set
		a.jmp_short(done);
	}
	else
	{
		a.alu_ri(7, RM::r(RAX), -4096, 8); // Linux returns -errno
		a.jcc_short(CC_BE, done);
	}
	a.bind(failed);
	a.op(0, false, 0x33, 1, RAX, RM::r(RAX));
	a.bind(done);
	a.ret();
	a.resolve_labels();
	begin(core, core.named("__cppgm_munmap"));
	a.mov_ri(RAX, macos ? 0x2000049 : 11);
	emit_syscall(a);
	a.ret();
	if (macos)
	{
		emit_macos_remap(core);
		return;
	}
	begin(core, core.named("__cppgm_mremap"));
	const uint32_t moved = a.new_label();
	a.mov_ri(R10, 1); // MREMAP_MAYMOVE
	a.mov_ri(RAX, 25);
	emit_syscall(a);
	a.alu_ri(7, RM::r(RAX), -4096, 8);
	a.jcc_short(CC_BE, moved);
	a.op(0, false, 0x33, 1, RAX, RM::r(RAX));
	a.bind(moved);
	a.ret();
	a.resolve_labels();
}

// std::terminate and the routines that end in it: the default terminate
// handler aborts; the process exits with the status a SIGABRT death has.
void emit_terminate(CoreBuilder& core)
{
	Assembler a(core.image.text());
	const uint32_t terminate = core.named("_ZSt9terminatev");
	begin(core, terminate);
	a.mov_ri(RDI, 134);
	emit_exit(a, RDI, core.image.target);
	for (const char* name : { "__cxa_pure_virtual", "__cxa_deleted_virtual", "abort" })
	{
		begin(core, core.named(name));
		a.jmp_symbol(terminate);
	}
	core.image.add_code_fixups(a.fixups(), 0);
}

// Each type_info class's vtable: offset to top, type information and the
// destructor slots, all zero; type_info objects point 16 bytes in and the
// runtime tells the classes apart by these addresses.
void emit_type_vtables(CoreBuilder& core)
{
	for (const char* name : kTypeVtableNames)
		core.define_data(core.named(name), Section::Rodata, 32, 16);
}

// A runtime type's name (`_ZTS`) and type_info object (`_ZTI`):
// __fundamental_type_info {vptr, name}, or __pointer_type_info {vptr,
// name, flags, pointee}.
void emit_runtime_type(CoreBuilder& core, const std::string& code)
{
	Image& image = core.image;
	const uint32_t name = core.named("_ZTS" + code);
	if (image.symbol(name).section == Section::Undefined)
	{
		const uint64_t at = image.reserve(Section::Rodata, code.size() + 1, 1);
		std::memcpy(image.rodata().data() + at, code.c_str(), code.size() + 1);
		image.define(name, Section::Rodata, at);
	}
	const uint32_t information = core.named("_ZTI" + code);
	if (image.symbol(information).section != Section::Undefined)
		return;
	unsigned flags;
	const char* pointee;
	bool pointer;
	runtime_type(code.c_str(), flags, pointee, pointer);
	const uint64_t at = image.reserve(Section::Rodata, pointer ? 32 : 16, 16);
	image.define(information, Section::Rodata, at);
	image.add_data_fixup(
		Section::Rodata, at, core.named(kTypeVtableNames[pointer ? kPointerVtable : kFundamentalVtable]), 16);
	image.add_data_fixup(Section::Rodata, at + 8, name, 0);
	if (!pointer)
		return;
	image.rodata()[at + 16] = static_cast<uint8_t>(flags);
	image.add_data_fixup(Section::Rodata, at + 24, core.named("_ZTI" + std::string(pointee)), 0);
	emit_runtime_type(core, pointee);
}

void build_core(
	const std::vector<uint8_t>& members, const std::vector<std::string>& names, ObjectFile& out, Target target,bool static_tls,bool system_abi)
{
	CoreBuilder core;
	core.image.target = target;
    const bool thread_exit=members[kSupportOffset+kExitHandlers]!=0;
    if (members[kEntry])
        emit_entry(core,static_tls,thread_exit,std::find(names.begin(),names.end(),"environ")!=names.end(),system_abi);
    if(target==Target::Linux && thread_exit) {
        emit_finish_thread(core,members[kEhCore]!=0,members[kSupportOffset+kExceptions]!=0);
        emit_guard_syscalls(core);
        emit_process_list(core);
    }
	if (members[kEhCore])
		emit_eh_core(core);
	if (members[kSystem])
		emit_system(core);
	if (members[kTerminate])
		emit_terminate(core);
	if (members[kTypeVtables])
		emit_type_vtables(core);
	// The exception matcher compares with void's and nullptr_t's.
	if (members[kSupportOffset + kExceptions])
	{
		emit_runtime_type(core, "v");
		emit_runtime_type(core, "Dn");
	}
	for (const std::string& name : names)
	{
		const uint32_t member = member_of(name.c_str());
		if (member == kBuiltins)
		{
			const std::string builtin = name.compare(0, 14, "cppgm_builtin_") == 0 ? name : "cppgm_builtin_" + name;
			emit_builtin_routine(core.image, core.named(name), builtin.c_str());
		}
		bool information;
		if (member == kFundamental)
			emit_runtime_type(core, runtime_type_name(name.c_str(), information));
	}
	core.to_object(out);
}

} // namespace

bool native_thread_state_reserved(const char* name)
{
    const char* const names[]={
        kEhTopSymbol,kEhPayloadSymbol,kEhSelectorSymbol,
        "__cppgm_eh_caught","__cppgm_eh_in_flight","__cppgm_thread_atexit_head",
        "__cppgm_search_target","__cppgm_search_count","__cppgm_search_address",
        "__cppgm_search_public","__cppgm_search_ambiguous",
        "__cppgm_cast_target","__cppgm_cast_source","__cppgm_cast_source_type",
        "__cppgm_cast_source_public","__cppgm_cast_down_count","__cppgm_cast_down_address",
        "__cppgm_cast_cross_count","__cppgm_cast_cross_address","__cppgm_cast_cross_public",
        kFinishThreadSymbol,"__cppgm_guard_tid","__cppgm_guard_wait","__cppgm_guard_wake",
        "__cppgm_worker_state","__cppgm_worker_reserve","__cppgm_worker_release",
        "__cppgm_begin_process_exit","__cppgm_process_atexit_push","__cppgm_finish_process",
        "__cppgm_atexit_head",
        kTlsTemplateStart,kTlsTemplateEnd,kTlsBlockStart,kTlsThreadPointer,
        kTlsTemplateAlignment
    };
    for(const char* reserved:names) if(std::strcmp(name,reserved)==0)return true;
    return false;
}

bool runtime_provides(const char* name)
{
	return member_of(name) != kMembers;
}

bool build_runtime(const std::vector<std::string>& names, std::vector<ObjectFile>& out, std::string& error,
	Target target, bool startup,bool static_tls,RuntimeBuildStats* stats,bool system_abi)
{
    RuntimeBuildStats local;auto& work_stats=stats?*stats:local;
    if(static_tls && (!startup || target!=Target::Linux)) {error="static TLS requires generated Linux startup";return false;}
    if((target!=Target::Linux||!startup)&&std::find(names.begin(),names.end(),"environ")!=names.end()) {
        error="process environment requires generated Linux startup";
        return false;
    }
    if(target!=Target::Linux)
        for(const auto& name:names) if(name==kFinishThreadSymbol || name=="__cppgm_worker_reserve" || name=="__cppgm_worker_release") {
            error="native thread finish requires Linux x86-64 startup";return false;
        }
	std::vector<uint8_t> members(kMembers, 0);
	std::vector<uint32_t> work;
	work.reserve(names.size() + 1);
	if (startup)
		work.push_back(kEntry);
	for (const std::string& name : names)
		work.push_back(member_of(name.c_str()));
	while (!work.empty())
	{
		const uint32_t member = work.back();
		work.pop_back();
		if (member >= kMembers || (member == kEntry && !startup))
			continue;
        ++work_stats.member_requests;
        if(members[member]) {++work_stats.member_hits;continue;}
        ++work_stats.members_built;
        if(member==kEhCore || member==kSupportOffset+kExceptions || member==kSupportOffset+kBadCast ||
           member==kSupportOffset+kUncaughtExceptions)
            ++work_stats.eh_members;
        if(member==kTypeVtables || member==kFundamental || member==kSupportOffset+kDynamicCast)
            ++work_stats.rtti_members;
		members[member] = 1;
		for (const uint32_t dependency : kDependencies[member])
			work.push_back(dependency);
	}
    const bool thread_state=target==Target::Linux &&
        (members[kEhCore] || members[kSupportOffset+kExceptions] ||
         members[kSupportOffset+kDynamicCast] || members[kSupportOffset+kExitHandlers]);
    static_tls=static_tls || thread_state;
    if(static_tls && !startup) {error="native thread-local runtime requires generated Linux startup";return false;}
    work_stats.thread_state_tls=thread_state;
    work_stats.mapped_allocation=target==Target::Linux && !system_abi && members[kSupportOffset+kAllocation];
    work_stats.worker_lease=target==Target::Linux && members[kSupportOffset+kExitHandlers];
    out.push_back(ObjectFile());
    out.back().path = "<runtime library>";
	build_core(members, names, out.back(), target,static_tls,system_abi);
    ++work_stats.core_objects;work_stats.tls_startup=static_tls && members[kEntry];
	bool support = false;
	for (uint32_t member = kSupport; member < kMembers; ++member)
		support = support || members[member];
	if (!support)
		return true;
	lowir::Program program;
	RuntimeProgram runtime(program,thread_state,target==Target::Linux);
	for (uint32_t member = kSupport; member < kMembers; ++member)
	{
		if (members[member])
			build_support_member(runtime, static_cast<SupportMember>(member - kSupport),system_abi);
	}
	out.push_back(ObjectFile());
	ObjectFile& object = out.back();
	object.path = "<runtime library>";
	if (!compile_object(program, object, error, nullptr, EhModel::Course, 0, false, target))
	{
		error = "runtime library: " + error;
		return false;
	}
    ++work_stats.support_objects;
	// The library's definitions yield to the program's.
	for (object::Symbol& symbol : object.symbols)
	{
		if (symbol.binding == Binding::Global && symbol.section != object::kUndefinedSection)
			symbol.binding = Binding::Weak;
	}
	return true;
}

} // namespace native
