#include "bridge.hpp"
#include <cstring>
#include <cstddef>

static_assert(noexcept(std::runtime_error(cx::rt::declval<const std::runtime_error&>())));
static_assert(noexcept(cx::rt::declval<std::runtime_error&>()=cx::rt::declval<const std::runtime_error&>()));
static_assert(noexcept(std::logic_error(cx::rt::declval<const std::logic_error&>())));
static_assert(noexcept(cx::rt::declval<std::logic_error&>()=cx::rt::declval<const std::logic_error&>()));
static_assert(noexcept(std::length_error(cx::rt::declval<const std::length_error&>())));
static_assert(noexcept(cx::rt::declval<std::length_error&>()=cx::rt::declval<const std::length_error&>()));
static_assert(noexcept(std::invalid_argument(cx::rt::declval<const std::invalid_argument&>())));
static_assert(noexcept(cx::rt::declval<std::invalid_argument&>()=cx::rt::declval<const std::invalid_argument&>()));
bool equal(const std::exception& e,const char* s)noexcept{return std::strcmp(e.what(),s)==0;}
int main(){
    std::runtime_error saved("initial");
    {
        char source[]={'m','u','t','a','b','l','e','\0'};
        std::runtime_error original(source);
        source[0]='X';
        if(!equal(original,"mutable"))return 1;
        std::runtime_error copy(original);
        if(copy.what()!=original.what()||!equal(copy,"mutable"))return 2;
        saved=copy;copy=copy;
        if(saved.what()!=copy.what()||!equal(saved,"mutable"))return 3;
    }
    if(!equal(saved,"mutable"))return 4;
    std::string text("counted\0tail",12);
    std::logic_error from_string(text);
    text[0]='X';
    if(!equal(from_string,"counted")||from_string.what()[8]!='t'||from_string.what()[12]!='\0')return 5;
    std::logic_error empty("");
    if(empty.what()[0]!='\0')return 6;
    empty=from_string;
    if(empty.what()!=from_string.what())return 7;
    std::length_error length("size limit");
    std::length_error length_copy(length);
    if(length_copy.what()!=length.what()||!equal(length_copy,"size limit"))return 8;
    std::invalid_argument invalid("not valid");
    std::invalid_argument invalid_copy("old");
    invalid_copy=invalid;
    if(invalid_copy.what()!=invalid.what()||!equal(invalid_copy,"not valid"))return 9;
    int catches=0;
    try{throw_runtime(std::string("runtime caught"));}
    catch(const std::runtime_error& e){if(!equal(e,"runtime caught"))return 10;++catches;}
    catch(...){return 11;}
    try{throw_length();}
    catch(const std::length_error& e){if(!equal(e,"length limit"))return 12;++catches;}
    catch(...){return 13;}
    try{throw_invalid();}
    catch(const std::logic_error& e){if(!equal(e,"invalid parameter"))return 14;++catches;}
    catch(...){return 15;}
    try{throw_semantic();}
    catch(const std::exception& e){if(!equal(e,"semantic diagnostic"))return 16;++catches;}
    catch(...){return 17;}
    try{
        // Exact impossible owned-message extent: reject before reading text.
        cx::rt::native_exception_detail::message_owner impossible("x",static_cast<std::size_t>(-1));
        return 18;
    }catch(const std::bad_alloc&){++catches;}catch(...){return 19;}
    if(catches!=5)return 20;
    return 42;
}
