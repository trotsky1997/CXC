// SPDX-License-Identifier: Apache-2.0
#include <cx/freestanding.hpp>
#include <cstring>
#include <new>

using namespace cx::rt;
using U = unsigned __int128;
using I = __int128;
extern "C" int atexit(void (*)());
extern "C" void __cxa_finalize(void*);
extern "C" int __cxa_atexit(void (*)(void*), void*, void*);

namespace
{
int initialized;
struct State
{
	const char* name;
	State(const char* label) : name(label) { ++initialized; }
	~State() { println(name); }
};
State global{"global"};
State& local()
{
	static State once{"local"};
	return once;
}
struct alignas(256) Node { int v; };
[[gnu::noinline]] bool check_alignment(Node* p)
{
	return reinterpret_cast<__UINTPTR_TYPE__>(p) % 256 == 0 && p[3].v == 42;
}
[[gnu::noinline]] bool wide(I a, I b)
{
	return a / b == -((I(1) << 110) - 17) && a % b == -13 &&
	       U(-a) / U(b) == (U(1) << 110) - 17 && U(-a) % U(b) == 13;
}
void counted(void* context) { ++*static_cast<int*>(context); }
void completed() { println("atexit"); }
}

static_assert([] {
	int items[]{1, 2, 3};
	span v(items);
	int n;
	return v.size() == 3 && v.subspan(1, 2)[0] == 2 && v.get(3) == nullptr &&
	       !checked_add(__INT_MAX__, 1, n) && checked_mul(6, 7, n) && n == 42;
}());

int main(int argc, char** argv)
{
	if (initialized != 1 || &local() != &local() || initialized != 2 || atexit(completed))
		return 1;
	if (argc != 6 || argv[argc] || !argv[0] || !argv[0][0] || std::strcmp(argv[1], "a b") ||
	    std::strcmp(argv[2], "") || std::strcmp(argv[3], "q\"t") || std::strcmp(argv[4], "tail \\") ||
	    std::strcmp(argv[5], "\xe9\x9b\xaa"))
		return 2;

	int marker = 0, second = 0;
	if (__cxa_atexit(counted, &marker, &marker) || __cxa_atexit(counted, &second, &second))
		return 3;
	__cxa_finalize(&marker);
	__cxa_finalize(&marker);
	if (marker != 1 || second != 0)
		return 4;
	__cxa_finalize(&second);
	if (second != 1)
		return 5;
	buffer block(1024, 4096);
	if (!block || reinterpret_cast<__UINTPTR_TYPE__>(block.bytes().data()) % 4096 ||
	    buffer(8, 0) || buffer(8, 7) || buffer(~size_t(0)))
		return 6;
	block.bytes()[100] = 17;
	buffer moved(static_cast<buffer&&>(block));
	if (block || moved.bytes()[100] != 17)
		return 7;
	Node* elements = new Node[5]{};
	elements[3].v = 42;
	bool aligned = check_alignment(elements);
	delete[] elements;
	if (!aligned)
		return 8;
	volatile I divisor = 177;
	volatile I value = -(((I(1) << 110) - 17) * 177 + 13);
	if (!wide(value, divisor))
		return 9;
	const char* s = argv[1];
	if (std::strlen(s) != 3 || std::strncmp(s, "a bb", 3) != 0 ||
	    std::memchr(s, 'b', 3) != s + 2 || std::strchr(s, '\0') != s + 3 ||
	    std::strrchr(s, 'a') != s || std::strchr(s, 'c'))
		return 10;
	return println("cxcrt") ? 0 : 11;
}
