// SPDX-License-Identifier: Apache-2.0
#include <cx/environment.hpp>

// A runner may provide this unique variable when launching the fixture.
// Keep this fixture limited to that value; it does not inspect the process
// environment or expose any other variables.
extern "C" int main()
{
	if (getenv(nullptr) != nullptr || getenv("") != nullptr || getenv("BAD=NAME") != nullptr)
		return 1;
	char* value = getenv("CX_UNIT_ENV_VALUE");
	if (!value)
		return 2;
	for (const char* p = value; *p; ++p) {
		if (static_cast<unsigned char>(*p) >= 0x80)
			return 3;
	}
	return 0;
}
