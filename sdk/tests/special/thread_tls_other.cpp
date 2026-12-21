// SPDX-License-Identifier: Apache-2.0
#include <cx/freestanding.hpp>

thread_local constinit unsigned token = 29;
alignas(64) thread_local unsigned char clean[555];

unsigned* check_template(unsigned value)
{
	if (token != 29 || reinterpret_cast<__UINTPTR_TYPE__>(clean) % 64)
		return nullptr;
	for (auto& byte : clean)
	{
		if (byte)
			return nullptr;
		byte = 43;
	}
	token = value;
	return &token;
}

struct Late
{
	unsigned* flag;
	~Late() { *flag = *flag * 10 + 3; }
};

void enter_during_teardown(unsigned* flag)
{
	thread_local Late last{flag};
}
