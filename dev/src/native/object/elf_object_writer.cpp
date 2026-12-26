#include "native/object/elf_object.h"
#include "native/object/elf_symbol_order.h"
#include "native/object/elf_anchor_order.h"
#include "native/object/elf_contents_bounds.h"
#include "native/object/elf_string_bytes.h"

#include <algorithm>
#include <cstring>
#if __STDC_HOSTED__
#include <fstream>
#else
#include <cx/native_output.hpp>
#endif
#include "support/byte_output.h"
#include "support/file_bytes.h"
#include "support/quoted_byte_runs.h"
#include <limits>
#include "../../support/bounded_hash_owner.h"

#include "aarch64/link.h"
#include "native/object/elf_format.h"
#include "native/backend_error.h"
#include "support/flat_map.h"

namespace native {
namespace object {

namespace {

struct OutputSection
{
	uint32_t name; // offset in .shstrtab
	uint32_t type;
	uint64_t flags;
	uint64_t offset;
	uint64_t size;
	uint32_t link;
	uint32_t info;
	uint64_t align;
	uint64_t entry_size;
	// The contents: an input section's bytes, else `built` (NOBITS: none).
	const std::vector<uint8_t>* bytes;
	std::vector<uint8_t> built;
};

uint32_t section_type(SectionKind kind)
{
	switch (kind)
	{
	case SectionKind::Bss:
	case SectionKind::TlsBss:
		return kShtNobits;
	case SectionKind::InitArray:
		return kShtInitArray;
	case SectionKind::FiniArray:
		return kShtFiniArray;
	default:
		return kShtProgbits;
	}
}

uint64_t section_kind_flags(SectionKind kind)
{
	switch (kind)
	{
	case SectionKind::Text:
		return kShfAlloc | kShfExecinstr;
	case SectionKind::Rodata:
		return kShfAlloc;
	case SectionKind::Null:
	case SectionKind::Metadata:
		return 0;
	case SectionKind::MetadataStrings:
		return kShfMerge | kShfStrings;
	case SectionKind::TlsData:
	case SectionKind::TlsBss:
		return kShfAlloc | kShfWrite | kShfTls;
	default:
		return kShfAlloc | kShfWrite;
	}
}

uint64_t section_flags(const Section& section)
{
	return section_kind_flags(section.kind) | (section.merge_size != 0 ? kShfMerge : 0) |
		(section.merge_strings ? kShfStrings : 0) | (section.group != kNoGroup ? kShfGroup : 0);
}

uint32_t merge_entry_size(const Section& section)
{
	return section.kind == SectionKind::MetadataStrings ? 1 : section.merge_size;
}

uint8_t binding_code(Binding binding)
{
	return binding == Binding::Local ? kStbLocal : (binding == Binding::Weak ? kStbWeak : kStbGlobal);
}

uint8_t type_code(SymbolType type)
{
	switch (type)
	{
	case SymbolType::Object:
		return kSttObject;
	case SymbolType::Function:
		return kSttFunc;
	case SymbolType::Section:
		return kSttSection;
	case SymbolType::File:
		return kSttFile;
	case SymbolType::Tls:
		return kSttTls;
	default:
		return kSttNotype;
	}
}

struct WordHash
{
	size_t operator()(uint64_t key) const { return static_cast<size_t>(key); }
};

struct I386Relocation
{
	uint8_t type;
	uint8_t width;
};

// The x86 producers use the same relocation records for both ELF classes.
// I386 stores the addend in the relocated field and uses its own type numbers.
I386Relocation i386_relocation(uint32_t type)
{
	switch (type)
	{
	case R_X86_64_32:
	case R_X86_64_32S:
		return { 1, 4 }; // R_386_32
	case R_X86_64_PC32:
		return { 2, 4 }; // R_386_PC32
	case R_X86_64_PLT32:
		return { 4, 4 }; // R_386_PLT32
	case R_I386_GOT:
		return { 3, 4 }; // R_386_GOT32
	case R_I386_GOTPC:
		return { 10, 4 }; // R_386_GOTPC
	case R_X86_64_16:
		return { 20, 2 }; // R_386_16
	case R_X86_64_PC16:
		return { 21, 2 }; // R_386_PC16
	case R_X86_64_8:
		return { 22, 1 }; // R_386_8
	case R_X86_64_PC8:
		return { 23, 1 }; // R_386_PC8
	default:
		throw BackendError("unsupported i386 relocation");
	}
}

template<class Index>
void mark_referenced_symbols(const ObjectFile& object, std::vector<Index>& marks)
{
	for (const Section& section : object.sections)
		for (const Relocation& relocation : section.relocations)
			marks[relocation.symbol] = 1;
	for (uint32_t symbol : object.assembly_symbols)
		marks[symbol] = 1;
}

// One encoding: the section order is null, the groups, the object's
// sections, their relocation tables, .symtab, .strtab, .symtab_shndx (extended
// numbering only), .shstrtab and .note.GNU-stack.
template<bool Elf32>
class Encoder
{
public:
	explicit Encoder(const ObjectFile& object) : object_(object), names_(1, '\0') {}

