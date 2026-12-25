#if u'\xD800' != 0xd800 || U'\x{ffffffff}' != 0xffffffffU || u8'\o{377}' != 255
#error incorrect phase-4 numeric escape value
#endif
static_assert(u'\xD800' == char16_t(0xd800) && u'\x{dfff}' == char16_t(0xdfff));
static_assert(U'\x{110000}' == 0x110000U && U'\xffffffff' == 0xffffffffU);
static_assert(L'\xffffffff' == -1 && L'\x80000000' < 0);
static_assert(u8'\o{377}' == char8_t(255));
extern "C" unsigned code_unit(unsigned n) { return n ? U'\xffffffff' : u'\xd800'; }
