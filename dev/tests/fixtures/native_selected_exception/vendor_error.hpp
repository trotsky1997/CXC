// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <exception>
#include <stdexcept>

// Actual original vendor dependency shape: derived std::exception,
// immutable id, owned std::runtime_error and virtual what forwarding.
// This is an independent concrete witness, not copied vendor JSON.
class VendorError:public std::exception {
public:
    const int id;
    const char* what()const noexcept override;
protected:
    VendorError(int identity,const char* message);
private:
    std::runtime_error message_;
};
class ParseError:public VendorError {
public:
    ParseError(int identity,const char* message):VendorError(identity,message){}
};
extern int unwound;
[[noreturn]] void raise_new(int id,const char* message);
[[noreturn]] void raise_copy(const ParseError& error);
