// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/stdexcept.hpp requires the freestanding SDK"
#endif
#ifndef _GLIBCXX_STDEXCEPT
#define _GLIBCXX_STDEXCEPT 1
#endif
#include "string.hpp"
#include "memory.hpp"
#include <exception>

namespace cx::detail::exceptions {
class message {
    std::shared_ptr<const std::string> text_;
public:
    explicit message(const std::string& text):text_(std::make_shared<std::string>(text)){}
    explicit message(const char* text):text_(std::make_shared<std::string>(text)){}
    message(const message&)noexcept=default;
    message& operator=(const message&)noexcept=default;
    const char* what()const noexcept{return text_->c_str();}
};
}
namespace std {
class logic_error:public exception {
    cx::detail::exceptions::message text_;
public:
    explicit logic_error(const string& text):text_(text){}
    explicit logic_error(const char* text):text_(text){}
    logic_error(const logic_error&)noexcept=default;
    logic_error& operator=(const logic_error&)noexcept=default;
    const char* what()const noexcept override{return text_.what();}
};
class runtime_error:public exception {
    cx::detail::exceptions::message text_;
public:
    explicit runtime_error(const string& text):text_(text){}
    explicit runtime_error(const char* text):text_(text){}
    runtime_error(const runtime_error&)noexcept=default;
    runtime_error& operator=(const runtime_error&)noexcept=default;
    const char* what()const noexcept override{return text_.what();}
};
class domain_error:public logic_error {public:using logic_error::logic_error;};
class invalid_argument:public logic_error {public:using logic_error::logic_error;};
class length_error:public logic_error {public:using logic_error::logic_error;};
class out_of_range:public logic_error {public:using logic_error::logic_error;};
class range_error:public runtime_error {public:using runtime_error::runtime_error;};
class overflow_error:public runtime_error {public:using runtime_error::runtime_error;};
class underflow_error:public runtime_error {public:using runtime_error::runtime_error;};
}
