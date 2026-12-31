#include "native/object/host_unwind.h"

#include "native/x86/emitter.h"

namespace native {

namespace {

// DWARF register numbers (psABI 3.38) by x86 encoding.
const uint8_t kDwarfRegs[16] = { 0, 2, 1, 3, 7, 6, 4, 5, 8, 9, 10, 11, 12, 13, 14, 15 };
const uint8_t kDwarfRsp = 7;
const uint8_t kDwarfRbp = 6;
const uint8_t kDwarfReturn = 16;

enum : uint8_t
{
	DW_CFA_advance_loc = 0x40,
	DW_CFA_offset = 0x80,
	DW_CFA_restore = 0xc0,
	DW_CFA_nop = 0x00,
	DW_CFA_advance_loc1 = 0x02,
	DW_CFA_advance_loc2 = 0x03,
	DW_CFA_advance_loc4 = 0x04,
	DW_CFA_remember_state = 0x0a,
	DW_CFA_restore_state = 0x0b,
	DW_CFA_def_cfa = 0x0c,
	DW_CFA_def_cfa_register = 0x0d,
	DW_CFA_def_cfa_offset = 0x0e,
	DW_CFA_GNU_args_size = 0x2e
};

// Pointer encodings (LSB: DW_EH_PE_*).
const uint8_t kPcrelSdata4 = 0x1b;
const uint8_t kIndirectPcrelSdata4 = 0x9b;
const uint8_t kOmit = 0xff;
const uint8_t kUleb128 = 0x01;

void put_uleb(std::vector<uint8_t>& out, uint64_t value, unsigned bytes = 0)
{
	unsigned written = 0;
	do
	{
		uint8_t byte = value & 0x7f;
		value >>= 7;
		++written;
		if (value != 0 || written < bytes)
			byte |= 0x80;
		out.push_back(byte);
	} while (value != 0 || written < bytes);
}

// SLEB128, padded to `bytes` with sign continuation bytes when given.
void put_sleb(std::vector<uint8_t>& out, int64_t value, unsigned bytes = 0)
{
	unsigned written = 0;
	for (;;)
	{
		uint8_t byte = value & 0x7f;
		value >>= 7;
		++written;
		const bool done = (value == 0 && !(byte & 0x40)) || (value == -1 && (byte & 0x40));
		if (done && written >= bytes)
		{
			out.push_back(byte);
			return;
		}
		out.push_back(byte | 0x80);
	}
}

unsigned uleb_size(uint64_t value)
{
	unsigned size = 1;
	while (value >= 0x80)
	{
		value >>= 7;
		++size;
	}
	return size;
}

unsigned sleb_size(int64_t value)
{
	unsigned size = 1;
	while (value < -64 || value > 63)
	{
		value >>= 7;
		++size;
	}
	return size;
}

void put32(std::vector<uint8_t>& out, uint32_t value)
{
	for (unsigned k = 0; k < 4; ++k)
		out.push_back(static_cast<uint8_t>(value >> (8 * k)));
}

void patch32(std::vector<uint8_t>& out, size_t at, uint32_t value)
{
	for (unsigned k = 0; k < 4; ++k)
		out[at + k] = static_cast<uint8_t>(value >> (8 * k));
}

// Pads a CIE or FDE that starts at `start` to a multiple of 8 bytes and
// sets its length field.
void finish_entry(std::vector<uint8_t>& out, size_t start)
{
	while ((out.size() - start) % 8 != 0)
		out.push_back(DW_CFA_nop);
	patch32(out, start, static_cast<uint32_t>(out.size() - start - 4));
}

void initial_cfi(const CieDescription& description, std::vector<uint8_t>& out)
{
	if (description.initial)
	{
		out.push_back(DW_CFA_def_cfa);
		const bool i386 = description.address_bytes == 4;
		put_uleb(out, i386 ? 4 : kDwarfRsp);
		put_uleb(out, description.address_bytes);
		out.push_back(DW_CFA_offset | (i386 ? 8 : kDwarfReturn));
		put_uleb(out, 1);
	}
	out.insert(out.end(), description.initial_rules.begin(), description.initial_rules.end());
}

struct Cursor
{
	std::vector<uint8_t>& out;
	uint32_t at;

