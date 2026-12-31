// SPDX-License-Identifier: Apache-2.0
#include <memory>
struct Resource;
extern "C" int release(Resource*);
std::unique_ptr<Resource,decltype(&release)> adopt(Resource* raw) {
    return std::unique_ptr<Resource,decltype(&release)>(raw);
}
