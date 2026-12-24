// SPDX-License-Identifier: Apache-2.0
// Standalone public-behavior tests for the freestanding libc string routines.
using usize = __SIZE_TYPE__;

extern "C" char* strcpy(char*, const char*);
extern "C" char* strncpy(char*, const char*, usize);
extern "C" char* strcat(char*, const char*);
extern "C" char* strncat(char*, const char*, usize);
extern "C" char* strstr(const char*, const char*);
extern "C" usize strspn(const char*, const char*);
extern "C" usize strcspn(const char*, const char*);
extern "C" char* strpbrk(const char*, const char*);
extern "C" void qsort(void*, usize, usize, int (*)(const void*, const void*));
extern "C" void* bsearch(const void*, const void*, usize, usize, int (*)(const void*, const void*));
extern "C" int isalnum(int);
extern "C" int isalpha(int);
extern "C" int isblank(int);
extern "C" int iscntrl(int);
extern "C" int isdigit(int);
extern "C" int isgraph(int);
extern "C" int islower(int);
extern "C" int isprint(int);
extern "C" int ispunct(int);
extern "C" int isspace(int);
extern "C" int isupper(int);
extern "C" int isxdigit(int);
extern "C" int tolower(int);
extern "C" int toupper(int);

namespace {
int failures;

void expect(bool condition)
{
	if (!condition)
		++failures;
}

int compare_ints(const void* left, const void* right)
{
	const int a = *static_cast<const int*>(left);
	const int b = *static_cast<const int*>(right);
	return a < b ? -1 : (a > b ? 1 : 0);
}

void test_copy_and_append()
{
	char copied[8] = {'x', 'x', 'x', 'x', 'x', 'x', 'x', 'x'};
	expect(strcpy(copied, "cat") == copied);
	expect(copied[0] == 'c' && copied[1] == 'a' && copied[2] == 't' && copied[3] == '\0');

	char padded[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
	expect(strncpy(padded, "hi", sizeof(padded)) == padded);
	expect(padded[0] == 'h' && padded[1] == 'i');
	for (usize i = 2; i < sizeof(padded); ++i)
		expect(padded[i] == '\0');
	char unchanged[3] = {'a', 'b', 'c'};
	expect(strncpy(unchanged, "z", 0) == unchanged);
	expect(unchanged[0] == 'a' && unchanged[1] == 'b' && unchanged[2] == 'c');

	char joined[12] = "ab";
	expect(strcat(joined, "cd") == joined && joined[0] == 'a' && joined[1] == 'b' && joined[2] == 'c' && joined[3] == 'd' && joined[4] == '\0');
	expect(strncat(joined, "XYZ", 2) == joined && joined[4] == 'X' && joined[5] == 'Y' && joined[6] == '\0');
	expect(strncat(joined, "ignored", 0) == joined && joined[6] == '\0');
}

void test_search()
{
	const char text[] = "abracadabra";
	expect(strstr(text, "cada") == text + 4);
	expect(strstr(text, "") == text);
	expect(strstr(text, "xyz") == nullptr);
	expect(strspn("abc123", "abc") == 3);
	expect(strspn("abc", "abc") == 3);
	expect(strspn("abc", "") == 0);
	expect(strcspn("abc123", "0123456789") == 3);
	expect(strcspn("abc", "") == 3);
	expect(strcspn("abc", "a") == 0);
	expect(strpbrk(text, "xz") == nullptr);
	expect(strpbrk(text, "cd") == text + 4);
}

void test_sort_and_search()
{
	int values[] = {4, 1, 3, 1, 2, 4, 0};
	qsort(values, sizeof(values) / sizeof(values[0]), sizeof(values[0]), compare_ints);
	for (usize i = 1; i < sizeof(values) / sizeof(values[0]); ++i)
		expect(values[i - 1] <= values[i]);
	const int key = 1;
	int* found = static_cast<int*>(bsearch(&key, values, sizeof(values) / sizeof(values[0]), sizeof(values[0]), compare_ints));
	expect(found != nullptr && *found == key && found >= values && found < values + 7);
	const int absent = 9;
	expect(bsearch(&absent, values, 7, sizeof(values[0]), compare_ints) == nullptr);
	expect(bsearch(&key, values, 0, sizeof(values[0]), compare_ints) == nullptr);
	expect(bsearch(&key, values, 7, 0, compare_ints) == nullptr);
	int untouched = 7;
	qsort(&untouched, 0, sizeof(untouched), compare_ints);
	expect(untouched == 7);
	qsort(&untouched, 1, sizeof(untouched), compare_ints);
	expect(untouched == 7);
}

void test_ctype()
{
	expect(!isalnum(-1) && !isalpha(-1) && !isdigit(-1));
	expect(!isgraph(-1) && !isprint(-1) && !ispunct(-1));
	expect(!islower(-1) && !isupper(-1) && !isxdigit(-1));
	expect(isspace(-1) == 0 && isblank(-1) == 0 && iscntrl(-1) == 0);
	expect(tolower(-1) == -1 && toupper(-1) == -1);
	expect(isalpha('Q') && isupper('Q') && !islower('Q'));
	expect(isalpha('m') && islower('m') && !isupper('m'));
	expect(isdigit('7') && isalnum('7') && isxdigit('f') && isxdigit('A'));
	expect(isblank(' ') && isblank('\t') && isspace('\n'));
	expect(iscntrl(0) && iscntrl(127) && !isprint(127));
	expect(isprint(' ') && !isgraph(' ') && isgraph('!') && ispunct('!'));
	for (int value = 0x80; value <= 0xff; ++value)
	{
		const unsigned char byte = static_cast<unsigned char>(value);
		expect(tolower(value) == byte && toupper(value) == byte);
		expect(!isalnum(value) && !isalpha(value) && !isdigit(value));
	}
	expect(tolower('Z') == 'z' && toupper('z') == 'Z');
}
}

int main()
{
	test_copy_and_append();
	test_search();
	test_sort_and_search();
	test_ctype();
	return failures == 0 ? 0 : 1;
}
