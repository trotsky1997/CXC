// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
struct DeletedMove {
    DeletedMove& operator=(const DeletedMove&);
    DeletedMove& operator=(DeletedMove&&)=delete;
};
static_assert(std::is_move_assignable<DeletedMove>::value);
int main(){return 42;}
