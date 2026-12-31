// SPDX-License-Identifier: Apache-2.0
#include <memory>
#include <set>
#include <tuple>
#include <string>
#include <utility>

int drops=0;
struct Handle {int id;};
extern "C" int close_handle(Handle* resource){
    drops+=resource->id;
    delete resource;
    return 1;
}
extern "C" void free_handle(Handle* resource) noexcept {
    drops+=resource->id;
    delete resource;
}

int main(){
    using Owned=std::unique_ptr<Handle,decltype(&close_handle)>;
    static_assert(!__is_constructible(Owned));
    static_assert(!__is_constructible(Owned,decltype(nullptr)));
    static_assert(!__is_constructible(Owned,Handle*));
    {
        Owned a(new Handle{1},close_handle);
        Owned b(nullptr,close_handle);
        b=std::move(a);
        if(a || !b || b->id!=1 || drops)return 1;
        b.reset(new Handle{2});
        if(drops!=1)return 2;
        Owned c(new Handle{4},close_handle);
        c.swap(b);
        auto* released=b.release();
        if(!released || c->id!=2 || released->id!=4)return 3;
        std::unique_ptr<Handle,decltype(&free_handle)> d(released,free_handle);
    }
    if(drops!=7)return 4;
    const std::set<int> ordered{3,1,4,2};
    int next=4;
    for(auto i=ordered.rbegin();i!=ordered.rend();++i)if(*i!=next--)return 5;
    if(next || *ordered.crbegin()!=4)return 6;
    using Record=std::tuple<bool,int,bool,long long,std::string>;
    const Record key{true,12,true,45LL,"x"};
    if(!(key>Record{false,99,true,46LL,"z"}) || key>Record{true,13,false,0LL,"a"} ||
       key>key || !(key>Record{true,12,true,45LL,"w"}))return 7;
    return 42;
}
