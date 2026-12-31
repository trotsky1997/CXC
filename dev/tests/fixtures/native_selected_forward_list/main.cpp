// SPDX-License-Identifier: Apache-2.0
#include <forward_list>
#include <algorithm>
struct ReverseInput {
    const int* next;
    int operator*() const noexcept { return next[-1]; }
    ReverseInput& operator++() noexcept { --next;return *this; }
    bool operator!=(const ReverseInput& x) const noexcept { return next!=x.next; }
};
struct Limit {int value;};
int live=0,created=0,destroyed=0,copy_count=0,block_copy=0;
struct Item {
    int value;
    explicit Item(int x):value(x) { if(x==9)throw Limit{9};++live;++created; }
    Item(const Item& x):value(x.value) {
        if(block_copy==x.value)throw Limit{x.value};
        ++live;++created;++copy_count;
    }
    ~Item() noexcept { --live;++destroyed; }
};
int main() {
    {
        std::forward_list<int> values;
        if(!values.empty()||values.begin()!=values.end())return 1;
        values.push_front(99);
        const int source[]={1,2,3};
        values.clear();
        // Exact vendor transform protocol: reverse input, one actual
        // front insertion per transformed value, original order retained.
        std::transform(ReverseInput{source+3},ReverseInput{source},
                       std::front_inserter(values),[](int v){return v+10;});
        const auto& view=values;
        auto i=view.begin();
        if(*i!=11)return 2;
        ++i;if(*i!=12)return 3;
        ++i;if(*i!=13)return 4;
        ++i;if(i!=view.end())return 5;
        const int* retained=&values.front();
        std::forward_list<int> copy(values);
        if(copy.front()!=11||&copy.front()==retained)return 6;
        copy.front()=42;
        if(values.front()!=11)return 7;
        const int* transferred=&copy.front();
        std::forward_list<int> moved(std::move(copy));
        if(!copy.empty()||&moved.front()!=transferred||moved.front()!=42)return 8;
        moved.pop_front();
        if(moved.front()!=12)return 9;
        moved.clear();
        if(!moved.empty())return 10;
    }
    {
        std::forward_list<Item> a;
        a.emplace_front(3);a.emplace_front(2);a.emplace_front(1);
        if(live!=3||created!=3||a.front().value!=1)return 11;
        try {a.emplace_front(9);return 12;}catch(const Limit& e){if(e.value!=9)return 13;}
        if(live!=3||created!=3||destroyed!=0||a.front().value!=1)return 14;
        std::forward_list<Item> dest;
        dest.emplace_front(7);
        const Item* original=&dest.front();
        block_copy=2;
        try { dest=a;return 15; }catch(const Limit& e){if(e.value!=2)return 16;}
        if(live!=4||created!=5||destroyed!=1||copy_count!=1||
           &dest.front()!=original||dest.front().value!=7||a.front().value!=1)return 17;
        block_copy=0;
        dest=a;
        if(live!=6||created!=8||destroyed!=2||copy_count!=4||
           dest.front().value!=1||&dest.front()==&a.front())return 18;
        const Item* transferred=&dest.front();
        std::forward_list<Item> moved;
        moved=std::move(dest);
        if(!dest.empty()||&moved.front()!=transferred||live!=6)return 19;
        moved.clear();
        if(live!=3||destroyed!=5)return 20;
    }
    if(live!=0||created!=8||destroyed!=8||copy_count!=4)return 21;
    return 42;
}
