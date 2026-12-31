// SPDX-License-Identifier: Apache-2.0
#include <string>

int main() {
    const char source[] = {'a', '\0', static_cast<char>(255), 'b', 'c', 'd'};
    const int length = 6;
    int cases = 0;

    for (int reserve_mode = 0; reserve_mode < 2; ++reserve_mode) {
        for (int pos = 0; pos <= length; ++pos) {
            for (int start = 0; start <= length; ++start) {
                for (int count = 0; count <= length - start; ++count) {
                    for (int use_owner = 0; use_owner < 2; ++use_owner) {
                        if (use_owner && (start != 0 || count != length)) continue;
                        ++cases;
                        std::string value(source, length);
                        if (reserve_mode) value.reserve(40);
                        char expected[64];
                        int expected_size = length;
                        for (int i = 0; i < length; ++i) expected[i] = source[i];

                        char inserted[8];
                        for (int i = 0; i < count; ++i)
                            inserted[i] = expected[start + i];

                        if (use_owner)
                            value.insert(pos, value);
                        else
                            value.insert(pos, value.data() + start, count);

                        int added = use_owner ? length : count;
                        for (int i = expected_size - 1; i >= pos; --i)
                            expected[i + added] = expected[i];
                        for (int i = 0; i < added; ++i)
                            expected[pos + i] = use_owner ? source[i] : inserted[i];
                        expected_size += added;
                        if (value.size() != static_cast<std::size_t>(expected_size) ||
                            value.c_str()[expected_size] != '\0') return 2;
                        for (int i = 0; i < expected_size; ++i)
                            if (value[i] != expected[i]) return 3;

                        value.erase(pos, added);
                        if (value.size() != length || value.c_str()[length] != '\0')
                            return 4;
                        for (int i = 0; i < length; ++i)
                            if (value[i] != source[i]) return 5;

                        value.insert(pos, value.data() + start, count);
                        value.erase(pos, std::string::npos);
                        const int kept = pos;
                        if (value.size() != static_cast<std::size_t>(kept) || value.c_str()[kept] != '\0')
                            return 6;
                        for (int i = 0; i < kept; ++i)
                            if (value[i] != source[i]) return 7;
                    }
                }
            }
        }
    }
    return cases == 406 ? 42 : 8;
}
