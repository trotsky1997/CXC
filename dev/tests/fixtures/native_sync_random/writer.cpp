// SPDX-License-Identifier: Apache-2.0
#include <syncstream>
void write_group(std::ostream& sink, char tag) {
    std::osyncstream stream(sink);
    stream << '[';
    for(int i=0;i<30;++i)stream.put(tag);
    stream << "]\n";
}
