// SPDX-License-Identifier: Apache-2.0
#pragma once
// Shared declaration of the actual existing out-of-line Native exception
// ABI leaves. Not the complete <exception> library or exception_ptr API.
namespace std {
class exception {
public:
    exception() noexcept=default;
    virtual ~exception() noexcept;
    virtual const char* what()const noexcept;
};
class bad_function_call : public exception {
public:
    bad_function_call() noexcept=default;
    ~bad_function_call() noexcept override;
    const char* what()const noexcept override;
};
}