	void advance(uint32_t to)
	{
		const uint32_t delta = to - at;
		if (delta == 0)
			return;
		if (delta < 0x40)
			out.push_back(static_cast<uint8_t>(DW_CFA_advance_loc | delta));
		else if (delta < 0x100)
		{
			out.push_back(DW_CFA_advance_loc1);
			out.push_back(static_cast<uint8_t>(delta));
		}
		else if (delta < 0x10000)
		{
			out.push_back(DW_CFA_advance_loc2);
			out.push_back(static_cast<uint8_t>(delta));
			out.push_back(static_cast<uint8_t>(delta >> 8));
		}
		else
		{
			out.push_back(DW_CFA_advance_loc4);
			put32(out, delta);
		}
		at = to;
	}
};

} // namespace

uint32_t encode_cie(bool personality, std::vector<uint8_t>& out)
{
	CieDescription description;
	description.personality = personality;
	description.lsda_encoding = personality ? 0x1b : 0xff;
	return encode_cie(description, out);
}

uint32_t encode_cie(const CieDescription& description, std::vector<uint8_t>& out)
{
	const bool personality = description.personality;
	const size_t start = out.size();
	put32(out, 0);
	put32(out, 0); // CIE id
	out.push_back(1);
	char augmentation[8];
	unsigned length = 0;
	augmentation[length++] = 'z';
	if (personality)
		augmentation[length++] = 'P';
	if (description.lsda_encoding != 0xff)
		augmentation[length++] = 'L';
	augmentation[length++] = 'R';
	if (description.signal)
		augmentation[length++] = 'S';
	for (unsigned i = 0; i < length; ++i)
		out.push_back(static_cast<uint8_t>(augmentation[i]));
	out.push_back(0);
	put_uleb(out, 1);
	put_sleb(out, -int(description.address_bytes));
	out.push_back(static_cast<uint8_t>(description.return_column));
	uint32_t field = 0;
	put_uleb(out,
		1 + (description.lsda_encoding != 0xff ? 1 : 0) +
			(personality ? 1 + unwind_pointer_bytes(description.personality_encoding, description.address_bytes) : 0));
	if (personality)
	{
		out.push_back(description.personality_encoding);
		field = static_cast<uint32_t>(out.size());
		for (unsigned i = 0; i < unwind_pointer_bytes(description.personality_encoding, description.address_bytes); ++i)
			out.push_back(0);
	}
	if (description.lsda_encoding != 0xff)
		out.push_back(description.lsda_encoding);
	out.push_back(kPcrelSdata4);
	initial_cfi(description, out);
	finish_entry(out, start);
	return field;
}

void encode_debug_cie(const CieDescription& description, std::vector<uint8_t>& out)
{
	const size_t start = out.size();
	put32(out, 0);
	put32(out, UINT32_MAX);
	out.push_back(1);
	if (description.signal)
		out.push_back('S');
	out.push_back(0);
	put_uleb(out, 1);
	put_sleb(out, -int(description.address_bytes));
	out.push_back(static_cast<uint8_t>(description.return_column));
	initial_cfi(description, out);
	finish_entry(out, start);
}

// Without a frame pointer (UnwindFacts::frameless) the CFA stays RSP +
// the bytes below the return address: each push, then `reserve`, and in
// the body a call's argument area while it is open; each epilogue
// releases the reserve and pops the saves back.
void encode_frameless_instructions(const UnwindFacts& facts, bool lsda, std::vector<uint8_t>& out)
{
	Cursor cursor = { out, 0 };
	// Each prologue: the saves' pushes, then the reservation. A
	// shrink-wrapped function's code before its first has the entry's
	// rules; a later one starts from them again (the code before it ended
	// with the body's). Returns the bytes below the return address.
	std::vector<UnwindFacts::Prologue> prologues = facts.prologues;
	if (prologues.empty())
	{
		UnwindFacts::Prologue only = { 0, facts.reserve_end, {} };
		for (size_t k = 0; k < facts.saves.size() && k < 13; ++k)
			only.save_end[k] = facts.saves[k].end;
		prologues.push_back(only);
	}
	auto prologue = [&](const UnwindFacts::Prologue& at, bool later) {
		if (later)
		{
			cursor.advance(at.start);
			out.push_back(DW_CFA_def_cfa_offset);
			put_uleb(out, 8);
			for (const UnwindFacts::Save& save : facts.saves)
				out.push_back(static_cast<uint8_t>(DW_CFA_restore | kDwarfRegs[save.reg]));
		}
		uint32_t below = 8;
		// [virtual rbp + offset] is CFA - 16 + offset.
		for (size_t k = 0; k < facts.saves.size() && k < 13; ++k)
		{
			const UnwindFacts::Save& save = facts.saves[k];
			cursor.advance(at.save_end[k]);
			below += 8;
			out.push_back(DW_CFA_def_cfa_offset);
			put_uleb(out, below);
			out.push_back(static_cast<uint8_t>(DW_CFA_offset | kDwarfRegs[save.reg]));
			put_uleb(out, static_cast<uint32_t>(16 - save.offset) / 8);
		}
		below += facts.reserve;
		if (facts.reserve != 0)
		{
			cursor.advance(at.reserve_end);
			out.push_back(DW_CFA_def_cfa_offset);
			put_uleb(out, below);
		}
		return below;
	};
	const uint32_t body = prologue(prologues[0], false);
	// The later prologues lie among the body's code, in address order.
	size_t next_prologue = 1;
	// The body's rules hold up to each epilogue (the previous one's code
	// ends with its restore): they are remembered where the cursor is.
	auto epilogue = [&](const uint32_t* pop_end, uint32_t released_end, uint32_t ret_end, uint32_t thunk_capture,
						bool more) {
		if (body == 8 && thunk_capture == 0)
			return;
		if (more)
			out.push_back(DW_CFA_remember_state);
		uint32_t at = body;
		if (facts.reserve != 0)
		{
			cursor.advance(released_end);
			at -= facts.reserve;
			out.push_back(DW_CFA_def_cfa_offset);
			put_uleb(out, at);
		}
		for (size_t k = facts.saves.size(); k-- > 0;)
		{
			const size_t popped = facts.saves.size() - 1 - k; // pops run rbx first: the last save first
			cursor.advance(pop_end[popped]);
			at -= 8;
			out.push_back(DW_CFA_def_cfa_offset);
			put_uleb(out, at);
			out.push_back(static_cast<uint8_t>(DW_CFA_restore | kDwarfRegs[facts.saves[k].reg]));
		}
		if (thunk_capture != 0)
		{
			cursor.advance(thunk_capture);
			out.push_back(DW_CFA_def_cfa_offset);
			put_uleb(out, 16);
		}
		if (more)
		{
			cursor.advance(ret_end);
			out.push_back(DW_CFA_restore_state);
		}
	};
	// The body's argument areas, the later prologues and, where a landing
	// pad catches a call, its argument bytes (DW_CFA_GNU_args_size, as with
	// a frame pointer: the pad runs with the area released), in address
	// order with the epilogues; none lies inside an epilogue's code.
	size_t next_adjust = 0;
	size_t next_call = 0;
	uint32_t args = 0;
	auto body_events = [&](uint32_t before) {
		for (;;)
		{
			while (next_call < facts.calls.size())
			{
				const UnwindFacts::CallSite& call = facts.calls[next_call];
				if (lsda && call.landing != 0 && call.args != args &&
					(facts.ret_end == 0 || call.begin < facts.ret_end))
					break;
				++next_call;
			}
			const uint32_t adjust = next_adjust < facts.adjusts.size() ? facts.adjusts[next_adjust].end : 0xffffffffu;
			const uint32_t call = next_call < facts.calls.size() ? facts.calls[next_call].begin : 0xffffffffu;
			const uint32_t entered = next_prologue < prologues.size() ? prologues[next_prologue].start : 0xffffffffu;
			if (adjust >= before && call >= before && entered >= before)
				return;
			if (entered <= adjust && entered <= call)
				prologue(prologues[next_prologue++], true);
			else if (adjust <= call)
			{
				cursor.advance(adjust);
				out.push_back(DW_CFA_def_cfa_offset);
				put_uleb(out, body + facts.adjusts[next_adjust].args);
				++next_adjust;
			}
			else
			{
				cursor.advance(call);
				out.push_back(DW_CFA_GNU_args_size);
				put_uleb(out, facts.calls[next_call].args);
				args = facts.calls[next_call].args;
				++next_call;
			}
		}
	};
	// The duplicated epilogues, then the shared one; an epilogue's first
	// rule follows the release (or its first pop).
	for (size_t r = 0; r < facts.returns.size() + (facts.ret_end != 0); ++r)
	{
		const bool shared = r == facts.returns.size();
		const uint32_t* pop_end = shared ? facts.pop_end : facts.returns[r].pop_end;
		const uint32_t released_end = shared ? facts.leave_end : facts.returns[r].leave_end;
		body_events(facts.reserve != 0 || facts.saves.empty() ? released_end : pop_end[0]);
		const uint32_t end = shared ? facts.ret_end : facts.returns[r].ret_end;
		epilogue(pop_end, released_end, end, shared ? 0u : facts.returns[r].thunk_capture, facts.size > end);
	}
	// Without a shared epilogue, calls and argument areas can continue
	// after the last duplicated return (for example in a cleanup landing).
	if (facts.ret_end == 0)
		body_events(0xffffffffu);
}

void encode_frame_instructions(const UnwindFacts& facts, bool lsda, std::vector<uint8_t>& out)
{
	if (facts.frameless)
	{
		encode_frameless_instructions(facts, lsda, out);
		return;
	}
	Cursor cursor = { out, 0 };
	if (facts.frame_end == 0)
		return;
	cursor.advance(facts.push_end);
	out.push_back(DW_CFA_def_cfa_offset);
	put_uleb(out, 16);
	out.push_back(DW_CFA_offset | kDwarfRbp);
	put_uleb(out, 2);
	cursor.advance(facts.frame_end);
	out.push_back(DW_CFA_def_cfa_register);
	put_uleb(out, kDwarfRbp);
	// [rbp + offset] is CFA - 16 + offset.
	for (const UnwindFacts::Save& save : facts.saves)
	{
		cursor.advance(save.end);
		out.push_back(static_cast<uint8_t>(DW_CFA_offset | kDwarfRegs[save.reg]));
		put_uleb(out, static_cast<uint32_t>(16 - save.offset) / 8);
	}
	// Each epilogue: after its `leave` the CFA is RSP + 8 and the saved
	// registers hold their callers' values; code after its `ret` (another
	// block, the resume terminal) has the body's rules again.
	auto epilogue = [&](uint32_t leave_end, uint32_t ret_end, uint32_t thunk_capture, bool more) {
		cursor.advance(leave_end);
		if (more)
			out.push_back(DW_CFA_remember_state);
		out.push_back(DW_CFA_def_cfa);
		put_uleb(out, kDwarfRsp);
		put_uleb(out, 8);
		out.push_back(DW_CFA_restore | kDwarfRbp);
		for (const UnwindFacts::Save& save : facts.saves)
			out.push_back(static_cast<uint8_t>(DW_CFA_restore | kDwarfRegs[save.reg]));
		if (thunk_capture != 0)
		{
			cursor.advance(thunk_capture);
			out.push_back(DW_CFA_def_cfa_offset);
			put_uleb(out, 16);
		}
		if (more)
		{
			cursor.advance(ret_end);
			out.push_back(DW_CFA_restore_state);
		}
	};
	// The duplicated epilogues and the calls' argument sizes, in address
	// order (the cursor only advances).
	uint32_t args = 0;
	size_t next_return = 0;
	for (const UnwindFacts::CallSite& call : facts.calls)
	{
		while (next_return < facts.returns.size() && facts.returns[next_return].leave_end <= call.begin)
		{
			epilogue(facts.returns[next_return].leave_end, facts.returns[next_return].ret_end,
				facts.returns[next_return].thunk_capture, facts.size > facts.returns[next_return].ret_end);
			++next_return;
		}
		if (!lsda || call.landing == 0 || call.args == args || (facts.ret_end != 0 && call.begin >= facts.ret_end))
			continue;
		cursor.advance(call.begin);
		out.push_back(DW_CFA_GNU_args_size);
		put_uleb(out, call.args);
		args = call.args;
	}
	for (; next_return < facts.returns.size(); ++next_return)
		epilogue(facts.returns[next_return].leave_end, facts.returns[next_return].ret_end,
			facts.returns[next_return].thunk_capture, facts.size > facts.returns[next_return].ret_end);
	if (facts.ret_end != 0)
		epilogue(facts.leave_end, facts.ret_end, 0, facts.size > facts.ret_end);
}

unsigned unwind_pointer_bytes(uint8_t encoding, uint8_t address_bytes)
{
	if (encoding == 0xff)
		return 0;
	const uint8_t format = encoding & 15;
	return format == 0 ? address_bytes : format == 4 || format == 12 ? 8 : format == 3 || format == 11 ? 4 : 0;
}

void encode_fde(uint32_t cie, uint32_t code_bytes, bool lsda, const uint8_t* instructions, size_t count,
	std::vector<uint8_t>& out, uint32_t& pc_field, uint32_t& lsda_field)
{
	FdeDescription description;
	description.cie = cie;
	description.code_bytes = code_bytes;
	description.lsda_encoding = lsda ? 0x1b : 0xff;
	encode_fde(description, instructions, count, out, pc_field, lsda_field);
}

void encode_fde(const FdeDescription& description, const uint8_t* instructions, size_t count, std::vector<uint8_t>& out,
	uint32_t& pc_field, uint32_t& lsda_field)
{
	const size_t start = out.size();
	put32(out, 0);
	put32(out, static_cast<uint32_t>(out.size() - description.cie));
	pc_field = static_cast<uint32_t>(out.size());
	put32(out, 0);
	put32(out, description.code_bytes);
	const unsigned lsda_bytes = unwind_pointer_bytes(description.lsda_encoding, description.address_bytes);
	put_uleb(out, lsda_bytes);
	lsda_field = 0;
	if (description.lsda_encoding != 0xff)
	{
		lsda_field = static_cast<uint32_t>(out.size());
		for (unsigned i = 0; i < lsda_bytes; ++i)
			out.push_back(0);
	}
	out.insert(out.end(), instructions, instructions + count);
	finish_entry(out, start);
}

uint32_t encode_debug_fde(
	uint32_t code_bytes, const uint8_t* instructions, size_t count, std::vector<uint8_t>& out, uint8_t address_bytes)
{
	const size_t start = out.size();
	put32(out, 0);
	const uint32_t cie_field = static_cast<uint32_t>(out.size());
	put32(out, 0);
	put32(out, 0);
	if (address_bytes == 8)
		put32(out, 0);
	put32(out, code_bytes);
	if (address_bytes == 8)
		put32(out, 0);
	out.insert(out.end(), instructions, instructions + count);
	finish_entry(out, start);
	return cie_field;
}

bool encode_lsda(const std::vector<machine::ExceptionCallSite>& calls, const std::vector<uint32_t>& pads,
	const machine::ExceptionTables& eh, std::vector<uint8_t>& out, std::vector<LsdaTypeField>& types,
	LsdaScratch& scratch)
{
	std::vector<uint8_t>& used = scratch.used;
	used.assign(eh.landings.size(), 0);
	bool landed = false;
	for (const machine::ExceptionCallSite& call : calls)
		if (call.landing != 0)
		{
			used[call.landing - 1] = 1;
			landed = true;
		}
	if (!landed)
		return false;
	// Action records interned by (filter, next record + 1), each chain
	// built from its end; a chain that is only a cleanup is action 0.
	typedef LsdaScratch::Record Record;
	std::vector<Record>& records = scratch.records;
	records.clear();
	scratch.index.clear(eh.filters.size());
	FlatMap<uint64_t, uint32_t, LsdaScratch::KeyHash>& index = scratch.index;
	std::vector<uint32_t>& first = scratch.first;
	first.assign(eh.landings.size(), 0);
	bool typed = false;
	for (size_t l = 0; l < eh.landings.size(); ++l)
	{
		const EhLanding& landing = eh.landings[l];
		if (!used[l] || landing.count == 0 || (landing.count == 1 && eh.filters[landing.first] == 0))
			continue;
		uint32_t next = 0;
		for (uint32_t c = landing.count; c-- > 0;)
		{
			const int32_t filter = eh.filters[landing.first + c];
			typed = typed || filter != 0;
			const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(filter)) << 32) | next;
			if (const uint32_t* known = index.find(key))
				next = *known;
			else
			{
				records.push_back(Record{ filter, next });
				next = static_cast<uint32_t>(records.size());
				index.insert(key, next);
			}
		}
		first[l] = next;
	}
	// Record positions: a record's displacement to the next one depends on
	// the sizes before it; sizes only grow until they fit (a shorter value
	// is padded).
	std::vector<uint32_t>& position = scratch.position;
	std::vector<uint32_t>& size = scratch.size;
	position.assign(records.size(), 0);
	size.assign(records.size(), 0);
	for (size_t r = 0; r < records.size(); ++r)
		size[r] = sleb_size(records[r].filter) + 1;
	auto displacement = [&](size_t r) {
		return records[r].next == 0
			? 0
			: static_cast<int64_t>(position[records[r].next - 1]) - (position[r] + sleb_size(records[r].filter));
	};
	for (bool changed = true; changed;)
	{
		changed = false;
		uint32_t at = 0;
		for (size_t r = 0; r < records.size(); ++r)
		{
			position[r] = at;
			at += size[r];
		}
		for (size_t r = 0; r < records.size(); ++r)
		{
			const uint32_t needed = sleb_size(records[r].filter) + sleb_size(displacement(r));
			if (needed > size[r])
			{
				size[r] = needed;
				changed = true;
			}
		}
	}
	std::vector<uint8_t>& rest = scratch.rest;
	std::vector<uint8_t>& sites = scratch.sites;
	rest.clear();
	sites.clear();
	const machine::ExceptionCallSite* open = nullptr;
	uint32_t open_end = 0;
	auto flush = [&]() {
		if (open == nullptr)
			return;
		put_uleb(sites, open->begin);
		put_uleb(sites, open_end - open->begin);
		put_uleb(sites, open->landing == 0 ? 0 : pads[open->landing - 1]);
		const uint32_t record = open->landing == 0 ? 0 : first[open->landing - 1];
		put_uleb(sites, record == 0 ? 0 : position[record - 1] + 1);
	};
	for (const machine::ExceptionCallSite& call : calls)
	{
		// Landings with the same pad have the same chain.
		if (open != nullptr && open->landing == call.landing)
		{
			open_end = call.end;
			continue;
		}
		flush();
		open = &call;
		open_end = call.end;
	}
	flush();
	rest.push_back(kUleb128);
	put_uleb(rest, sites.size());
	rest.insert(rest.end(), sites.begin(), sites.end());
	for (size_t r = 0; r < records.size(); ++r)
	{
		put_sleb(rest, records[r].filter);
		put_sleb(rest, displacement(r), size[r] - sleb_size(records[r].filter));
	}
	const uint32_t entries = typed ? static_cast<uint32_t>(eh.types.size()) : 0;
	const size_t start = out.size();
	out.push_back(kOmit);
	if (entries == 0 && (!typed || eh.specs.empty()))
	{
		out.push_back(kOmit);
		out.insert(out.end(), rest.begin(), rest.end());
		return true;
	}
	// The type table ends 4-aligned from the LSDA's start; TTBase's own
	// ULEB128 size affects that, so it may be padded.
	unsigned base_bytes = 1;
	uint32_t padding = 0;
	uint64_t base = 0;
	for (;;)
	{
		const uint64_t before_table = 2 + base_bytes + rest.size();
		padding = static_cast<uint32_t>((4 - before_table % 4) % 4);
		base = rest.size() + padding + 4ull * entries;
		if (uleb_size(base) <= base_bytes)
			break;
		base_bytes = uleb_size(base);
	}
	out.push_back(kIndirectPcrelSdata4);
	put_uleb(out, base, base_bytes);
	out.insert(out.end(), rest.begin(), rest.end());
	out.insert(out.end(), padding, 0);
	const size_t table = out.size();
	out.insert(out.end(), 4ull * entries, 0);
	// The exception specifications' lists after TTBase.
	out.insert(out.end(), eh.specs.begin(), eh.specs.end());
	// Entry k (from 1) is the k-th 4-byte field below TTBase.
	for (uint32_t k = 1; k <= entries; ++k)
	{
		const uint32_t type = eh.types[k - 1];
		if (type != lowir::kNoId)
			types.push_back(LsdaTypeField{ static_cast<uint32_t>(table + 4ull * (entries - k) - start), type });
	}
	return true;
}

} // namespace native
