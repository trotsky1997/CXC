// SPDX-License-Identifier: Apache-2.0
#include "bridge.hpp"
#include <cx/error_text.hpp>
#include <cerrno>
#include <cstring>
static_assert(std::is_error_condition_enum_v<std::errc> && !std::is_error_code_enum_v<std::errc>);
static_assert(noexcept(std::system_error(cx::rt::declval<const std::system_error&>())));
static_assert(noexcept(cx::rt::declval<std::system_error&>()=cx::rt::declval<const std::system_error&>()));
class custom final:public std::error_category {
public:
    const char* name()const noexcept override{return "custom";}
    std::string message(int value)const override {
        if(value==91)throw std::bad_alloc{};
        std::string result;
        if(!cx::rt::native_char_string_access::try_copy_c_string(result,"custom error"))throw std::bad_alloc{};
        return result;
    }
};
int main(){
    errno=EPERM;
    const auto& sys=std::system_category();const auto& gen=std::generic_category();
    if(&sys!=other_system()||&gen!=other_generic()||&sys==&gen||
       std::strcmp(sys.name(),"system")||std::strcmp(gen.name(),"generic"))return 1;
    std::error_code ec;std::error_condition cond;
    if(ec||cond||&ec.category()!=&sys||&cond.category()!=&gen||
       ec.default_error_condition()!=cond)return 2;
    int mapped=0;
    const int codes[]={0,CX_EPERM,CX_ENOENT,CX_EINTR,CX_EIO,CX_EBADF,CX_EAGAIN,CX_ENOMEM,CX_EACCES,CX_EBUSY,CX_EEXIST,CX_EXDEV,CX_ENODEV,CX_ENOTDIR,CX_EISDIR,CX_EINVAL,CX_ENFILE,CX_EMFILE,CX_EFBIG,CX_ENOSPC,CX_ESPIPE,CX_EROFS,CX_EMLINK,CX_EPIPE,CX_EDOM,CX_ERANGE,CX_EDEADLK,CX_ENAMETOOLONG,CX_ENOLCK,CX_ENOSYS,CX_ENOTEMPTY,CX_ELOOP,CX_EOVERFLOW,CX_EILSEQ,CX_ECANCELED};
    for(int code:codes){
        std::error_code system(code,sys);
        std::error_condition generic(code,gen);
        if(system.default_error_condition()!=generic||!(system==generic)||
           system.message()!=cx_strerror(code)||generic.message()!=cx_strerror(code))return 3;
        ++mapped;
    }
    if(mapped!=35||errno!=EPERM)return 4;
    ec.assign(ENOENT,sys);cond=std::errc::no_such_file_or_directory;
    if(!(ec==cond)||ec==std::make_error_code(std::errc::no_such_file_or_directory)||
       ec.value()!=ENOENT||!ec||!cond)return 5;
    std::error_code unknown(4097,sys);
    if(unknown.default_error_condition()!=std::error_condition(4097,sys)||
       unknown==std::error_condition(4097,gen)||unknown.message()!="Unknown error")return 6;
    custom first,second;
    if(first==second||std::error_code(7,first)==std::error_code(7,second)||
       !(std::error_code(7,first)==std::error_condition(7,first))||
       std::error_code(7,first).message()!="custom error")return 7;
    const auto category_order=sys<=>gen;
    if(category_order==0||!((category_order<0&&gen>sys)||(category_order>0&&gen<sys))||
       !(std::error_code(1,sys)<std::error_code(2,sys))||
       !(std::error_condition(1,gen)<std::error_condition(2,gen)))return 8;
    std::system_error saved(ec);
    {
        std::string prefix("manifest");
        std::system_error original(ec,prefix);
        prefix[0]='X';
        if(original.code()!=ec||std::string(original.what()).find("manifest: ")!=0||
           std::string(original.what()).find(ec.message())==std::string::npos)return 9;
        std::system_error copy(original);saved=copy;
        if(copy.what()!=original.what()||saved.what()!=copy.what())return 10;
    }
    if(saved.code()!=ec||std::string(saved.what()).find("manifest: ")!=0)return 11;
    try{throw_system(ec,std::string("cwd"));}
    catch(const std::system_error& err){if(err.code()!=ec||std::string(err.what()).find("cwd: ")!=0)return 12;}
    catch(...){return 13;}
    try{std::system_error rejected(std::error_code(91,first),"failure");return 14;}
    catch(const std::bad_alloc&){}catch(...){return 15;}
    std::string stable("old");
    if(cx::rt::native_char_string_access::try_append_bytes(stable,"x",static_cast<std::size_t>(-1))||
       stable!="old"||errno!=EPERM)return 16;
    ec.clear();cond.clear();
    if(ec||cond||&ec.category()!=&sys||&cond.category()!=&gen)return 17;
    return 42;
}
