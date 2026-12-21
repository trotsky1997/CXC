// SPDX-License-Identifier: Apache-2.0
// Local synchronous stack capture for the CXC x86-64 standalone runtime.
// Frames contain return addresses, starting at the immediate caller.
// This is a diagnostic walk. It neither runs cleanups nor transfers control.
using word = __UINTPTR_TYPE__;
using usize = __SIZE_TYPE__;

#if defined(_WIN64)
extern "C" __declspec(dllimport) unsigned short __stdcall
RtlCaptureStackBackTrace(unsigned long, unsigned long, void**, unsigned long*);
extern "C" [[gnu::noinline]] usize cxcunwind_capture(void** output, usize size, usize skip) noexcept
{
	if (!output || !size || skip >= 65535)
		return 0;
	const auto count = static_cast<unsigned long>(size > 65535 ? 65535 : size);
	return RtlCaptureStackBackTrace(static_cast<unsigned long>(skip + 1), count, output, nullptr);
}
#elif defined(__linux__) && defined(__x86_64__)
extern "C" bool cxcrt_frame_bounds(word*, usize*, word*, word*, word, word*) noexcept;

namespace
{
// The static driver produces an ELF .eh_frame_hdr binary search table,
// PC-relative 32-bit FDE addresses and zR CIEs. Stop at unsupported tables
// or opcodes. Never infer a caller by scanning for plausible addresses.
struct Input
{
	word pos, end;
	bool good = true;

	usize read(unsigned n)
	{
		if (!good || pos > end || n > end - pos || n > 8)
		{
			good = false;
			return 0;
		}
		usize x = 0;
		__builtin_memcpy(&x, reinterpret_cast<const void*>(pos), n);
		pos += n;
		return x;
	}

	// Offsets and register indices in this ABI are at most 32 bits.
	long leb(bool sign = false)
	{
		long value = 0;
		for (unsigned shift = 0; shift <= 28; shift += 7)
		{
			const long c = long(read(1));
			value |= (c & 127) << shift;
			if (!(c & 128))
				return sign && (c & 64) ? value - (1L << (shift + 7)) : value;
		}
		good = false;
		return 0;
	}

	bool advance(usize n)
	{
		if (!good || pos > end || n > end - pos)
			return good = false;
		pos += n;
		return true;
	}
};

struct Image
{
	word table, length, floor, limit, stack_top;

	bool record(word pos, Input& result) const
	{
		if (pos < floor || pos >= limit)
			return false;
		Input entry{pos, limit};
		const usize n = entry.read(4);
		if (!entry.good || n < 4 || n > limit - entry.pos || n == 0xffffffff)
			return false;
		result = Input{entry.pos, entry.pos + n};
		return true;
	}

	bool lookup(word pc, Input& common, Input& frame) const
	{
		Input header{table, table + length};
		if (header.read(4) != 0x3b031b01 || !header.advance(4))
			return false;
		usize first = 0, last = header.read(4);
		if (!header.good || last > (header.end - header.pos) / 8)
			return false;
		while (first < last)
		{
			const auto i = first + (last - first) / 2;
			Input pair{header.pos + i * 8, header.end};
			const word start = table + static_cast<int>(pair.read(4));
			if (pc < start)
				last = i;
			else
				first = i + 1;
		}
		if (!first)
			return false;
		Input offset{header.pos + first * 8 - 4, header.end};
		if (!record(table + static_cast<int>(offset.read(4)), frame))
			return false;
		const auto field = frame.pos;
		const auto backwards = frame.read(4);
		return frame.good && backwards && backwards <= field - floor && record(field - backwards, common);
	}
};

constexpr unsigned stack = 7, ip = 16, nregs = ip + 1;
struct Registers
{
	word r[nregs]{};
	unsigned known = 0;

	bool has(unsigned i) const { return i < nregs && (known & (1u << i)); }
	void save(unsigned i, word value) { r[i] = value; known |= 1u << i; }
};

enum Kind : unsigned { same, unavailable, saved, reg, value };
struct Rule
{
	Kind kind;
	int argument;
};

struct Row
{
	unsigned base = nregs;
	int displacement = 0;
	Rule rules[nregs]{};

	bool set(long i, Kind kind, long argument = 0)
	{
		if (i < 0 || i >= nregs || argument < -0x7fffffff || argument > 0x7fffffff)
			return false;
		rules[i] = {kind, static_cast<int>(argument)};
		return true;
	}

