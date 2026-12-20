#include <meta>
#include <array>
#include <string_view>
struct Data { int code; long count; };
constexpr auto fields=std::define_static_array(std::meta::nonstatic_data_members_of(^^Data,std::meta::access_context::current()));
static_assert(std::meta::identifier_of(fields[0])=="code");
constexpr int sum(Data row){int n=0; template for (constexpr auto member : fields) n+=row.[:member:]; return n;}
static_assert(sum({1,2})==3);int main(){return sum({19,23})!=42;}
