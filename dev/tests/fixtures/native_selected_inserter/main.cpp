// SPDX-License-Identifier: Apache-2.0
#include <iterator>
#include <vector>
#include <algorithm>
#include <string>
#include <stdexcept>
#include <cx/native_exception_base.hpp>
#include <cx/utility_core.hpp>
int copies=0,attempts=0,moves=0,alive=0;
struct Tracked {
    int value;
    bool reject;
    Tracked(int v,bool r=false) noexcept:value(v),reject(r){++alive;}
    Tracked(const Tracked& v):value(v.value),reject(v.reject){
        ++attempts;if(reject)throw std::bad_alloc();
        ++copies;++alive;
    }
    Tracked(Tracked&& v) noexcept:value(v.value),reject(v.reject){++moves;++alive;}
    Tracked& operator=(const Tracked&)=delete;
    Tracked& operator=(Tracked&&)=delete;
    ~Tracked() noexcept {--alive;}
};
int main(){
    {
        std::vector<int> values;
        auto out=std::inserter(values,values.end());
        // Empty live end and actual pre/post-increment/dereference identity.
        if(&*out!=&out||&++out!=&out||&(out++)!=&out)return 1;
        unsigned growths=0;
        for(int i=0;i<33;++i){
            const auto cap=values.capacity();
            if(i%2==0){const int value=i;*out++=value;}
            else *out++=static_cast<int>(i);
            if(values.capacity()>cap)++growths;
        }
        if(values.size()!=33||growths<2)return 2;
        for(int i=0;i<33;++i)if(values[i]!=i)return 3;
        // A separately refreshed middle cursor, insert before old position.
        auto mid=std::inserter(values,values.begin()+2);
        const int ninety=90;*mid=ninety;*mid++=91;
        if(values.size()!=35||values[0]!=0||values[1]!=1||values[2]!=90||
           values[3]!=91||values[4]!=2||values.back()!=32)return 4;
        auto front=std::inserter(values,values.begin());
        *front++=-2;*front++=-1;
        if(values.size()!=37||values[0]!=-2||values[1]!=-1||values[2]!=0)return 5;
        int input[3]={2,3,4};
        auto result=std::transform(input,input+3,std::inserter(values,values.end()),
            [](int v){return v+10;});
        *result++=15;
        if(values.size()!=41||values[37]!=12||values[38]!=13||values[39]!=14||values[40]!=15)return 6;
        if(values[0]!=-2||values[1]!=-1||values[2]!=0||values[3]!=1||values[4]!=90||values[5]!=91)return 6;
        for(int i=6;i<37;++i)if(values[i]!=i-4)return 6;
    }
    {
        std::vector<std::string> names;
        auto out=std::inserter(names,names.end());
        const std::string left("left");std::string right("right");
        *out++=left;*out++=cx::rt::move(right);
        *out++=std::string("tail");
        if(names.size()!=3||names[0]!="left"||names[1]!="right"||names[2]!="tail"||
           left!="left"||names[0].data()==left.data())return 7;
    }
    {
        std::vector<Tracked> owner;
        owner.reserve(2);owner.push_back(Tracked(1));owner.push_back(Tracked(2));
        auto pos=std::inserter(owner,owner.begin()+1);
        Tracked rejected(9,true);
        const auto cap=owner.capacity();auto* data=owner.data();const int living=alive;
        const int old_attempts=attempts;bool caught=false;
        // Deterministic real typed element-copy failure, not a forced kernel OOM.
        try{*pos=rejected;}catch(const std::bad_alloc&){caught=true;}
        if(!caught||owner.size()!=2||owner.capacity()!=cap||owner.data()!=data||
           owner[0].value!=1||owner[1].value!=2||alive!=living||attempts!=old_attempts+1)return 8;
        // True mutation on successful insertion through the same adapter
        // confirms failure did not advance or invalidate its live cursor.
        *pos++=Tracked(7);
        if(owner.size()!=3||owner[0].value!=1||owner[1].value!=7||owner[2].value!=2)return 9;
        Tracked eight(8);*pos=eight;
        if(owner.size()!=4||owner[2].value!=8||owner[3].value!=2||copies<1)return 10;
    }
    if(alive!=0||moves==0)return 11;
    return 42;
}
