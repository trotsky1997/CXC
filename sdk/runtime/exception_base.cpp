// SPDX-License-Identifier: Apache-2.0
// Standard exception ABI leaves. These classes contain no data members; the
// declarations match the bundled GNU exception/new/typeinfo headers' virtual ABI.
// Keeping this translation unit independent of those headers supports the
// runtime package's nostdinc build.
#include "include/cx/native_exception_base.hpp"
namespace std {
exception::~exception()noexcept=default;
const char* exception::what()const noexcept{return "std::exception";}
#if defined(CX_NATIVE_SELECTED_FUNCTIONAL)
bad_function_call::~bad_function_call() noexcept=default;
const char* bad_function_call::what()const noexcept{return "std::bad_function_call";}
#else
class bad_exception:public exception {public:~bad_exception()noexcept override;const char* what()const noexcept override;};
bad_exception::~bad_exception()noexcept=default;
const char* bad_exception::what()const noexcept{return "std::bad_exception";}
class bad_cast:public exception {public:~bad_cast()noexcept override;const char* what()const noexcept override;};
bad_cast::~bad_cast()noexcept=default;
const char* bad_cast::what()const noexcept{return "std::bad_cast";}
class bad_typeid:public exception {public:~bad_typeid()noexcept override;const char* what()const noexcept override;};
bad_typeid::~bad_typeid()noexcept=default;
const char* bad_typeid::what()const noexcept{return "std::bad_typeid";}
class bad_alloc:public exception {public:~bad_alloc()noexcept override;const char* what()const noexcept override;};
bad_alloc::~bad_alloc()noexcept=default;
const char* bad_alloc::what()const noexcept{return "std::bad_alloc";}
class bad_array_new_length:public bad_alloc {public:~bad_array_new_length()noexcept override;const char* what()const noexcept override;};
bad_array_new_length::~bad_array_new_length()noexcept=default;
const char* bad_array_new_length::what()const noexcept{return "std::bad_array_new_length";}
#endif
}
