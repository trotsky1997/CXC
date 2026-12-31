// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <utility>
#include <type_traits>
#include <cx/native_output.hpp>

static_assert(std::is_same<std::string,std::basic_string<char>>::value);
static_assert(std::is_same<std::string::value_type,char>::value);
static_assert(std::char_traits<char>::to_int_type(static_cast<char>(255)) == 255);

int main() {
    std::string empty;
    if (!empty.empty() || empty.size() != 0 || !empty.data() ||
        empty.c_str()[0] != '\0' || empty.capacity() != 0) return 1;
    const char raw[5] = {'a','b','\0',static_cast<char>(255),'z'};
    std::string path(raw,5);
    if (path.size() != 5 || path.c_str()[5] != '\0' ||
        std::char_traits<char>::length(path.c_str()) != 2 ||
        std::char_traits<char>::compare(path.data(),raw,5)) return 2;

    std::string clone(path);
    clone[0] = 'q';
    if (path[0] != 'a' || clone[0] != 'q' || clone.size() != 5) return 3;
    std::string moved(std::move(clone));
    if (!clone.empty() || clone.c_str()[0] != '\0' || moved[0] != 'q') return 4;
    std::string assigned("old");
    assigned = std::move(moved);
    if (!moved.empty() || assigned.size() != 5 || assigned[0] != 'q') return 5;
    assigned = path;
    if (assigned != path || assigned.data() == path.data()) return 6;

    std::string owner("abcdefghijkl");
    owner.append(owner);
    if (owner.size() != 24 || owner != "abcdefghijklabcdefghijkl") return 7;
    owner.append(owner,2,4);
    if (owner.size() != 28 || owner.substr(24) != "cdef" ||
        owner.c_str()[28] != '\0') return 8;
    owner.reserve(64);
    if (owner.capacity() < 64 || owner.size() != 28) return 9;

    std::string fill(3,'x');
    fill.resize(5,'y'); fill.push_back('z'); fill.pop_back();
    if (fill != "xxxyy" || fill.front() != 'x' || fill.back() != 'y') return 10;
    fill.assign(4,'q');
    if (fill != "qqqq") return 11;
    fill = "text";
    fill += '!';
    if (fill != "text!" || fill.at(4) != '!') return 12;
    fill.clear();
    if (!fill.empty() || fill.c_str()[0] != '\0') return 13;

    std::string sliced(path,1,3);
    if (sliced.size() != 3 || sliced[0] != 'b' || sliced[1] != '\0' ||
        std::char_traits<char>::to_int_type(sliced[2]) != 255 ||
        path.substr(5) != "" || path.substr(4,999) != "z") return 14;
    if (path.find('\0') != 2 || path.rfind('\0') != 2 ||
        path.find(raw+2,0,2) != 2 || path.find("",5) != 5 ||
        path.find("",6) != std::string::npos || path.find("z",5) != std::string::npos) return 15;
    std::string repeated("ababa");
    if (repeated.find("ba") != 1 || repeated.rfind("ba") != 3 ||
        repeated.rfind('a',2) != 2 || repeated.rfind("missing") != std::string::npos) return 16;
    std::string digits("0123x45");
    if (digits.find_first_not_of("0123456789") != 4 ||
        digits.find_first_of("xy") != 4 ||
        std::string("0123").find_first_not_of("0123456789") != std::string::npos) return 17;
    if (path.compare(0,2,"ab") != 0 ||
        path.compare(2,2,raw+2,2) != 0 ||
        std::string(raw+3,1).compare("z") <= 0) return 18;
    std::string joined = "pre" + std::string("fix") + ':' + std::string("path");
    if (joined != "prefix:path" || std::string("a") >= std::string("b")) return 19;

    std::string iter("abc");
    if (iter.end()-iter.begin() != 3 || *iter.begin() != 'a') return 20;
    iter.data()[1] = 'x';
    std::swap(iter,joined);
    if (iter != "prefix:path" || joined != "axc") return 21;
    std::allocator<char> allocator = path.get_allocator();
    char* block = allocator.allocate(4);
    block[0] = 'z'; block[3] = 'q';
    if (block[0] != 'z' || block[3] != 'q') return 22;
    allocator.deallocate(block,4);

    cx::native::OutputStream& stream = cx::native::standard_output();
    stream.write(path.data(),path.size()).write("\n",1)
          .write(iter.data(),iter.size()).flush();
    if (!stream.good()) return 23;
    return 42;
}
