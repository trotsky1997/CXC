// SPDX-License-Identifier: Apache-2.0
#include <cx/native_allocator.hpp>
#include <string>
#include <vector>

struct Later;
using Incomplete=std::allocator_traits<std::allocator<Later>>;
static_assert(cx::rt::is_same<Incomplete::pointer,Later*>::value);
static_assert(cx::rt::is_same<Incomplete::const_pointer,const Later*>::value);
static_assert(cx::rt::is_same<Incomplete::rebind_alloc<unsigned char>,std::allocator<unsigned char>>::value);
static_assert(cx::rt::is_same<Incomplete::rebind_traits<char>::pointer,char*>::value);
struct Later { int value; };
struct Counts { int constructed=0;int destroyed=0;int attempted=0; };
struct alignas(16) Item {
    Counts* counts;int value;
    Item(Counts& c,int n) : counts(&c),value(n) {
        ++c.attempted;
        if(n<0) throw n;
        ++c.constructed;
    }
    ~Item() noexcept { ++counts->destroyed; }
};
using A=std::allocator<Item>;
using Traits=std::allocator_traits<A>;
static_assert(cx::rt::is_same<Traits::pointer,Item*>::value);
static_assert(Traits::is_always_equal::value);
static_assert(Traits::propagate_on_container_move_assignment::value);

int main() {
    A allocator;
    std::allocator<unsigned char> bytes_allocator(allocator);
    if (!(allocator==bytes_allocator) || allocator!=bytes_allocator) return 1;
    if (Traits::max_size(allocator)!=static_cast<std::size_t>(-1)/sizeof(Item)) return 2;
    Counts counts;
    Item* p=Traits::allocate(allocator,2);
    if (!p || reinterpret_cast<__UINTPTR_TYPE__>(p)%16) return 3;
    Traits::construct(allocator,p,counts,19);
    Traits::construct(allocator,p+1,counts,23);
    if (p[0].value+p[1].value!=42 || counts.constructed!=2 || counts.destroyed!=0) return 4;
    Traits::destroy(allocator,p+1);
    Traits::destroy(allocator,p);
    Traits::deallocate(allocator,p,2);
    if(counts.destroyed!=2) return 5;

    // Real construction failure leaves raw storage owned by the caller.
    // Deallocate only after actual throw; no fabricated destructor call.
    Item* raw=Traits::allocate(allocator,1);
    bool caught=false;
    try { Traits::construct(allocator,raw,counts,-7); }
    catch(int n) { if(n!=-7)return 6; caught=true; }
    if(!caught || counts.attempted!=3 || counts.constructed!=2 || counts.destroyed!=2) return 7;
    Traits::deallocate(allocator,raw,1);
    bool length=false;
    try { (void)Traits::allocate(allocator,Traits::max_size(allocator)+1); }
    catch(const std::bad_array_new_length&) { length=true; }
    if(!length) return 8;
    bool exhausted=false;
    try { (void)bytes_allocator.allocate(static_cast<std::size_t>(-1)); }
    catch(const std::bad_array_new_length&) { return 12; }
    catch(const std::bad_alloc&) { exhausted=true; }
    if(!exhausted)return 13;

    // Existing selected owner public allocators now name the same actual
    // typed provider. Their internal fallible owners keep their semantics.
    std::string value("own");
    auto chars=value.get_allocator();
    using C=std::allocator_traits<decltype(chars)>;
    auto* c=C::allocate(chars,2);
    C::construct(chars,c,'a');C::construct(chars,c+1,'b');
    if(c[0]!='a'||c[1]!='b'||value!="own")return 9;
    C::destroy(chars,c+1);C::destroy(chars,c);
    C::deallocate(chars,c,2);
    std::vector<std::size_t> vec{0,42};
    auto elements=vec.get_allocator();
    using E=std::allocator_traits<decltype(elements)>;
    auto* element=E::allocate(elements,1);
    E::construct(elements,element,static_cast<std::size_t>(19));
    if(*element!=19||vec.size()!=2||vec[1]!=42)return 10;
    E::destroy(elements,element);E::deallocate(elements,element,1);
    // The prior affected finite vector fixture directly allocated two
    // uninitialized string slots. Here also start and end their real
    // nontrivial lifetimes through the new raw allocator_traits.
    std::vector<std::string> strings{"alpha","beta"};
    auto string_allocator=strings.get_allocator();
    using S=std::allocator_traits<decltype(string_allocator)>;
    auto* uninitialized=S::allocate(string_allocator,2);
    S::construct(string_allocator,uninitialized,strings[0]);
    S::construct(string_allocator,uninitialized+1,"gamma");
    if(uninitialized[0]!="alpha"||uninitialized[1]!="gamma"||
       uninitialized[0].data()==strings[0].data()||strings.size()!=2)return 14;
    S::destroy(string_allocator,uninitialized+1);
    S::destroy(string_allocator,uninitialized);
    S::deallocate(string_allocator,uninitialized,2);

    Incomplete::allocator_type later;
    auto* l=Incomplete::allocate(later,1);
    Incomplete::construct(later,l,Later{42});
    if(l->value!=42)return 11;
    Incomplete::destroy(later,l);Incomplete::deallocate(later,l,1);
    return 42;
}
