constexpr int \u{000000000000003C0} = 42;
static_assert(π == 42 && U'\u{1F600}' == 0x1f600);
static_assert('\x{2a}' == 42 && '\o{52}' == 42 && '\u{2A}' == 42);
static_assert(sizeof(u8"\u{1f600}\x{41}\o{77}3") == 8);
int main(){return "\o{52}1"[0]!='*' || "\x{2A}0"[1]!='0' || π!=42;}
