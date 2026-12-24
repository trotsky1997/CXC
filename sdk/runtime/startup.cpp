// SPDX-License-Identifier: Apache-2.0
// Default executable entry. Library users can supply a different linker
// entry to avoid extracting this member (e.g. firmware with its own CRT).
using usize = __SIZE_TYPE__;
using action = void (*)();
extern "C" [[noreturn]] void cxcrt_exit(int status) noexcept;
extern "C" void __cxa_finalize(void*);
extern "C" void cxcabi_finish_tls() noexcept;
extern "C" int application(int, char**) asm("main");

#ifdef _WIN64
extern "C"
{
__declspec(dllimport) wchar_t* __stdcall GetCommandLineW();
__declspec(dllimport) int __stdcall WideCharToMultiByte(unsigned, unsigned long, const wchar_t*, int,
                                                     char*, int, const char*, int*);
void* cxcrt_allocate(usize, usize) noexcept;
void cxcrt_deallocate(void*) noexcept;
extern action __CTOR_LIST__[];
extern action __DTOR_LIST__[];
}

namespace
{
bool space(char c)
{
	return c == ' ' || c == '\t';
}

// Split the UTF-8 copy in place. Runs of backslashes are special only
// immediately before a quote. argv[0] uses the executable-name rules.
int split(char* src, char** argv)
{
	int n = 0;
	char* out = src;
	while (*src)
	{
		argv[n++] = out;
		bool quote = false;
		while (*src && (quote || !space(*src)))
		{
			if (n > 1 && *src == '\\')
			{
				int slashes = 0;
				do
				{
					++slashes;
					++src;
				} while (*src == '\\');
				const bool escaped = *src == '"';
				for (int i = 0; i < (escaped ? slashes / 2 : slashes); ++i)
					*out++ = '\\';
				if (escaped && (slashes & 1))
					*out++ = *src++;
				continue;
			}
			if (*src == '"')
			{
				++src;
				if (quote && n > 1 && *src == '"')
					*out++ = *src++;
				else
					quote = !quote;
			}
			else
				*out++ = *src++;
		}
		while (space(*src))
			++src;
		*out++ = 0;
	}
	argv[n] = nullptr;
	return n;
}

usize count(action* list)
{
	auto n = reinterpret_cast<usize>(list[0]);
	if (n == usize(-1))
	{
		n = 0;
		while (list[n + 1])
			++n;
	}
	return n;
}
}

// CXC redirects MinGW's implicit __main call only for a standalone
// executable. A hosted client linking -lcxcrt must keep the platform
// initializer and must never extract the private process entry.
extern "C" void __wrap___main()
{
	static bool entered = false;
	if (entered)
		return;
	entered = true;
	for (usize i = count(__CTOR_LIST__); i; --i)
		__CTOR_LIST__[i]();
}

extern "C" void cxcrt_finish() noexcept
{
	cxcabi_finish_tls();
	__cxa_finalize(nullptr);
	const usize n = count(__DTOR_LIST__);
	for (usize i = 1; i <= n; ++i)
		__DTOR_LIST__[i]();
}

extern "C" [[noreturn]] void mainCRTStartup()
{
	const wchar_t* wide = GetCommandLineW();
	const int bytes = WideCharToMultiByte(65001, 0, wide, -1, nullptr, 0, nullptr, nullptr);
	if (bytes <= 0)
		cxcrt_exit(127);
	char* cmd = static_cast<char*>(cxcrt_allocate(usize(bytes), 1));
	auto argv = static_cast<char**>(cxcrt_allocate((usize(bytes) + 1) * sizeof(char*), alignof(char*)));
	if (!argv || !cmd || !WideCharToMultiByte(65001, 0, wide, -1, cmd, bytes, nullptr, nullptr))
		cxcrt_exit(127);
	int argc = split(cmd, argv);
	__wrap___main();
	int status = application(argc, argv);
	cxcrt_finish();
	cxcrt_deallocate(argv);
	cxcrt_deallocate(cmd);
	cxcrt_exit(status);
}

#elif defined(__linux__) && defined(__x86_64__)
extern "C"
{
void cxcrt_init_tls(usize*) noexcept;
void cx_environment_init(char**) noexcept;
extern action __preinit_array_start[];
extern action __preinit_array_end[];
extern action __init_array_start[];
extern action __init_array_end[];
extern action __fini_array_start[];
extern action __fini_array_end[];
}

// Enter C++ with a normal SysV call frame and an aligned stack. The kernel
// places argc at the initial stack pointer, followed by the argv array.
asm(".text\n"
    ".globl _start\n"
    ".type _start,@function\n"
    "_start:\n"
    "xor %ebp,%ebp\n"
    "mov %rsp,%rdi\n"
    "andq $-16,%rsp\n"
    "call cxcrt_start\n"
    "ud2\n"
    ".size _start,.-_start\n");

extern "C" void cxcrt_finish() noexcept
{
	cxcabi_finish_tls();
	__cxa_finalize(nullptr);
	for (auto p = __fini_array_end; p != __fini_array_start;)
		(*--p)();
}

extern "C" [[noreturn]] void cxcrt_start(usize* stack)
{
	cxcrt_init_tls(stack);
	cx_environment_init(reinterpret_cast<char**>(stack + 2 + stack[0]));
	(void)cx_stdio_init();
	for (auto p = __preinit_array_start; p != __preinit_array_end; ++p)
		(*p)();
	for (auto p = __init_array_start; p != __init_array_end; ++p)
		(*p)();
	int status = application(int(stack[0]), reinterpret_cast<char**>(stack + 1));
	cxcrt_finish();
	cxcrt_exit(status);
}
#else
#error Unsupported startup ABI
#endif
