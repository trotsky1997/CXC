// SPDX-License-Identifier: Apache-2.0
#include "shared.hpp"

// Actual selected Linux x64 pointer/count ABI. Layout is producer-specific;
// the public interface only promises a view of the const backing elements.
static_assert(sizeof(std::initializer_list<int>)==2*sizeof(void*));
static_assert(sizeof(std::initializer_list<Tracked>)==2*sizeof(void*));
static_assert(noexcept(std::initializer_list<int>()));

int main() {
    std::initializer_list<int> defaulted;
    std::initializer_list<int> empty{};
    if (!defaulted.empty() || defaulted.size()!=0 || defaulted.begin()!=defaulted.end() ||
        !empty.empty() || empty.begin()!=empty.end() || observe_ints({})!=0) return 1;
    std::initializer_list<int> local{1,2,3};
    std::initializer_list<int> view(local);
    if (local.size()!=3 || local.empty() || local.begin()!=view.begin() ||
        local.end()!=view.end() || view.data()!=local.data() ||
        *(local.begin()+1)!=2 || observe_ints(view)!=123 ||
        observe_ints({3,2,1})!=321) return 2;
    auto deduced={4,2};
    if (deduced.size()!=2 || observe_ints(deduced)!=42) return 3;
    Counts local_counts{0,0,0,0,0,0};
    {
        std::initializer_list<Tracked> owning{Tracked(&local_counts,1),Tracked(&local_counts,2)};
        if (local_counts.attempts!=2 || local_counts.made!=2 || local_counts.copies!=0 ||
            local_counts.live!=2 || local_counts.destroyed!=0) return 4;
        std::initializer_list<Tracked> alias(owning);
        if (alias.data()!=owning.data() || alias.size()!=2 ||
            observe_items(alias)!=12 || local_counts.copies!=0 || local_counts.live!=2) return 5;
    }
    if (local_counts.live!=0 || local_counts.destroyed!=2 || local_counts.order!=21) return 6;
    Counts temporary_counts{0,0,0,0,0,0};
    if (observe_items({Tracked(&temporary_counts,3),Tracked(&temporary_counts,4)})!=34) return 7;
    if (temporary_counts.attempts!=2 || temporary_counts.made!=2 ||
        temporary_counts.copies!=0 || temporary_counts.live!=0 ||
        temporary_counts.destroyed!=2 || temporary_counts.order!=43) return 8;
    Counts unwind_counts{0,0,0,0,0,0};
    bool caught=false;
    try {
        observe_items({Tracked(&unwind_counts,5),Tracked(&unwind_counts,-7),Tracked(&unwind_counts,6)});
        return 9;
    } catch (const Limit& error) {
        caught=error.id==-7;
    }
    if (!caught || unwind_counts.attempts!=2 || unwind_counts.made!=1 ||
        unwind_counts.copies!=0 || unwind_counts.live!=0 ||
        unwind_counts.destroyed!=1 || unwind_counts.order!=5) return 10;
    return 42;
}
