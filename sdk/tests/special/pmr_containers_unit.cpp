// SPDX-License-Identifier: Apache-2.0
#include <memory_resource>
#include <vector>
#include <string>
#include <utility>
#include "pmr_test_resource.hpp"
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
int main(){
    PmrCountingResource first,second;
    using IntAllocator=std::pmr::polymorphic_allocator<int>;
    using Vector=std::vector<int,IntAllocator>;
    {
        Vector original{IntAllocator(&first)};
        for(int i=0;i<16;++i)original.push_back(i);
        expect(first.live>0 && original.get_allocator().resource()==&first);
        PmrDefaultGuard restore(&second);
        Vector copied(original);
        expect(copied==original && copied.get_allocator().resource()==&second);
        Vector assigned{IntAllocator(&second)};
        assigned=std::move(original);
        expect(assigned.size()==16 && assigned[15]==15 && assigned.get_allocator().resource()==&second);
        using CharAllocator=std::pmr::polymorphic_allocator<char>;
        using Text=std::basic_string<char,std::char_traits<char>,CharAllocator>;
        Text text{CharAllocator(&first)};text.assign(80,'x');
        expect(text.size()==80 && text.get_allocator().resource()==&first);
        using TextAllocator=std::pmr::polymorphic_allocator<Text>;
        std::vector<Text,TextAllocator> nested{TextAllocator(&second)};
        nested.emplace_back(90,'y');
        expect(nested[0].get_allocator().resource()==&second && nested[0].size()==90);
    }
    expect(first.live==0 && second.live==0 && first.matched && second.matched);
    expect(first.allocations==first.deallocations && second.allocations==second.deallocations);
    return finish();
}
