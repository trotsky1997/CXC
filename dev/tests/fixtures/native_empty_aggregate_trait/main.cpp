// SPDX-License-Identifier: Apache-2.0
#include <initializer_list>
#include <string>
#include <type_traits>
namespace probe {
template<class T> struct identity_tag {};
template<class T> struct json_ref { const T* value; };
struct Node { int value; };
using Tag=identity_tag<std::initializer_list<json_ref<Node>>>;
struct Empty {};
}
using Tag=probe::Tag;
using Empty=probe::Empty;
static_assert(std::is_constructible<Tag>::value);
static_assert(std::is_default_constructible<Tag>::value);
static_assert(std::is_constructible<Tag,const Tag&>::value);
static_assert(std::is_constructible<Tag,Tag&&>::value);
static_assert(!std::is_constructible<Tag,std::string>::value);
static_assert(!std::is_constructible<Tag,const std::string&>::value);
static_assert(!std::is_constructible<Tag,int,int>::value);
static_assert(!__is_constructible(Tag,const int&,double&&));
static_assert(!__is_nothrow_constructible(Tag,std::string));
static_assert(!__is_trivially_constructible(Tag,std::string));
static_assert(__is_constructible(Empty));
static_assert(!__is_constructible(Empty,int));
static_assert(__is_constructible(Empty,const Empty&));
static_assert(__is_constructible(Empty,Empty&&));
struct Constructor { explicit Constructor(int) noexcept {} };
static_assert(__is_constructible(Constructor,int));
static_assert(!__is_constructible(Constructor,int,int));
// Actual vendor-shaped selected trait chooses the false-token route;
// a genuine same-tag copy retains its prior constructor path.
template<class T,typename std::enable_if<!std::is_constructible<Tag,T>::value,int>::type=0>
int choose() { return 19; }
template<class T,typename std::enable_if<std::is_constructible<Tag,T>::value,int>::type=0>
int choose() { return 23; }
int main(){return choose<std::string>()+choose<Tag>();}
