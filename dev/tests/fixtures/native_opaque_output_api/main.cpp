// SPDX-License-Identifier: Apache-2.0
#include "cxc_platform.h"
#include "support/byte_output.h"
int borrowed_cases();
int main() {
    namespace bo=cxc::support::byte_output;
    auto& out=bo::stdout_sink();
    auto& err=bo::stderr_sink();
    const char raw[4]={'A','\0',static_cast<char>(255),'\n'};
    if(!bo::good(out)||!bo::good(err))return 1;
    if(!bo::write_report(out,"opaque:",-9223372036854775807LL-1LL,' ',18446744073709551615ULL,'\n') ||
       !bo::write_data(out,raw,4)||!bo::flush(out))return 2;
    cxc::driver_error(std::string(raw,3)); // real outer counted error route.
    if(!bo::flush(err)||!bo::good(out)||!bo::good(err))return 3;
    if(borrowed_cases()!=42)return 4;
    return 42;
}
