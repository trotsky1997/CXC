// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <string_view>
#include <stdexcept>
#include <utility>
using S=std::string;
using V=std::string_view;
struct Illegal {};
template<class T> concept CanContain=requires(T a,Illegal b){ a.contains(b); };
static_assert(!CanContain<S> && !CanContain<V>);
static_assert(!V{}.starts_with('a') && !V{}.ends_with('a'));
static_assert(V("A\0B",3).starts_with('A') && V("A\0B",3).ends_with('B'));
static_assert(V("A\0B",3).starts_with(V("A\0",2)) && V("A\0B",3).ends_with(V("\0B",2)));
static_assert(V("A\0B",3).find_first_not_of('A')==1);
static_assert(V("A\0B",3).at(2)=='B');
static_assert(std::u16string_view(u"x\0y",3).at(1)==0);
static_assert(V("ab-c").compare(0,2,"ab")==0);
static_assert(V("ab-c").compare(1,V::npos,"xbc",1,1)>0);
static_assert(V("a\0b",3).compare(1,2,"\0b",2)==0);
static_assert(V("ababa").rfind("aba")==2 && V("ababa").rfind("aba",1)==0);
static_assert(V("ab").rfind("")==2 && V("").rfind("x")==V::npos);
static_assert(V("a\0a\0",4).rfind("a\0",V::npos,2)==2);
static_assert(noexcept(std::declval<const S&>().starts_with(V{})));
static_assert(noexcept(std::declval<const S&>().ends_with('a')));
static_assert(noexcept(std::declval<const S&>().find_first_not_of('a')));
#if __cplusplus > 202002L
#if !defined(__cpp_lib_string_contains) || __cpp_lib_string_contains < 202011L
#error C++23 string contains feature missing
#endif
static_assert(!V{}.contains('a') && V{}.contains(V{}));
static_assert(V("A\0B",3).contains('\0') && V("A\0B",3).contains(V("\0B",2)));
static_assert(!V("A\0B",3).contains("AB"));
static_assert(noexcept(std::declval<const S&>().contains(V{})));
#endif

int main() {
    const std::u32string owner(U"A\0\U0001F603",3);
    const std::u32string_view borrowed=owner;
    if(borrowed.data()!=owner.data() || borrowed.size()!=3 || borrowed.at(2)!=0x1f603)return 21;
    try { (void)borrowed.at(3); return 22; }
    catch(const std::out_of_range&) {}
    try { (void)V("a").at(1); return 23; }
    catch(const std::out_of_range&) {}
    try { (void)V("a").compare(2,0,V{}); return 24; }
    catch(const std::out_of_range&) {}
    const S record("a\0b",3);
    const V separators("\r\n\0",3);
    if (record.find_first_of(separators)!=1 || record.find_last_of(separators)!=1 ||
        record.find_first_not_of(separators,1)!=2 || record.find_last_not_of(separators,1)!=0 ||
        record.find_first_of(V{})!=S::npos) return 25;
    S s;
    S path("a");
    path.insert(1,2,'/');
    char tail[]={'b','\0','c'};
    path.append(tail,tail+3);
    if(path.size()!=6 || path.rfind(V(tail,3))!=3 || path.find(V(tail+1,2))!=4 ||
       path.compare(1,2,V("//"))!=0 || path.compare(V(path.data(),path.size()))!=0)return 26;
    if(s.starts_with('\0') || s.ends_with('\0') || !s.starts_with(V{}) || !s.ends_with(""))return 1;
    const char bytes[]={'A','A','\0',char(0xff),'Z','\0'};
    V v(bytes,6);
    if(&(s=v)!=&s || s.size()!=6 || s.data()[6]!='\0')return 2;
    if(!s.starts_with('A') || !s.starts_with(v.substr(0,4)) || s.starts_with("AAB"))return 3;
    if(!s.ends_with('\0') || !s.ends_with(v.substr(3,3)) || s.ends_with('Z') || s.ends_with("Z"))return 4;
    if(s.find_first_not_of('A')!=2 || s.find_first_not_of('\0',2)!=3 ||
       s.find_first_not_of('A',S::npos)!=S::npos || s.find_first_not_of('\0',5)!=S::npos)return 5;
#if __cplusplus > 202002L
    if(!s.contains('\0') || !s.contains(v.substr(1,3)) || s.contains("AAZ") ||
       !s.contains("AA") || !s.contains(V{}) || !s.contains(char(0xff)))return 6;
    if(!v.contains(v.substr(1,3)) || !v.contains("AA") || v.contains("AAZ"))return 7;
#endif
    V part(s.data()+1,4);
    s=part;
    if(s.size()!=4 || s[0]!='A' || s[1]!='\0' || s[2]!=char(0xff) || s[3]!='Z')return 8;
    s.reserve(32);
    if(&(s+=V(s.data(),s.size()))!=&s || s.size()!=8 || s[5]!='\0' || s[7]!='Z')return 9;
    s=V{};
    if(!s.empty() || s.data()[0]!='\0')return 10;
    S grow(64,'q');
    grow[1]='\0';
    grow+=V(grow.data(),grow.size());
    if(grow.size()!=128 || grow[65]!='\0' || grow[127]!='q' || grow.data()[128]!='\0')return 11;
    grow=V("ok");
    grow+='!';
    if(!grow.ends_with("k!") || !grow.starts_with(S("ok")))return 12;
    return 42;
}
