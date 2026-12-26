#include "native/select/call_abi.h"

#include "lowir/object_classes.h"
#include "native/backend_error.h"

namespace native {

using lowir::Type;
using lowir::TypeKind;

uint32_t value_bytes(Type type)
{
	switch (type.kind())
	{
	case TypeKind::Void:
		return 0;
	case TypeKind::I1:
	case TypeKind::I8:
	case TypeKind::U8:
		return 1;
	case TypeKind::I16:
	case TypeKind::U16:
		return 2;
	case TypeKind::I32:
	case TypeKind::U32:
	case TypeKind::F32:
		return 4;
	case TypeKind::I64:
	case TypeKind::F64:
		return 8;
	case TypeKind::Ptr:
		return type.pointer_bytes();
	case TypeKind::I128:
	case TypeKind::F80:
	case TypeKind::V128:
		return 16;
	case TypeKind::Obj:
		// Objects live in frames and data addressed by 32-bit displacements.
		if (type.bytes > 0x7fff0000u)
			throw BackendError("object larger than the 32-bit displacement range");
		return static_cast<uint32_t>(type.bytes);
	}
	return 8;
}

uint32_t value_align(Type type)
{
	if (type.kind() == TypeKind::Obj)
    {
        if(type.align_log2>=31)
            throw BackendError("object alignment larger than the 32-bit displacement range");
		return 1u << type.align_log2;
    }
	const uint32_t bytes = value_bytes(type);
	return bytes == 0 ? 1 : bytes;
}

namespace {

void add_part(CallLayout& layout, Reg reg, int32_t stack, uint32_t offset, uint32_t size)
{
	ArgPart part;
	part.reg = reg;
	part.stack = stack;
	part.offset = offset;
	part.size = size;
	layout.parts.push_back(part);
}

uint32_t align_up(uint32_t value, uint32_t align)
{
	return (value + align - 1) & ~(align - 1);
}

// A memory argument at the next offset of its own alignment, at least
// eightbyte (psABI 3.2.3; GCC aligns 32- and 64-byte vectors and alignas
// classes to 32 and 64, and Clang agrees).
void add_stack_value(CallLayout& layout, ArgLayout& arg, uint32_t bytes, uint32_t align)
{
    const uint64_t alignment=align<8?8:align;
    const uint64_t begin=(uint64_t(layout.stack_bytes)+alignment-1)&~(alignment-1);
    const uint64_t end=begin+((uint64_t(bytes)+7)&~uint64_t(7));
    // Final incoming/outgoing addresses use signed 32-bit displacement,
    // including the fixed frame overhead. Check before narrowing or storing.
    if(end>0x7fff0000u)
        throw BackendError("ABI stack argument area exceeds 32-bit displacement range");
    layout.stack_bytes=static_cast<uint32_t>(begin);
    ++layout.memory_arguments;
	if (align > layout.stack_align)
		layout.stack_align = align;
	arg.cls = ArgClass::Memory;
	arg.part_count = 1;
	add_part(layout, kNoReg, static_cast<int32_t>(layout.stack_bytes), 0, bytes);
	layout.stack_bytes=static_cast<uint32_t>(end);
}

// An object of at most 16 bytes with stated classes (psABI 3.2.3): each
// eightbyte but padding in the next register of its class (an SSEUP
// eightbyte in its SSE eightbyte's), if all fit; otherwise, or for a
// MEMORY or X87 class, the whole object on the stack.
void classify_object(Type type, uint8_t classes, ArgLayout& arg, CallLayout& layout)
{
	const uint32_t bytes = value_bytes(type);
	// Memory-class objects have no register classification to inspect.
	if (bytes > 16 || (classes & (lowir::OC_MEMORY | lowir::OC_X87 | lowir::OC_COMPLEX_X87)))
	{
		add_stack_value(layout, arg, bytes, value_align(type));
		return;
	}
	const uint32_t eightbytes = (bytes + 7) / 8;
	uint32_t gprs = 0, xmms = 0;
	for (uint32_t k = 0; k < eightbytes; ++k)
	{
		++layout.object_eightbyte_visits;
		const lowir::EightbyteClass cls = lowir::eightbyte_class(classes, k);
		gprs += cls == lowir::EB_INTEGER ? 1 : 0;
		xmms += cls == lowir::EB_SSE ? 1 : 0;
	}
	if (layout.gprs + gprs > 6 || layout.xmms + xmms > 8)
	{
		add_stack_value(layout, arg, bytes, value_align(type));
		return;
	}
	arg.cls = xmms != 0 ? ArgClass::Mixed : (gprs != 0 ? ArgClass::Gpr : ArgClass::None);
	for (uint32_t k = 0; k < eightbytes; ++k)
	{
		++layout.object_eightbyte_visits;
		const lowir::EightbyteClass cls = lowir::eightbyte_class(classes, k);
		if (cls == lowir::EB_NONE)
			continue;
		if (cls == lowir::EB_SSEUP)
		{
			layout.parts.back().size = bytes;
			continue;
		}
		const Reg reg = cls == lowir::EB_INTEGER ? kArgGprs[layout.gprs++] : static_cast<Reg>(XMM0 + layout.xmms++);
		add_part(layout, reg, 0, 8 * k, bytes - 8 * k < 8 ? bytes - 8 * k : 8);
		++arg.part_count;
	}
}

void classify_one(Type type, uint8_t classes, bool unnamed, CallLayout& layout)
{
	ArgLayout arg;
	arg.cls = ArgClass::Gpr;
	arg.first_part = static_cast<uint32_t>(layout.parts.size());
	arg.part_count = 0;
	const TypeKind kind = type.kind();
	if (const unsigned bytes = ir_model::object_vector_bytes(classes))
	{
		if (unnamed || layout.xmms == 8)
			add_stack_value(layout, arg, bytes, bytes);
		else
		{
			arg.cls = ArgClass::Mixed;
			arg.part_count = 1;
			add_part(layout, static_cast<Reg>(XMM0 + layout.xmms++), 0, 0, bytes);
		}
	}
	else if (kind == TypeKind::Obj && classes != 0)
		classify_object(type, classes, arg, layout);
	else if (kind == TypeKind::I128 && classes != 0)
	{
		// A member function pointer: two INTEGER eightbytes, 8-aligned on
		// the stack (an __int128 is 16-aligned).
		classify_object(Type::object(16, 3), classes, arg, layout);
	}
	else if (kind == TypeKind::F32 || kind == TypeKind::F64)
	{
		if (layout.xmms < 8)
		{
			arg.cls = ArgClass::Xmm;
			arg.part_count = 1;
			add_part(layout, static_cast<Reg>(XMM0 + layout.xmms++), 0, 0, value_bytes(type));
		}
		else
			add_stack_value(layout, arg, 8, 8);
	}
	else if (kind == TypeKind::V128)
	{
		if (layout.xmms < 8)
		{
			arg.cls = ArgClass::Xmm;
			arg.part_count = 1;
			add_part(layout, static_cast<Reg>(XMM0 + layout.xmms++), 0, 0, 16);
		}
		else
			add_stack_value(layout, arg, 16, 16);
	}
	else if (kind == TypeKind::F80)
		add_stack_value(layout, arg, 16, 16);
	else if (kind == TypeKind::I128 || kind == TypeKind::Obj)
	{
		const uint32_t bytes = value_bytes(type);
		const uint32_t chunks = (bytes + 7) / 8;
		if (bytes <= 16 && bytes > 0 && layout.gprs + chunks <= 6)
		{
			arg.part_count = chunks;
			for (uint32_t i = 0; i < chunks; ++i)
			{
				const uint32_t size = bytes - 8 * i < 8 ? bytes - 8 * i : 8;
				add_part(layout, kArgGprs[layout.gprs++], 0, 8 * i, size);
			}
		}
		else
			add_stack_value(layout, arg, bytes, value_align(type));
	}
	else if (layout.gprs < 6)
	{
		arg.part_count = 1;
		add_part(layout, kArgGprs[layout.gprs++], 0, 0, value_bytes(type));
	}
	else
		add_stack_value(layout, arg, 8, 8);
	layout.args.push_back(arg);
}

} // namespace

// A classified object result (psABI 3.2.3): COMPLEX_X87 in st0 and st1,
// MEMORY through the hidden destination, X87 in st0, else each eightbyte
// but padding in the next of rax, rdx or xmm0, xmm1 (an SSEUP eightbyte in
// its SSE eightbyte's).
void classify_object_result(Type result, uint8_t classes, CallLayout& layout)
{
	const uint32_t bytes = value_bytes(result);
	if (ir_model::object_vector_bytes(classes) != 0)
	{
		layout.result = ArgClass::Mixed;
		layout.result_parts = 1;
		layout.result_part[0] = ArgPart{ XMM0, 0, 0, bytes };
		return;
	}
	if (classes & lowir::OC_COMPLEX_X87)
	{
		layout.result = ArgClass::X87Pair;
		return;
	}
	if (lowir::sysv_object_result_in_memory(bytes, classes))
	{
		layout.result = ArgClass::Memory;
		layout.sret = true;
		layout.gprs = 1;
		return;
	}
	if (classes & lowir::OC_X87)
	{
		layout.result = ArgClass::X87;
		return;
	}
	layout.result = ArgClass::Mixed;
	uint32_t gprs = 0, xmms = 0;
	for (uint32_t k = 0; k < (bytes + 7) / 8; ++k)
	{
		++layout.object_eightbyte_visits;
		const lowir::EightbyteClass cls = lowir::eightbyte_class(classes, k);
		if (cls == lowir::EB_NONE)
			continue;
		if (cls == lowir::EB_SSEUP)
		{
			layout.result_part[layout.result_parts - 1].size = bytes;
			continue;
		}
		ArgPart& part = layout.result_part[layout.result_parts++];
		part.reg = cls == lowir::EB_INTEGER ? (gprs++ == 0 ? RAX : RDX) : static_cast<Reg>(XMM0 + xmms++);
		part.stack = 0;
		part.offset = 8 * k;
		part.size = bytes - 8 * k < 8 ? bytes - 8 * k : 8;
	}
}

void classify_call(const Type* params, const uint8_t* classes, uint32_t count, uint32_t named, Type result,
	uint8_t result_classes, CallLayout& layout)
{
	layout.sret = false;
	layout.args.clear();
	layout.parts.clear();
	layout.stack_bytes = 0;
	layout.stack_align = 16;
	layout.gprs = 0;
	layout.xmms = 0;
    layout.object_eightbyte_visits=0;
    layout.memory_arguments=0;
	layout.result_parts = 0;
	if (result.kind() == TypeKind::Obj && result_classes != 0)
	{
		classify_object_result(result, result_classes, layout);
		for (uint32_t i = 0; i < count; ++i)
			classify_one(params[i], classes != nullptr ? classes[i] : 0, i >= named, layout);
		return;
	}
	switch (result.kind())
	{
	case TypeKind::Void:
		layout.result = ArgClass::None;
		break;
	case TypeKind::F32:
	case TypeKind::F64:
	case TypeKind::V128:
		layout.result = ArgClass::Xmm;
		break;
	case TypeKind::F80:
		layout.result = ArgClass::X87;
		break;
	case TypeKind::I128:
		layout.result = ArgClass::Gpr;
		layout.result_parts = 2;
		break;
	case TypeKind::Obj:
		if (lowir::sysv_object_result_in_memory(result.bytes, 0))
		{
			layout.result = ArgClass::Memory;
			layout.sret = true;
			layout.gprs = 1;
		}
		else
		{
			layout.result = ArgClass::Gpr;
			layout.result_parts = result.bytes > 8 ? 2 : 1;
		}
		break;
	default:
		layout.result = ArgClass::Gpr;
		layout.result_parts = 1;
		break;
	}
	for (uint32_t k = 0; k < layout.result_parts; ++k)
	{
		layout.result_part[k].reg = k == 0 ? RAX : RDX;
		layout.result_part[k].stack = 0;
		layout.result_part[k].offset = 8 * k;
		layout.result_part[k].size = 8;
	}
	for (uint32_t i = 0; i < count; ++i)
		classify_one(params[i], classes != nullptr ? classes[i] : 0, i >= named, layout);
}

void classify_i386_call(const Type* params, uint32_t count, Type result, uint8_t regparm, CallLayout& layout)
{
	layout.sret = false;
	layout.args.clear();
	layout.parts.clear();
	layout.stack_bytes = 0;
	layout.stack_align = 4;
	layout.gprs = 0;
	layout.xmms = 0;
    layout.object_eightbyte_visits=0;
    layout.memory_arguments=0;
	layout.result_parts = 0;
	layout.result = result.is_void() ? ArgClass::None : ArgClass::Gpr;
	if (!result.is_void())
	{
		layout.result_parts = value_bytes(result) > 4 ? 2 : 1;
		layout.result_part[0] = ArgPart{ RAX, 0, 0, 4 };
		layout.result_part[1] = ArgPart{ RDX, 0, 4, 4 };
	}
	const Reg registers[] = { RAX, RDX, RCX };
	for (uint32_t i = 0; i < count; ++i)
	{
		const Type param = params[i];
		const uint32_t bytes = param.kind() == TypeKind::F80 ? 12 : value_bytes(param);
		ArgLayout arg = { ArgClass::Memory, static_cast<uint32_t>(layout.parts.size()), 1 };
		const uint32_t words = align_up(bytes, 4) / 4;
		if ((param.is_integer() || param.is_pointer()) && words <= regparm - layout.gprs)
		{
			arg.cls = ArgClass::Gpr;
			arg.part_count = words;
			for (uint32_t word = 0; word < words; ++word)
				add_part(layout, registers[layout.gprs++], 0, word * 4, bytes < 4 ? bytes : 4);
		}
		else
		{
			// Each word that would straddle the register/stack boundary
			// goes entirely on the stack. Later arguments also use it.
			if (param.is_integer() || param.is_pointer())
				regparm = static_cast<uint8_t>(layout.gprs);
			add_part(layout, kNoReg, static_cast<int32_t>(layout.stack_bytes), 0, bytes);
			layout.stack_bytes += words * 4;
            ++layout.memory_arguments;
		}
		layout.args.push_back(arg);
	}
}

} // namespace native