	void encode(std::vector<uint8_t>& out);

private:
	void number();
	template<bool PruneUndefined>
	void number_symbols();
	void add_groups();
	void add_contents();
	void add_relocations();
	void add_symbols();
	void write(std::vector<uint8_t>& out);
	void write_rel_addends(std::vector<uint8_t>& out) const;
	static void put_word(std::vector<uint8_t>& out, uint64_t word);
	uint32_t name(const char* prefix, const char* text);
	uint32_t section_name(bool rela, uint32_t name);

	const ObjectFile& object_;
	std::vector<OutputSection> sections_;
	std::vector<char> names_;
	std::vector<uint32_t> content_index_;
	std::vector<uint32_t> rela_index_;
	std::vector<uint32_t> symbol_index_;
	// (RELA table?, object string offset) -> .shstrtab offset.
	FlatMap<uint64_t, uint32_t, WordHash> section_names_;
	uint32_t group_name_ = 0;
	uint32_t symbol_count_ = 1;
	uint32_t first_global_ = 1;
	uint32_t symtab_ = 0;
	uint32_t strtab_ = 0;
	uint32_t shstrtab_ = 0;
	bool extended_ = false;
	bool has_stack_note_ = false;
};

template<bool Elf32>
uint32_t Encoder<Elf32>::section_name(bool rela, uint32_t name)
{
	// Sections sharing a name share its .shstrtab entry.
	const uint64_t key = (static_cast<uint64_t>(rela) << 32) | name;
	if (const uint32_t* known = section_names_.find(key))
		return *known;
	const uint32_t offset = this->name(rela ? (Elf32 ? ".rel" : ".rela") : "", object_.string(name));
	section_names_.insert(key, offset);
	return offset;
}

template<bool Elf32>
uint32_t Encoder<Elf32>::name(const char* prefix, const char* text)
{
	const uint32_t offset = static_cast<uint32_t>(names_.size());
	names_.insert(names_.end(), prefix, prefix + std::strlen(prefix));
	names_.insert(names_.end(), text, text + std::strlen(text));
	names_.push_back('\0');
	return offset;
}

template<bool Elf32>
void Encoder<Elf32>::number()
{
	content_index_.assign(object_.sections.size(), 0);
	rela_index_.assign(object_.sections.size(), 0);
	uint32_t next = 1 + static_cast<uint32_t>(object_.groups.size());
	for (size_t s = 1; s < object_.sections.size(); ++s)
		content_index_[s] = next++;
	for (size_t s = 1; s < object_.sections.size(); ++s)
	{
		if (!object_.sections[s].relocations.empty())
			rela_index_[s] = next++;
	}
	// Symbols naming sections from SHN_LORESERVE on keep their indexes in
	// SHT_SYMTAB_SHNDX (the extended numbering).
	extended_ = next > kShnLoreserve;
	symtab_ = next++;
	strtab_ = next++;
	if (extended_)
		++next;
	shstrtab_ = next;
	if (!Elf32 && object_.architecture == target_model::Architecture::AArch64)
		number_symbols<true>();
	else
		number_symbols<false>();
}

template<bool Elf32>
template<bool PruneUndefined>
void Encoder<Elf32>::number_symbols()
{
	// Symbols: the null symbol, the locals, then the others (sh_info).
	symbol_index_.assign(object_.symbols.size(), 0);
	if (PruneUndefined)
	{
		// Reuse the index table for liveness until each symbol is numbered.
		mark_referenced_symbols(object_, symbol_index_);
		for (const Group& group : object_.groups)
			symbol_index_[group.signature] = 1;
		symbol_index_[0] = 0;
	}
	const auto keep = [&](size_t i) {
		return !PruneUndefined || object_.symbols[i].section != kUndefinedSection || symbol_index_[i] != 0;
	};
	for (size_t i = 1; i < object_.symbols.size(); ++i)
	{
		if (object_.symbols[i].binding == Binding::Local && keep(i))
			symbol_index_[i] = symbol_count_++;
	}
	first_global_ = symbol_count_;
	for (size_t i = 1; i < object_.symbols.size(); ++i)
	{
		if (object_.symbols[i].binding != Binding::Local && keep(i))
			symbol_index_[i] = symbol_count_++;
	}
}

template<bool Elf32>
void Encoder<Elf32>::add_groups()
{
	for (const Group& group : object_.groups)
	{
		OutputSection section = OutputSection();
		if (group_name_ == 0)
			group_name_ = name(".group", "");
		section.name = group_name_;
		section.type = kShtGroup;
		section.link = symtab_;
		section.info = symbol_index_[group.signature];
		section.align = 4;
		section.entry_size = 4;
		put32(section.built, kGrpComdat);
		// A member's relocation table belongs to the group too.
		for (const uint32_t member : group.sections)
		{
			put32(section.built, content_index_[member]);
			if (rela_index_[member] != 0)
				put32(section.built, rela_index_[member]);
		}
		sections_.push_back(std::move(section));
	}
}

template<bool Elf32>
void Encoder<Elf32>::add_contents()
{
	for (size_t s = 1; s < object_.sections.size(); ++s)
	{
		const Section& from = object_.sections[s];
		OutputSection section = OutputSection();
		section.name = section_name(false, from.name);
		if (from.kind == SectionKind::Metadata && std::strcmp(object_.string(from.name), ".note.GNU-stack") == 0)
			has_stack_note_ = true;
		section.type = from.elf_note ? kShtNote : section_type(from.kind);
		section.flags = section_flags(from);
		const bool nobits = from.kind == SectionKind::Bss || from.kind == SectionKind::TlsBss;
		section.size = nobits ? from.size : from.bytes.size();
		section.align = from.align;
		section.entry_size = from.kind == SectionKind::InitArray || from.kind == SectionKind::FiniArray
			? (Elf32 ? 4 : 8)
			: 0;
		if ((section.flags & kShfMerge) != 0)
			section.entry_size = merge_entry_size(from);
		section.bytes = nobits ? nullptr : &from.bytes;
		sections_.push_back(std::move(section));
	}
}

template<bool Elf32>
void Encoder<Elf32>::add_relocations()
{
	for (size_t s = 1; s < object_.sections.size(); ++s)
	{
		const Section& from = object_.sections[s];
		if (from.relocations.empty())
			continue;
		OutputSection section = OutputSection();
		section.name = section_name(true, from.name);
		section.type = Elf32 ? kShtRel : kShtRela;
		section.flags = kShfInfoLink | (from.group != kNoGroup ? kShfGroup : 0);
		section.link = symtab_;
		section.info = content_index_[s];
		section.align = Elf32 ? 4 : 8;
		section.entry_size = Elf32 ? 8 : kRelaBytes;
		section.built.reserve(from.relocations.size() * section.entry_size);
		for (const Relocation& relocation : from.relocations)
		{
			const uint32_t index = symbol_index_[relocation.symbol];
			put_word(section.built, relocation.offset);
			if (Elf32)
			{
				if (index > 0xffffff)
					throw BackendError("i386 relocation symbol index exceeds 24 bits");
				put32(section.built, (index << 8) | i386_relocation(relocation.type).type);
			}
			else
			{
				put64(section.built, (static_cast<uint64_t>(index) << 32) | relocation.type);
				put64(section.built, static_cast<uint64_t>(relocation.addend));
			}
		}
		sections_.push_back(std::move(section));
	}
}

template<bool Elf32>
void Encoder<Elf32>::add_symbols()
{
	OutputSection table = OutputSection();
	table.name = name(".symtab", "");
	table.type = kShtSymtab;
	table.link = strtab_;
	table.info = first_global_;
	table.align = Elf32 ? 4 : 8;
	table.entry_size = Elf32 ? 16 : kSymbolBytes;
	OutputSection indexes = OutputSection();
	std::vector<uint32_t> order(symbol_count_, 0);
	// Omitted symbols map to entry zero, which is written separately.
	for (size_t i = 1; i < object_.symbols.size(); ++i)
		order[symbol_index_[i]] = static_cast<uint32_t>(i);
	table.built.reserve(table.entry_size * symbol_count_);
	table.built.resize(table.entry_size, 0);
	if (extended_)
		put32(indexes.built, 0);
	for (uint32_t k = 1; k < symbol_count_; ++k)
	{
		const Symbol& symbol = object_.symbols[order[k]];
		uint32_t index = symbol.section;
		bool escaped = false;
		if (index == kAbsoluteSection || index == kCommonSection)
			index = index == kAbsoluteSection ? kShnAbs : kShnCommon;
		else if (index != kUndefinedSection)
		{
			index = content_index_[index];
			escaped = index >= kShnLoreserve;
		}
		put32(table.built, symbol.name);
		if (Elf32)
		{
			// SHN_ABS can represent a signed assembler constant.
			put_word(table.built, index == kShnAbs ? static_cast<uint32_t>(symbol.value) : symbol.value);
			put_word(table.built, symbol.size);
		}
		table.built.push_back(static_cast<uint8_t>((binding_code(symbol.binding) << 4) | type_code(symbol.type)));
		table.built.push_back(static_cast<uint8_t>(symbol.visibility));
		put16(table.built, escaped ? kShnXindex : index);
		if (!Elf32)
		{
			put64(table.built, symbol.value);
			put64(table.built, symbol.size);
		}
		if (extended_)
			put32(indexes.built, escaped ? index : 0);
	}
	sections_.push_back(std::move(table));
	OutputSection strings = OutputSection();
	strings.name = name(".strtab", "");
	strings.type = kShtStrtab;
	strings.align = 1;
	assign_elf_string_bytes(strings.built, object_.strings);
	sections_.push_back(std::move(strings));
	if (extended_)
	{
		indexes.name = name(".symtab_shndx", "");
		indexes.type = kShtSymtabShndx;
		indexes.link = symtab_;
		indexes.align = 4;
		indexes.entry_size = 4;
		sections_.push_back(std::move(indexes));
	}
}

template<bool Elf32>
void Encoder<Elf32>::encode(std::vector<uint8_t>& out)
{
	number();
	sections_.push_back(OutputSection());
	add_groups();
	add_contents();
	add_relocations();
	add_symbols();
	OutputSection shstrtab = OutputSection();
	shstrtab.name = name(".shstrtab", "");
	shstrtab.type = kShtStrtab;
	shstrtab.align = 1;
	OutputSection stack = OutputSection();
	if (!has_stack_note_)
		stack.name = name(".note.GNU-stack", "");
	stack.type = kShtProgbits;
	stack.align = 1;
	assign_elf_string_bytes(shstrtab.built, names_);
	sections_.push_back(std::move(shstrtab));
	if (!has_stack_note_)
		sections_.push_back(std::move(stack));
	write(out);
}

template<bool Elf32>
void Encoder<Elf32>::put_word(std::vector<uint8_t>& out, uint64_t word)
{
	if (Elf32)
	{
		if (word > std::numeric_limits<uint32_t>::max())
			throw BackendError("ELF32 field exceeds 32 bits");
		put32(out, word);
	}
	else
		put64(out, word);
}

template<bool Elf32>
void Encoder<Elf32>::write_rel_addends(std::vector<uint8_t>& out) const
{
	for (size_t s = 1; s < object_.sections.size(); ++s)
	{
		const Section& section = object_.sections[s];
		for (const Relocation& relocation : section.relocations)
		{
			const uint8_t width = i386_relocation(relocation.type).width;
			if (relocation.offset > section.bytes.size() || width > section.bytes.size() - relocation.offset)
				throw BackendError("i386 relocation field lies outside section contents");
			const uint64_t offset = sections_[content_index_[s]].offset + relocation.offset;
			const uint64_t addend = static_cast<uint64_t>(relocation.addend);
			for (unsigned byte = 0; byte < width; ++byte)
				out[offset + byte] = static_cast<uint8_t>(addend >> (8 * byte));
		}
	}
}

template<bool Elf32>
void Encoder<Elf32>::write(std::vector<uint8_t>& out)
{
	// The header, each section's contents, then the section header table.
	const unsigned header_size = Elf32 ? 52 : kElfHeaderBytes;
	const unsigned section_header_size = Elf32 ? 40 : kSectionHeaderBytes;
	const uint64_t header_align = Elf32 ? 4 : 8;
	uint64_t position = header_size;
	for (size_t s = 1; s < sections_.size(); ++s)
	{
		OutputSection& section = sections_[s];
		if (section.bytes == nullptr && section.type != kShtNobits)
			section.size = section.built.size();
		const uint64_t align = section.align == 0 ? 1 : section.align;
		position = (position + align - 1) & ~(align - 1);
		section.offset = position;
		if (section.type != kShtNobits)
			position += section.size;
	}
	const uint64_t header_table = (position + header_align - 1) & ~(header_align - 1);
	const uint32_t count = static_cast<uint32_t>(sections_.size());
	if (count >= kShnLoreserve)
		sections_[0].size = count;
	if (shstrtab_ >= kShnLoreserve)
		sections_[0].link = shstrtab_;
	out.clear();
	const uint64_t image_size = header_table + uint64_t(section_header_size) * count;
	if (Elf32 && image_size > std::numeric_limits<uint32_t>::max())
		throw BackendError("ELF32 object exceeds the file size limit");
	out.reserve(image_size);
	put_elf_ident(out, Elf32 ? 1 : 2);
	put16(out, kEtRel);
	put16(out, Elf32 ? kEm386 : object_.architecture == target_model::Architecture::AArch64 ? kEmAArch64 : kEmX86_64);
	put32(out, 1);
	put_word(out, 0);
	put_word(out, 0);
	put_word(out, header_table);
	put32(out, 0);
	put16(out, header_size);
	put16(out, 0);
	put16(out, 0);
	put16(out, section_header_size);
	put16(out, count >= kShnLoreserve ? 0 : count);
	put16(out, shstrtab_ >= kShnLoreserve ? kShnXindex : shstrtab_);
	for (size_t s = 1; s < sections_.size(); ++s)
	{
		const OutputSection& section = sections_[s];
		if (section.type == kShtNobits)
			continue;
		out.resize(section.offset, 0);
		const std::vector<uint8_t>& bytes = section.bytes != nullptr ? *section.bytes : section.built;
		out.insert(out.end(), bytes.begin(), bytes.end());
	}
	if (Elf32)
		write_rel_addends(out);
	out.resize(header_table, 0);
	for (const OutputSection& section : sections_)
	{
		put32(out, section.name);
		put32(out, section.type);
		put_word(out, section.flags);
		put_word(out, 0);
		put_word(out, section.offset);
		put_word(out, section.size);
		put32(out, section.link);
		put32(out, section.info);
		put_word(out, section.align);
		put_word(out, section.entry_size);
	}
}

} // namespace

void encode_elf_object(const ObjectFile& object, std::vector<uint8_t>& out)
{
	if (object.architecture == target_model::Architecture::I386)
		Encoder<true>(object).encode(out);
	else
		Encoder<false>(object).encode(out);
}

bool write_elf_object(const ObjectFile& object, const std::string& path, std::string& error)
{
	std::vector<uint8_t> image;
	encode_elf_object(object, image);
	if (cxc::support::file_bytes::write(path.c_str(),image.data(),image.size())!=cxc::support::file_bytes::Status::ok)
	{
		error = "cannot write " + path;
		return false;
	}
	return true;
}

namespace {

namespace byte_output=cxc::support::byte_output;
#if __STDC_HOSTED__
using AssemblySink=std::ostream;
#else
using AssemblySink=cx::native::OutputStream;
#endif

void assembly_quote(AssemblySink& out,const char* first,size_t count)
{
    auto emit=[&](const char* data,std::size_t n){return byte_output::write_data(out,data,n);};
    auto raw_high=[](std::size_t)->std::size_t{return 1;};
    (void)cxc::support::emit_quoted_bytes(emit,first,count,cxc::support::QuoteControls::assembly_octal,raw_high);
}

void assembly_quote(AssemblySink& out,const std::string& text)
{
    assembly_quote(out,text.data(),text.size());
}

const char* aarch64_assembly_relocation(uint32_t type)
{
#define RELOCATION(type, name) \
	case aarch64::type: \
		return "R_AARCH64_" #name
	switch (type)
	{
		RELOCATION(Abs64, ABS64);
		RELOCATION(Abs32, ABS32);
		RELOCATION(Prel32, PREL32);
		RELOCATION(AdrPrelLo21, ADR_PREL_LO21);
		RELOCATION(AdrPrelPage21, ADR_PREL_PG_HI21);
		RELOCATION(AddLo12, ADD_ABS_LO12_NC);
		RELOCATION(Ldst8Lo12, LDST8_ABS_LO12_NC);
		RELOCATION(TestBranch14, TSTBR14);
		RELOCATION(CondBranch19, CONDBR19);
		RELOCATION(Jump26, JUMP26);
		RELOCATION(Call26, CALL26);
		RELOCATION(Ldst16Lo12, LDST16_ABS_LO12_NC);
		RELOCATION(Ldst32Lo12, LDST32_ABS_LO12_NC);
		RELOCATION(Ldst64Lo12, LDST64_ABS_LO12_NC);
		RELOCATION(Ldst128Lo12, LDST128_ABS_LO12_NC);
		RELOCATION(GotPage, ADR_GOT_PAGE);
		RELOCATION(GotLo12, LD64_GOT_LO12_NC);
		RELOCATION(TlsGotPage, TLSIE_ADR_GOTTPREL_PAGE21);
		RELOCATION(TlsGotLo12, TLSIE_LD64_GOTTPREL_LO12_NC);
		RELOCATION(TlsAddHi12, TLSLE_ADD_TPREL_HI12);
		RELOCATION(TlsAddLo12, TLSLE_ADD_TPREL_LO12_NC);
	default:
		return nullptr;
	}
#undef RELOCATION
}

const char* assembly_relocation(uint32_t type)
{
#define RELOCATION(name) \
	case name: \
		return #name
	switch (type)
	{
		RELOCATION(R_X86_64_NONE);
		RELOCATION(R_X86_64_64);
		RELOCATION(R_X86_64_PC32);
		RELOCATION(R_X86_64_PLT32);
		RELOCATION(R_X86_64_GOTPCREL);
		RELOCATION(R_X86_64_32);
		RELOCATION(R_X86_64_32S);
		RELOCATION(R_X86_64_16);
		RELOCATION(R_X86_64_PC16);
		RELOCATION(R_X86_64_8);
		RELOCATION(R_X86_64_PC8);
		RELOCATION(R_X86_64_GOTTPOFF);
		RELOCATION(R_X86_64_TPOFF32);
		RELOCATION(R_X86_64_PC64);
		RELOCATION(R_X86_64_GOTOFF64);
		RELOCATION(R_X86_64_GOTPC32);
		RELOCATION(R_X86_64_GOTPC64);
		RELOCATION(R_X86_64_GOTPCRELX);
		RELOCATION(R_X86_64_REX_GOTPCRELX);
	default:
		return nullptr;
	}
#undef RELOCATION
}

class AssemblyWriter
{
public:
	AssemblyWriter(const ObjectFile& object, AssemblySink& out);
	bool write(std::string& error);

private:
	void symbol(uint32_t index);
	void select_section(uint32_t index);
	void bytes(const Section& section, uint64_t first, uint64_t last);
	void contents(uint32_t index);
	std::string anchor(uint32_t section, uint64_t offset) const;
	bool relocations(uint32_t index, std::string& error);

