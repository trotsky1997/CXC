// SPDX-License-Identifier: Apache-2.0
#include "bridge.hpp"
#include <string>
#include <map>
struct Limit{int value;};
int live=0,created=0,destroyed=0,fail_copy=0;
struct Tracked{
    int value;
    explicit Tracked(int v):value(v){++live;++created;}
    Tracked(const Tracked& x):value(x.value){if(value==fail_copy)throw Limit{value};++live;++created;}
    ~Tracked()noexcept{--live;++destroyed;}
};
struct MoveOnly{
    int value;
    explicit MoveOnly(int v):value(v){}
    MoveOnly(const MoveOnly&)=delete;
    MoveOnly(MoveOnly&& x)noexcept:value(x.value){x.value=-1;}
};
template<std::size_t... I> constexpr std::size_t sequence_sum(std::index_sequence<I...>){return (std::size_t(0)+...+I);}
template<class... T> int sum_tuple(const std::tuple<T...>& value){
    return std::get<0>(value)+std::get<1>(value);
}
int main(){
    static_assert(std::tuple_size<std::tuple<>>::value==0);
    static_assert(std::tuple_size_v<std::tuple<int,bool>> ==2);
    static_assert(std::is_same<std::tuple_element_t<1,std::tuple<int,bool>>,bool>::value);
    static_assert(std::is_same<std::tuple_element_t<0,const std::tuple<int,bool>>,const int>::value);
    static_assert(std::is_same<std::tuple_element_t<0,const std::tuple<int&,bool>>,int&>::value);
    static_assert(std::is_same<decltype(std::get<0>(std::declval<std::tuple<int,bool>&>())),int&>::value);
    static_assert(std::is_same<decltype(std::get<0>(std::declval<const std::tuple<int,bool>&>())),const int&>::value);
    static_assert(std::is_same<decltype(std::get<0>(std::declval<std::tuple<int,bool>&&>())),int&&>::value);
    static_assert(std::is_same<decltype(std::get<0>(std::declval<const std::tuple<int,bool>&&>())),const int&&>::value);
    static_assert(std::is_same<decltype(std::get<0>(std::declval<const std::tuple<int&>&&>())),int&>::value);
    static_assert(std::make_index_sequence<0>::size()==0);
    static_assert(std::make_index_sequence<128>::size()==128);
    static_assert(sequence_sum(std::make_index_sequence<8>{})==28);
    static_assert(std::is_same<std::index_sequence_for<int,char,bool>,std::index_sequence<0,1,2>>::value);
    static_assert(std::is_same<std::make_integer_sequence<int,3>,std::integer_sequence<int,0,1,2>>::value);
    std::tuple<int,int> value(3,4);
    std::tuple<int,int> zero;
    if(sum_tuple(zero)!=0)return 1;
    auto result=transformed_tuple(value);
    if(sum_tuple(value)!=7||std::get<1>(result)!=39||modify_tuple(value,result)!=42)return 2;
    int x=1,y=2;
    auto owned=std::make_tuple(x,y);
    const auto tied=std::tie(x,y);
    std::get<0>(tied)=4;
    if(x!=4||std::get<0>(owned)!=1)return 3;
    std::tie(x,y)=std::make_tuple(10,20);
    if(x!=10||y!=20)return 4;
    std::tie(x,y)=std::pair<int,int>{30,40};
    if(x!=30||y!=40)return 5;
    auto refs=std::tie(x,y);auto copied_refs=refs;
    std::get<1>(copied_refs)=42;if(y!=42)return 6;
    if(!(std::tie(x,y)==std::make_tuple(30,42))||!(std::make_tuple(30,41)<std::tie(x,y)))return 7;
    std::pair<int,bool> p{42,true};
    static_assert(std::tuple_size<decltype(p)>::value==2);
    static_assert(std::is_same<std::tuple_element_t<1,decltype(p)>,bool>::value);
    std::get<0>(p)=17;if(p.first!=17||!std::get<1>(p))return 8;
    auto eight=std::make_tuple(1,2,3,4,5,6,7,8);
    if(std::get<7>(eight)!=8||!(std::tuple<>{}==std::tuple<>{}))return 9;
    {
        MoveOnly item(42);
        auto moved=std::make_tuple(std::move(item));
        if(item.value!=-1||std::get<0>(moved).value!=42)return 10;
        MoveOnly out=std::get<0>(std::move(moved));
        if(out.value!=42||std::get<0>(moved).value!=-1)return 11;
    }
    {
        Tracked first(1),second(2);fail_copy=2;
        try{std::tuple<Tracked,Tracked> failed(first,second);return 12;}
        catch(const Limit& l){if(l.value!=2)return 13;}
        if(live!=2||created!=3||destroyed!=1)return 14;
        fail_copy=0;
        {std::tuple<Tracked,Tracked> good(first,second);
            if(live!=4||std::get<1>(good).value!=2)return 15;}
        if(live!=2||created!=5||destroyed!=3)return 16;
    }
    if(live!=0||created!=5||destroyed!=5)return 17;
    {
        std::string text("cx");
        auto snapshot=std::make_tuple(text,7);
        text[0]='z';
        auto moved=std::move(snapshot);
        if(std::get<0>(moved)!="cx"||text!="zx"||std::get<1>(moved)!=7)return 18;
        using Key=std::tuple<std::string,int>;
        std::map<Key,int> keys;
        keys.emplace(std::make_tuple(std::string("beta"),2),8);
        keys.emplace(std::make_tuple(std::string("alpha"),3),9);
        keys.emplace(std::make_tuple(std::string("alpha"),2),42);
        Key probe(std::string("alpha"),2);
        auto found=keys.find(probe);
        if(found==keys.end()||found->second!=42||keys.begin()!=found)return 19;
        ++found;if(std::get<1>(found->first)!=3)return 20;
    }
    return 42;
}
