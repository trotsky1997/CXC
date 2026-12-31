// SPDX-License-Identifier: Apache-2.0
#include "driver/native_module_bmi.h"
#include <cstdint>
#include <string>
#include <vector>

int main() {
    using namespace driver;
    NativeModuleBmi input;
    input.module = "sample.core";
    input.edition = 23;
    input.typed_declarations = 2;
    input.exports = {
        {"first", "first", "sample.cpp", 1, 1, 1, {1, 2, 3}, false},
        {"second", "second", "sample.cpp", 2, 1, 3, {3, 2, 1}, true}
    };
    std::vector<uint8_t> image;
    NativeModuleBmiWork work;
    std::string error;
    if (!encode_native_module_bmi(input, image, work, error)) return 1;
    NativeModuleBmi output;
    if (!decode_native_module_bmi(image, output, work, error)) return 2;
    if (work.bytes != image.size() || work.records != 2 || !error.empty() || !(output == input)) return 3;
    auto bad = image;
    bad.push_back(0);
    if (decode_native_module_bmi(bad, output, work, error)) return 4;
    for (size_t n = 0; n < image.size(); ++n) {
        bad.assign(image.begin(), image.begin() + n);
        if (decode_native_module_bmi(bad, output, work, error)) return 5;
    }
    auto duplicate = input;
    duplicate.exports[1].name = duplicate.exports[0].name;
    duplicate.exports[1].symbol = duplicate.exports[0].symbol;
    if (encode_native_module_bmi(duplicate, bad, work, error)) return 6;
    auto invalid_flags = image;
    // The first record's flags byte follows three length-prefixed strings,
    // two words, and the result byte.
    size_t flags = 8 + 6 * 4 + 4 + input.module.size();
    {
        const auto& r = input.exports[0];
        flags += 4 + r.name.size() + 4 + r.symbol.size() + 4 + r.file.size() + 8 + 1;
        if (flags >= image.size() || image[flags] != 0) return 10;
        invalid_flags[flags] = 2;
    }
    if (decode_native_module_bmi(invalid_flags, output, work, error)) return 7;
    for (const std::string name : {"", ".bad", "bad.", "a..b", "module", "std", "std2", "std23"}) {
        if (native_module_name(name)) return 8;
    }
    for (const std::string name : {"alpha", "alpha.beta", "stdx", "alpha.std23"}) {
        if (!native_module_name(name)) return 9;
    }
    bad = image;
    bad[12] = 2;
    if (decode_native_module_bmi(bad, output, work, error)) return 11;
    for (uint32_t edition : {20, 23, 26, 29}) {
        input.edition = edition;
        input.typed_declarations = 3;
        input.private_functions = 1;
        std::vector<uint8_t> rewritten;
        if (!encode_native_module_bmi(input, image, work, error) ||
            !decode_native_module_bmi(image, output, work, error) ||
            !(output == input) || !encode_native_module_bmi(output, rewritten, work, error) ||
            !(rewritten == image)) return 12;
    }
    input.exports[0].parameters.resize(65, 1);
    if (encode_native_module_bmi(input, image, work, error)) return 13;
    input.exports[0].parameters.clear();
    input.private_functions = kNativeModuleBmiRecordLimit;
    if (encode_native_module_bmi(input, image, work, error)) return 14;
    return 42;
}