	const ObjectFile& object_;
	AssemblySink& out_;
	std::vector<std::string> symbols_, sections_;
	std::vector<std::vector<uint32_t>> definitions_;
	std::vector<std::vector<AssemblyString>> strings_;
	std::vector<std::vector<const AssemblyFragment*>> fragments_;
	std::vector<std::vector<uint64_t>> anchors_;
};

AssemblyWriter::AssemblyWriter(const ObjectFile& object, AssemblySink& out)
	: object_(object), out_(out), symbols_(object.symbols.size()), sections_(object.sections.size()),
	  definitions_(object.sections.size()), strings_(object.sections.size()), fragments_(object.sections.size()),
	  anchors_(object.sections.size())
{
	cxc::support::BoundedHashOwner<std::string,cxc::support::HashUnit> used;
	for (uint32_t i = 1; i < object.symbols.size(); ++i)
	{
		symbols_[i] = object.symbol_name(i);
		used.get_or_insert(symbols_[i]);
		const uint32_t section = object.symbols[i].section;
		if (section < definitions_.size())
			definitions_[section].push_back(i);
	}
	size_t names = 0;
	auto local_name = [&]() {
		std::string name;
		do
			name = ".Lcppgm." + std::to_string(names++);
		while (!used.get_or_insert(name).inserted);
		return name;
	};
	std::vector<uint32_t> order_scratch;
	for (size_t i = 1; i < sections_.size(); ++i)
	{
		sections_[i] = local_name();
		auto& symbols = definitions_[i];
		if (!stable_elf_symbol_order(object.symbols, symbols, order_scratch))
			throw BackendError("invalid ELF symbol order input");
	}
	for (size_t i = 1; i < symbols_.size(); ++i)
		if (symbols_[i].empty())
			symbols_[i] = local_name();
	for (const AssemblyString& span : object.assembly_strings)
		strings_[span.section].push_back(span);
	for (const AssemblyFragment& fragment : object.assembly_fragments)
		fragments_[fragment.section].push_back(&fragment);
	for (uint32_t section = 1; section < sections_.size(); ++section)
	{
		if (fragments_[section].empty())
			continue;
		auto& offsets = anchors_[section];
		for (const Relocation& relocation : object.sections[section].relocations)
			offsets.push_back(relocation.offset);
		for (uint32_t id : definitions_[section])
		{
			const Symbol& symbol = object.symbols[id];
			if (symbol.size && symbol.value + symbol.size <= object.sections[section].size)
				offsets.push_back(symbol.value + symbol.size);
		}
		order_unique_elf_anchors(offsets);
	}
}

void AssemblyWriter::symbol(uint32_t index)
{
	const Symbol& symbol = object_.symbols[index];
	const std::string& name = symbols_[index];
	if (symbol.binding != Binding::Local)
	{
		(void)byte_output::write_report(out_,(symbol.binding == Binding::Global ? "\t.globl " : "\t.weak "));
		assembly_quote(out_, name);
		(void)byte_output::write_report(out_,'\n');
	}
	if (symbol.visibility != Visibility::Default)
	{
		const char* const visibility[] = { "", "\t.internal ", "\t.hidden ", "\t.protected " };
		(void)byte_output::write_report(out_,visibility[static_cast<unsigned>(symbol.visibility)]);
		assembly_quote(out_, name);
		(void)byte_output::write_report(out_,'\n');
	}
	const char* type = symbol.type == SymbolType::Function ? "function"
		: symbol.type == SymbolType::Object                ? "object"
		: symbol.type == SymbolType::Tls                   ? "tls_object"
														   : nullptr;
	if (type != nullptr)
	{
		(void)byte_output::write_report(out_,"\t.type ");
		assembly_quote(out_, name);
		(void)byte_output::write_report(out_,", @",type,'\n');
	}
	if (symbol.section == kUndefinedSection)
		return;
	if (symbol.section == kCommonSection || symbol.section == kAbsoluteSection)
	{
		(void)byte_output::write_report(out_,(symbol.section == kCommonSection ? "\t.comm " : "\t.set "));
		assembly_quote(out_, name);
		(void)byte_output::write_report(out_,", ");
		if (symbol.section == kCommonSection)
			(void)byte_output::write_report(out_,symbol.size,", ");
		(void)byte_output::write_report(out_,symbol.value,'\n');
		return;
	}
	if (symbol.value > object_.sections[symbol.section].size)
	{
		// GNU .set may deliberately put an alias beyond its section.
		(void)byte_output::write_report(out_,"\t.set ");
		assembly_quote(out_, name);
		(void)byte_output::write_report(out_,", ",sections_[symbol.section],'+',symbol.value,'\n');
	}
	else
	{
		assembly_quote(out_, name);
		(void)byte_output::write_report(out_,":\n");
	}
	if (symbol.size != 0)
	{
		(void)byte_output::write_report(out_,"\t.size ");
		assembly_quote(out_, name);
		(void)byte_output::write_report(out_,", ");
		if (!fragments_[symbol.section].empty() && symbol.value + symbol.size <= object_.sections[symbol.section].size)
		{
			(void)byte_output::write_report(out_,anchor(symbol.section, symbol.value + symbol.size),'-');
			assembly_quote(out_, name);
		}
		else
			(void)byte_output::write_report(out_,symbol.size);
		(void)byte_output::write_report(out_,'\n');
	}
}

void AssemblyWriter::select_section(uint32_t index)
{
	const Section& section = object_.sections[index];
	const uint64_t flags = section_flags(section);
	(void)byte_output::write_report(out_,"\t.section ");
	assembly_quote(out_, object_.string(section.name));
	(void)byte_output::write_report(out_,",\"");
	const char attributes[] = { 'a', 'w', 'x', 'M', 'S', 'T' };
	const uint64_t bits[] = { kShfAlloc, kShfWrite, kShfExecinstr, kShfMerge, kShfStrings, kShfTls };
	for (size_t i = 0; i < sizeof attributes; ++i)
		if (flags & bits[i])
			(void)byte_output::write_report(out_,attributes[i]);
	if (section.group != kNoGroup)
		(void)byte_output::write_report(out_,'G');
	const uint32_t type = section.elf_note ? kShtNote : section_type(section.kind);
	(void)byte_output::write_report(out_,"\",@",(type == kShtNobits             ? "nobits"
					: type == kShtInitArray ? "init_array"
					: type == kShtFiniArray ? "fini_array"
					: type == kShtNote      ? "note"
											: "progbits"));
	if (flags & kShfMerge)
		(void)byte_output::write_report(out_,',',merge_entry_size(section));
	if (section.group != kNoGroup)
	{
		(void)byte_output::write_report(out_,',');
		assembly_quote(out_, symbols_[object_.groups[section.group].signature]);
		(void)byte_output::write_report(out_,",comdat");
	}
	(void)byte_output::write_report(out_,",unique,",index,'\n');
	if (section.align > 1)
		(void)byte_output::write_report(out_,"\t.balign ",section.align,'\n');
	(void)byte_output::write_report(out_,sections_[index],":\n");
}

void AssemblyWriter::bytes(const Section& section, uint64_t first, uint64_t last)
{
	if (first == last)
		return;
	if (section.kind == SectionKind::Bss || section.kind == SectionKind::TlsBss)
	{
		(void)byte_output::write_report(out_,"\t.zero ",last - first,'\n');
		return;
	}
	while (object_.architecture == target_model::Architecture::AArch64 && section.kind == SectionKind::Text &&
		(first & 3) == 0 && first + 4 <= last)
	{
		const uint32_t word = uint32_t(section.bytes[first]) | (uint32_t(section.bytes[first + 1]) << 8) |
			(uint32_t(section.bytes[first + 2]) << 16) | (uint32_t(section.bytes[first + 3]) << 24);
		(void)byte_output::write_report(out_,"\t.inst 0x");
        (void)byte_output::write_hex_word(out_,word);
        (void)byte_output::write_report(out_,'\n');
		first += 4;
	}
	while (first < last)
	{
		(void)byte_output::write_report(out_,"\t.byte ",unsigned(section.bytes[first++]));
		for (unsigned i = 1; i < 16 && first < last; ++i)
			(void)byte_output::write_report(out_,',',unsigned(section.bytes[first++]));
		(void)byte_output::write_report(out_,'\n');
	}
}

void AssemblyWriter::contents(uint32_t index)
{
	const Section& section = object_.sections[index];
	const auto& definitions = definitions_[index];
	const auto& strings = strings_[index];
	const auto& fragments = fragments_[index];
	const auto& offsets = anchors_[index];
	size_t d = 0, s = 0, f = 0, a = 0;
	uint64_t at = 0;
	while (d < definitions.size() || s < strings.size() || f < fragments.size() || a < offsets.size())
	{
		const uint64_t definition = d < definitions.size() ? object_.symbols[definitions[d]].value : UINT64_MAX;
		const uint64_t string = s < strings.size() ? elf_string_start(at, strings[s].offset) : UINT64_MAX;
		const uint64_t fragment = f < fragments.size() ? fragments[f]->offset : UINT64_MAX;
		const uint64_t label = a < offsets.size() ? offsets[a] : UINT64_MAX;
		if (a < offsets.size() && label <= definition && label <= string && label <= fragment)
		{
			bytes(section, at, label);
			(void)byte_output::write_report(out_,anchor(index, label),":\n");
			at = label;
			++a;
		}
		else if (definition <= string && definition <= fragment)
		{
			const uint64_t next = elf_definition_end(definition, section.size);
			bytes(section, at, next);
			at = next;
			symbol(definitions[d++]);
		}
		else if (fragment <= string)
		{
			bytes(section, at, fragment);
			(void)byte_output::write_report(out_,fragments[f++]->text,'\n');
			at = fragment + 4;
		}
		else
		{
			bytes(section, at, string);
			const uint64_t end = strings[s].offset + strings[s].size;
			at = elf_string_limit(definition, end, fragment, label);
			s += at == end;
			(void)byte_output::write_report(out_,"\t.ascii ");
			assembly_quote(out_, reinterpret_cast<const char*>(section.bytes.data() + string), at - string);
			(void)byte_output::write_report(out_,'\n');
		}
	}
	bytes(section, at, section.size);
}

std::string AssemblyWriter::anchor(uint32_t section, uint64_t offset) const
{
	return sections_[section] + ".offset." + std::to_string(offset);
}

bool AssemblyWriter::relocations(uint32_t index, std::string& error)
{
	for (const Relocation& relocation : object_.sections[index].relocations)
	{
		const char* name = object_.architecture == target_model::Architecture::AArch64
			? aarch64_assembly_relocation(relocation.type)
			: assembly_relocation(relocation.type);
		if (name == nullptr)
		{
			error = "relocation has no assembly spelling";
			return false;
		}
		(void)byte_output::write_report(out_,"\t.reloc ");
		if (fragments_[index].empty())
			(void)byte_output::write_report(out_,sections_[index],'+',relocation.offset);
		else
			(void)byte_output::write_report(out_,anchor(index, relocation.offset));
		(void)byte_output::write_report(out_,", ",name);
		if (relocation.symbol != 0)
		{
			(void)byte_output::write_report(out_,", ");
			assembly_quote(out_, symbols_[relocation.symbol]);
			if (relocation.addend >= 0)
				(void)byte_output::write_report(out_,'+');
			(void)byte_output::write_report(out_,relocation.addend);
		}
		(void)byte_output::write_report(out_,'\n');
	}
	return true;
}

bool AssemblyWriter::write(std::string& error)
{
	std::vector<uint8_t> named;
	if (object_.architecture == target_model::Architecture::AArch64)
	{
		// Assembler directives can create undefined symbols even where no
		// relocation uses them. Emit the declarations that this listing names.
		named.resize(object_.symbols.size());
		mark_referenced_symbols(object_, named);
	}
	for (uint32_t i = 1; i < object_.symbols.size(); ++i)
		if ((object_.symbols[i].section == kUndefinedSection && (named.empty() || named[i])) ||
			object_.symbols[i].section >= kAbsoluteSection)
			symbol(i);
	for (uint32_t i = 1; i < object_.sections.size(); ++i)
	{
		select_section(i);
		contents(i);
		if (!relocations(i, error))
			return false;
	}
	(void)byte_output::write_report(out_,"\t.section .note.GNU-stack,\"\",@progbits\n");
	return true;
}

} // namespace

bool write_elf_assembly(const ObjectFile& object, const std::string& path, std::string& error)
{
    if(path=="-")
    {
        auto& sink=byte_output::stdout_sink();
        AssemblyWriter writer(object,sink);
        if(!writer.write(error))return false;
        if(byte_output::flush(sink))return true;
    }
    else
    {
#if __STDC_HOSTED__
        // Honest hosted maintenance path retains the actual standard file
        // stream (including its platform text-mode behavior).
        std::ofstream stream(path);
        if(stream)
        {
            AssemblyWriter writer(object,stream);
            if(!writer.write(error))return false;
            stream.close();
            if(stream)return true;
        }
#else
        // Selected Native FILE owner, explicit byte sink, checked flush
        // and exactly one close even when assembly generation fails.
        cxc::support::file_bytes::Owner file(path.c_str(),"wb");
        if(file)
        {
            bool generated=false,flushed=false;
            {
                cx::native::OutputStream sink(file.get());
                AssemblyWriter writer(object,sink);
                generated=writer.write(error);
                if(generated)flushed=byte_output::flush(sink);
            }
            const bool closed=file.close();
            if(!generated)return false;
            if(flushed&&closed)return true;
        }
#endif
    }
    error="cannot write "+path;
    return false;
}

} // namespace object
} // namespace native
