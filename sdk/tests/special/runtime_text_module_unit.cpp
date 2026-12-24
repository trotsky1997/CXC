// SPDX-License-Identifier: Apache-2.0
import std;

int main() {
    int exponent = 0;
    double whole = 0;
    if (std::frexp(8.0, &exponent) != 0.5 || exponent != 4) return 1;
    if (std::scalbn(0.75, 3) != 6.0 || std::modf(-3.25, &whole) != -0.25 || whole != -3.0) return 2;
    if (std::sqrt(9.0) != 3.0 || std::remainder(5.0, 2.0) != 1.0) return 3;
    if (std::ilogb(0x1p-1074) != -1074 || std::logb(8.0) != 3.0) return 4;
    char* end = nullptr;
    if (std::strtod("-0x1.8p1!", &end) != -3.0 || *end != '!') return 5;
    if (std::strtof("1.5x", &end) != 1.5f || *end != 'x') return 6;
    auto timestamp = cx::calendar::parse_iso8601("1970-01-01T00:00:00Z", 20);
    if (timestamp.status != cx::calendar::parse_status::ok || timestamp.unix_seconds != 0) return 7;
    char32_t scalar[1]{};
    auto decoded = cx::text::utf8_to_utf32("A", 1, scalar, 1);
    if (decoded.status != CX_UTF_OK || scalar[0] != U'A') return 8;
    char byte = 0;
    auto encoded = cx::text::utf32_to_utf8(scalar, 1, &byte, 1);
    if (encoded.status != CX_UTF_OK || byte != 'A') return 9;
    return 0;
}
