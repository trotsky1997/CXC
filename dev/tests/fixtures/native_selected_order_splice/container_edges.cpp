// SPDX-License-Identifier: Apache-2.0
#include <map>
#include <string>
#include <vector>

int main() {
    using M = std::map<std::string, std::string>;
    using V = std::vector<std::string>;
    const std::vector<std::string> keys = {"", "a", std::string("a\0", 2), "aa"};
    const std::vector<std::string> vals = {"", "x", std::string("x\0", 2), "xx"};


    // Integer ranks define the expected lexical order independently of the
    // string and container operators under test.
    for (int ak = 0; ak < 4; ++ak) {
        for (int av = 0; av < 4; ++av) {
            for (int bk = 0; bk < 4; ++bk) {
                for (int bv = 0; bv < 4; ++bv) {
                    M a, b;
                    a.emplace(keys[ak], vals[av]);
                    a.emplace(keys[ak], vals[(av + 1) % 4]);
                    b.emplace(keys[bk], vals[bv]);
                    b.emplace(keys[bk], vals[(bv + 1) % 4]);
                    const int ar = ak * 4 + av;
                    const int br = bk * 4 + bv;
                    if ((a < b) != (ar < br)) return 1;
                    if ((b < a) != (br < ar)) return 2;
                }
            }
        }
    }

    // Vector oracle: compare integer-coded elements, then length.
    for (int al = 0; al <= 2; ++al) {
        for (int bl = 0; bl <= 2; ++bl) {
            for (int ac = 0; ac < 4; ++ac) {
                for (int bc = 0; bc < 4; ++bc) {
                    V a, b;
                    for (int i = 0; i < al; ++i) a.push_back(vals[ac]);
                    for (int i = 0; i < bl; ++i) b.push_back(vals[bc]);
                    const int ar = al == 0 ? 0 : 2 * ac + al;
                    const int br = bl == 0 ? 0 : 2 * bc + bl;
                    if ((a < b) != (ar < br)) return 3;
                    if ((b < a) != (br < ar)) return 4;
                }
            }
        }
    }

    M forward, reverse;
    forward.emplace("b", "v");
    forward.emplace("a", "v");
    reverse.emplace("a", "v");
    reverse.emplace("b", "v");
    if (!(forward == reverse) || forward.size() != 2) return 39;
    if (forward < reverse || reverse < forward) return 40;
    return 42;
}
