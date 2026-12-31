// SPDX-License-Identifier: Apache-2.0
#include <array>
#include <bit>
#include <deque>
#include <iterator>
#include <memory>
#include <stack>
#include <string_view>
#include <utility>
#include <vector>

static_assert(std::rotl(0x81234567u,4)==0x12345678u);
static_assert(std::rotr(0x81234567u,-4)==0x12345678u);
static_assert(std::rotl(static_cast<unsigned char>(0x81),-1)==0xc0);
static_assert(std::rotr(9ULL,(-2147483647-1))==9ULL);
static_assert(std::rotl(7u,32)==7u);
constexpr auto names=std::to_array<std::string_view>({"date","te","trailer"});
static_assert(names.size()==3 && names[1]=="te");

struct Interface {
    virtual int read() const=0;
    virtual ~Interface()=default;
};
struct Implementation:Interface {
    int* live;
    explicit Implementation(int& n) : live(&n) { ++*live; }
    ~Implementation() override { --*live; }
    int read() const override { return 42; }
};
struct Secret:private Interface {};
static_assert(!__is_constructible(std::unique_ptr<Interface>,std::unique_ptr<Secret>&&));
static_assert(!__is_constructible(std::unique_ptr<Implementation>,std::unique_ptr<Interface>&&));
std::unique_ptr<Interface> open(int& n) {
    return std::make_unique<Implementation>(n);
}
struct Item {
    int key;
    Item(int k) : key(k) { if(k<0) throw 61; }
    Item(const Item&)=delete;
    Item(Item&&)=default;
    Item& operator=(Item&&)=default;
};
struct KeyState {int live=0, fail=-1;};
struct Key {
    KeyState* state;
    int number;
    Key(KeyState& s,int n):state(&s),number(n){++state->live;}
    Key(const Key& k):state(k.state),number(k.number) {
        if(state->fail==0)throw 62;
        if(state->fail>0)--state->fail;
        ++state->live;
    }
    ~Key(){--state->live;}
};
struct First {using value_type=First;int n;};
struct Second {
    using value_type=Second;
    int n;
    explicit Second(const First& v):n(v.n) {}
};
int main() {
    int live=0;
    {
        auto a=open(live);
        auto b=std::make_unique<Implementation>(live);
        auto* actual=b.get();
        a=std::move(b);
        if (live!=1 || b || a.get()!=actual || a->read()!=42) return 1;
    }
    if (live) return 2;
    constexpr int fields[4]={10,11,20,1};
    auto [from,before,to,after]=std::to_array(fields);
    if (from+before+to+after!=42) return 3;
    std::deque<Item> q;
    try {q.emplace_front(-1);return 4;} catch(int n) {if(n!=61 || !q.empty())return 5;}
    q.emplace_back(1024);
    Item* center=&q.front();
    for(int i=1;i<=1024;++i) {
        q.emplace_front(1024-i);
        q.emplace_back(1024+i);
    }
    try {q.emplace_front(-1);return 6;} catch(int n) {if(n!=61)return 7;}
    if (q.size()!=2049 || center!=&q[1024] || q.front().key!=0 || q.back().key!=2048) return 8;
    const auto count=std::erase_if(q,[](const Item& x) {return x.key%2;});
    if (count!=1024 || q.size()!=1025) return 9;
    for(unsigned i=0;i<q.size();++i)if (q[i].key!=int(2*i))return 10;
    q.clear();
    q.push_front(Item(42));
    if (q.front().key!=42) return 11;
    std::stack<int> s;
    for(int i=0;i<1000;++i)s.push(i);
    for(int i=999;i>=0;--i){if(s.top()!=i)return 12;s.pop();}
    if (!s.empty()) return 13;
    std::deque<std::unique_ptr<int>> ready,cancelled,dropped;
    ready.push_back(std::make_unique<int>(5));
    for(int i=0;i<513;++i)cancelled.push_back(std::make_unique<int>(i+6));
    auto* retained=&ready.front();
    dropped.swap(ready);
    auto moved=dropped.insert(dropped.end(),std::make_move_iterator(cancelled.begin()),
                               std::make_move_iterator(cancelled.end()));
    if(!ready.empty() || moved!=dropped.begin()+1 || **moved!=6 ||
       retained!=&dropped.front() || dropped.size()!=514) return 14;
    for(unsigned i=0;i<cancelled.size();++i)
        if(cancelled[i] || *dropped[i+1]!=int(i+6))return 15;
    int first[]={1,2},next[]={3,4};
    std::deque<int> numbers{5,6};
    int* original=&numbers.front();
    if(*numbers.insert(numbers.begin(),first,first+2)!=1 || original!=&numbers[2])return 16;
    if(*numbers.insert(numbers.begin()+2,next,next+2)!=3 || numbers.size()!=6)return 17;
    for(unsigned i=0;i<numbers.size();++i)if(numbers[i]!=int(i+1))return 18;
    int bad[]={11,12,-1};
    try {q.insert(q.end(),bad,bad+3);return 19;}catch(int n){if(n!=61)return 20;}
    if(q.size()!=1 || q.front().key!=42)return 21;
    KeyState state;
    {
        std::vector<std::pair<const Key,int>> fields;
        fields.reserve(4);
        const auto capacity=fields.capacity();
        for(unsigned i=0;i<capacity;++i)fields.emplace_back(Key(state,i),i+10);
        auto* start=fields.data();
        state.fail=1;
        try {fields.reserve(capacity+1);return 22;}catch(int n){if(n!=62)return 23;}
        if(fields.data()!=start || state.live!=int(capacity))return 24;
        state.fail=2;
        try {fields.push_back(fields.front());return 25;}catch(int n){if(n!=62)return 26;}
        if(fields.data()!=start || fields.size()!=capacity || fields.capacity()!=capacity ||
           state.live!=int(capacity))return 27;
        for(unsigned i=0;i<capacity;++i)
            if(fields[i].first.number!=int(i) || fields[i].second!=int(i+10))return 28;
        state.fail=-1;
        fields.push_back(fields.front());
        if(fields.back().first.number!=0 || fields.back().second!=10)return 29;
    }
    if(state.live)return 30;
    const First input[]={{17},{25}};
    std::vector<Second> converted(input,input+2);
    if(converted.size()!=2 || converted[0].n+converted[1].n!=42)return 31;
    return 42;
}