	bool apply(Registers& regs, word top) const
	{
		if (!regs.has(base) || rules[ip].kind == same || rules[ip].kind == unavailable)
			return false;
		const auto sp = regs.r[stack];
		const auto cfa = regs.r[base] + displacement;
		if (cfa <= sp || cfa > top || cfa % 8)
			return false;
		Registers caller = regs;
		for (unsigned i = 0; i < nregs; ++i)
		{
			const auto [kind, arg] = rules[i];
			switch (kind)
			{
			case same: break;
			case unavailable: caller.known &= ~(1u << i); break;
			case reg:
				if (!regs.has(unsigned(arg)))
					return false;
				caller.save(i, regs.r[arg]);
				break;
			case value: caller.save(i, cfa + arg); break;
			case saved:
			{
				const word address = cfa + arg;
				if (address < sp || address > top - sizeof(word))
					return false;
				word restored;
				__builtin_memcpy(&restored, reinterpret_cast<const void*>(address), sizeof(word));
				caller.save(i, restored);
				break;
			}
			}
		}
		caller.save(stack, cfa);
		regs = caller;
		return true;
	}
};

bool decode(Input in, usize distance, const Row& initial, Row& row)
{
	Row saved_rows[8];
	unsigned depth = 0;
	while (in.good && in.pos < in.end)
	{
		const auto code = in.read(1);
		const unsigned operand = code & 63;
		if (code >= 0x40 && code < 0x80)
		{
			if (operand > distance)
				break;
			distance -= operand;
		}
		else if (code >= 0x80 && code < 0xc0) // DW_CFA_offset
		{
			if (!row.set(operand, saved, -8 * in.leb()))
				return false;
		}
		else if (code >= 0xc0) // DW_CFA_restore
		{
			if (operand >= nregs)
				return false;
			row.rules[operand] = initial.rules[operand];
		}
		else switch (code)
		{
		case 0: break;
		case 2: case 3: case 4: // advance_loc1, advance_loc2, advance_loc4
		{
			const auto n = in.read(1u << (code - 2));
			if (n > distance)
				return in.good;
			distance -= n;
			break;
		}
		case 5: case 17: case 20: case 21:
		{
			const long target = in.leb();
			const long offset = -8 * in.leb(code == 17 || code == 21);
			if (!row.set(target, code >= 20 ? value : saved, offset))
				return false;
			break;
		}
		case 6:
		{
			const long i = in.leb();
			if (i >= nregs)
				return false;
			row.rules[i] = initial.rules[i];
			break;
		}
		case 7: case 8:
			if (!row.set(in.leb(), code == 7 ? unavailable : same))
				return false;
			break;
		case 9:
		{
			const long target = in.leb();
			if (!row.set(target, reg, in.leb()))
				return false;
			break;
		}
		case 10: // remember_state
			if (depth == 8)
				return false;
			saved_rows[depth++] = row;
			break;
		case 11:
			if (!depth)
				return false;
			row = saved_rows[--depth];
			break;
		case 12: case 13: case 14: case 18: case 19:
			if (code != 14 && code != 19)
			{
				const long base = in.leb();
				if (base >= nregs)
					return false;
				row.base = unsigned(base);
			}
			if (code != 13)
			{
				const long offset = code < 18 ? in.leb() : -8 * in.leb(true);
				if (offset < -0x7fffffff || offset > 0x7fffffff)
					return false;
				row.displacement = int(offset);
			}
			break;
		case 0x2e: in.leb(); break; // GNU_args_size
		default: return false;
		}
	}
	return in.good;
}

bool step(const Image& image, Registers& regs)
{
	const word pc = regs.r[ip] - 1;
	Input cie{}, fde{};
	if (!image.lookup(pc, cie, fde))
		return false;
	if (cie.read(4) != 0 || cie.read(1) != 1 || cie.read(3) != 0x00527a || // CIE v1, "zR"
	    cie.leb() != 1 || cie.leb(true) != -8 || cie.read(1) != ip ||
	    cie.leb() != 1 || cie.read(1) != 0x1b || !cie.good)
		return false;
	const auto field = fde.pos;
	const auto start = field + static_cast<int>(fde.read(4));
	const auto extent = fde.read(4);
	if (pc < start || pc - start >= extent || !fde.advance(fde.leb()))
		return false;
	Row initial;
	if (!decode(cie, ~usize(0), Row{}, initial))
		return false;
	Row current = initial;
	return decode(fde, pc - start, initial, current) && current.apply(regs, image.stack_top);
}
}

// Snapshot the call site before any C++ prologue spills registers. The first
// three arguments are already in RDI, RSI and RDX. RCX carries our snapshot.
asm(".text\n"
    ".globl cxcunwind_capture\n"
    ".type cxcunwind_capture,@function\n"
    "cxcunwind_capture:\n"
    "sub $72,%rsp\n"
    "mov %rbx,(%rsp)\n"
    "mov %rbp,8(%rsp)\n"
    "mov %r12,16(%rsp)\n"
    "mov %r13,24(%rsp)\n"
    "mov %r14,32(%rsp)\n"
    "mov %r15,40(%rsp)\n"
    "lea 80(%rsp),%rax\n"
    "mov %rax,48(%rsp)\n"
    "mov 72(%rsp),%rax\n"
    "mov %rax,56(%rsp)\n"
    "mov %rsp,%rcx\n"
    "call cxcunwind_walk\n"
    "add $72,%rsp\n"
    "ret\n"
    ".size cxcunwind_capture,.-cxcunwind_capture\n");

extern "C" [[gnu::used]] usize cxcunwind_walk(void** output, usize size, usize skip, const word* args) noexcept
{
	if (!output || !size)
		return 0;
	Registers regs;
	constexpr unsigned saved_regs[] = {3, 6, 12, 13, 14, 15, stack, ip};
	for (unsigned i = 0; i < 8; ++i)
		regs.save(saved_regs[i], args[i]);
	Image image;
	const bool available = cxcrt_frame_bounds(&image.table, &image.length, &image.floor, &image.limit,
	                                          regs.r[stack], &image.stack_top);
	usize count = 0;
	while (regs.r[ip])
	{
		if (skip)
			--skip;
		else
			output[count++] = reinterpret_cast<void*>(regs.r[ip]);
		if (count == size || !available || !step(image, regs))
			break;
	}
	return count;
}
#else
#error No local unwind tables for this target
#endif
