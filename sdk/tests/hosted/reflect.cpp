#include <meta>
struct A { int foo, bar; }; static_assert(std::meta::nonstatic_data_members_of(^^A,std::meta::access_context::current()).size()==2);
