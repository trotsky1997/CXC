// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include "../../../../sdk/runtime/include/cx/native_shared_ptr.hpp"

// Model exact vendor output adapter: abstract CharType writer interface,
// actual concrete string output via borrowed owner. An additional
// polymorphic prefix makes the derived->protocol adjustment nonzero.
struct Protocol {
    virtual void write_character(char)=0;
    virtual void write_characters(const char*,std::size_t)=0;
    virtual int stable_value()const noexcept=0;
    virtual ~Protocol() noexcept=default;
};
struct Prefix {
    int marker=17;
    virtual ~Prefix() noexcept=default;
};
struct Counts {
    unsigned attempted=0;
    unsigned created=0;
    unsigned destroyed=0;
};
struct Adapter : Prefix,Protocol {
    std::string& output;
    Counts& counts;
    Adapter(std::string& text,Counts& log,bool fail) : output(text),counts(log) {
        ++counts.attempted;
        if(fail)throw 19;
        ++counts.created;
    }
    ~Adapter()noexcept override { __atomic_fetch_add(&counts.destroyed,1u,__ATOMIC_RELAXED); }
    void write_character(char c) override {output.push_back(c);}
    void write_characters(const char* s,std::size_t n) override {output.append(s,n);}
    int stable_value()const noexcept override {return marker+25;}
};
