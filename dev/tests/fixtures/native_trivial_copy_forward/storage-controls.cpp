// SPDX-License-Identifier: Apache-2.0
#include <cx/trivial_copy_patterns.hpp>
int main(){
    // Actual prior ODR-use of the true member; later value read cannot remove it.
    const bool* before=&cx::rt::is_trivially_copyable<int>::value;
    bool a=cx::rt::is_trivially_copyable_v<int>;
    // A value-only false member read followed by actual reference demand restores storage.
    bool b=cx::rt::is_trivially_copyable_v<void>;
    const bool& after=cx::rt::is_trivially_copyable<void>::value;
    // Variable-template storage itself is separately address/reference demanded.
    const bool* var_address=&cx::rt::is_trivially_copyable_v<int>;
    const bool& var_reference=cx::rt::is_trivially_copyable_v<void>;
    if(*before&&a&&!b&&!after&&*var_address&&!var_reference)return 42;
    return 1;
}
