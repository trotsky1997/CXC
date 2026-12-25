// cpp.cond: phase-4 integral candidate ranges differ from phase 7.
#if -1 < 0x80000000 && -1 < 0xFFFFFFFFL && -1 < 0b10000000000000000000000000000000
#define SIGNED_HEX 1
#else
#error phase-4 unsuffixed and signed-suffix numbers must use intmax_t
#endif
#if -1 < 0x80000000U || -1 < 0x8000000000000000
#error unsigned candidates must remain unsigned
#endif
#if L'\xffffffff' != -1 || L'\x80000000' >= 0 || -1 < u8'\xff' || -1 < u'\xffff' || -1 < U'\xffffffff'
#error code-unit signedness must follow wide/UTF types
#endif
#if (1 ? -1 : 0u) <= 0
#error unevaluated branch still contributes its unsigned type
#endif
#if !(0 && (1/0) || 1 || (9223372036854775807 + 1))
#error unevaluated overflow must not reject the selected branch
#endif
#if (1 ? 2 : (1/0)) != 2 || (0 ? (1 << -1) : 7) != 7
#error nested short circuit and conditional selection
#endif
#if ((-7/3) != -2) || ((-7%3) != -1) || ((-1 >> 63) != -1)
#error signed arithmetic must have target intmax semantics
#endif
extern "C" int pp_contract() { return 42 * SIGNED_HEX; }
