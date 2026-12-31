// SPDX-License-Identifier: Apache-2.0
namespace included {
struct Other { char pad; long extent; };
inline int outside() { return sizeof(Other); }
}
