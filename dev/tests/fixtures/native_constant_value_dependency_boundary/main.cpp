// SPDX-License-Identifier: Apache-2.0
#include "sema/constant_values.h"

const sema::UnionSelection* selection_owner();
unsigned actual_fundamental_count();
long long selection_offset(const sema::UnionSelection*);

int main() {
    sema::ConstPlace place = sema::ConstPlace();
    const sema::UnionSelection* selection = selection_owner();
    if (!selection || selection_offset(selection)!=42) return 1;
    place.variant = selection;
    place.selected_union_path=true;
    place.object=16;
    place.generation=19;
    place.offset=7;
    place.flags=sema::kPastEnd;
    sema::ConstValue pointer=sema::PointerTo(place,nullptr);
    sema::ConstPlace restored=sema::PlaceOf(pointer,nullptr);
    if(restored.variant!=selection || !restored.selected_union_path ||
       restored.object!=16 || restored.generation!=19 || restored.offset!=7 ||
       restored.flags!=sema::kPastEnd) return 2;
    if (actual_fundamental_count()!=static_cast<unsigned>(FundamentalType::Char8T)+1) return 3;
    place.selected_union_path=false;
    pointer=sema::PointerTo(place,nullptr);
    restored=sema::PlaceOf(pointer,nullptr);
    if(restored.variant || restored.selected_union_path) return 4;
    return 42;
}
