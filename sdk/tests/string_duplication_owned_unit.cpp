// SPDX-License-Identifier: Apache-2.0
#include <cstring>
#include <cx/errno.hpp>

using usize = __SIZE_TYPE__;
extern "C" void free(void* ptr) noexcept;

namespace
{

bool matches(const char* actual, const char* expected, usize length) noexcept
{
	if (!actual)
		return false;
	for (usize i = 0; i < length; ++i)
		if (actual[i] != expected[i])
			return false;
	return actual[length] == '\0';
}

int test_independent_copies() noexcept
{
	char source[] = "hello";
	char* first = strdup(source);
	if (!first)
		return 1;
	char* second = strdup(source);
	if (!second)
	{
		free(first);
		return 2;
	}
	bool ok = first != second && first != source && second != source &&
	          matches(first, "hello", 5) && matches(second, "hello", 5);
	first[0] = 'H';
	source[1] = 'a';
	ok = ok && matches(first, "Hello", 5) && matches(second, "hello", 5) &&
	     matches(source, "hallo", 5);
	free(first);
	free(second);
	return ok ? 0 : 3;
}

int test_empty() noexcept
{
	char* first = strdup("");
	char* second = strndup("abc", 0);
	char* third = strndup("", 10);
	bool ok = matches(first, "", 0) && matches(second, "", 0) &&
	          matches(third, "", 0) && first != second && second != third && first != third;
	free(first);
	free(second);
	free(third);
	return ok ? 0 : 10;
}

int test_bounds() noexcept
{
	// This array has no terminator. Reading beyond its extent is invalid.
	const char raw[] = {'a', 'b', 'c', 'd'};
	const char terminated[] = {'x', 'y', '\0', 'z'};
	char* prefix = strndup(raw, 2);
	char* full = strndup(raw, sizeof(raw));
	char* early = strndup(terminated, sizeof(terminated));
	char* large_bound = strndup("abc", ~usize(0));
	bool ok = matches(prefix, "ab", 2) && matches(full, "abcd", 4) &&
	          matches(early, "xy", 2) && matches(large_bound, "abc", 3);
	free(prefix);
	free(full);
	free(early);
	free(large_bound);
	return ok ? 0 : 20;
}

int test_success_preserves_errno() noexcept
{
	int* err = cx_errno_location();
	if (!err)
		return 30;
	*err = CX_EINVAL;
	char* first = strdup("a");
	bool ok = matches(first, "a", 1) && *err == CX_EINVAL;
	free(first);
	*err = CX_EINVAL;
	char* second = strndup("abc", 2);
	ok = ok && matches(second, "ab", 2) && *err == CX_EINVAL;
	free(second);
	return ok ? 0 : 31;
}

} // namespace

int main()
{
	if (int rc = test_independent_copies())
		return rc;
	if (int rc = test_empty())
		return rc;
	if (int rc = test_bounds())
		return rc;
	return test_success_preserves_errno();
}
