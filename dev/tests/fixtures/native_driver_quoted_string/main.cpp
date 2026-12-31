// SPDX-License-Identifier: Apache-2.0
#include "../../../src/support/driver_quoted_string.h"
#include <cx/native_output.hpp>

int main() {
    auto& out=cx::native::standard_output();
    std::string input;
    for (unsigned i=0;i<32;++i) input.push_back(static_cast<char>(i));
    input.append("A\"\\",3);
    input.push_back(static_cast<char>(127));
    const auto controls=cxc::support::quoted(input);
    if (input.size()!=36 || controls.size()!=200) return 1;
    out.write(controls.data(),controls.size()).character('\n');

    const unsigned char valid[]={0xc2,0x80,0xdf,0xbf,0xe0,0xa0,0x80,0xed,0x9f,0xbf,
                                0xee,0x80,0x80,0xf0,0x90,0x80,0x80,0xf4,0x8f,0xbf,0xbf};
    const std::string unicode(reinterpret_cast<const char*>(valid),sizeof(valid));
    const auto preserved=cxc::support::quoted(unicode);
    if (preserved.size()!=sizeof(valid)+2) return 2;
    out.write(preserved.data(),preserved.size()).character('\n');

    const unsigned char malformed[]={0x80,0xc0,0xaf,0xed,0xa0,0x80,0xf4,0x90,0x80,0x80,
                                     'A',0xc2,0xa2,0xe2,0x82};
    const std::string invalid(reinterpret_cast<const char*>(malformed),sizeof(malformed));
    const auto replaced=cxc::support::quoted(invalid);
    if (replaced.size()!=77) return 3;
    out.write(replaced.data(),replaced.size()).character('\n');
    if (cxc::support::quoted(std::string())!="\"\"") return 4;

    // Same ASCII encoder, actual raw report policy (every high byte is
    // preserved, unlike the driver consumer's replacement policy).
    std::string raw;
    auto emit=[&](const char* p,std::size_t n){raw.append(p,n);return true;};
    auto width=[](std::size_t)->std::size_t{return 1;};
    if (!cxc::support::emit_quoted_bytes(emit,invalid.data(),invalid.size(),
          cxc::support::QuoteControls::unicode_all,width) ||
        raw.size()!=invalid.size()+2 || raw[1]!=invalid[0]) return 5;
    out.write(raw.data(),raw.size()).character('\n');
    return out ? 42 : 6;
}
