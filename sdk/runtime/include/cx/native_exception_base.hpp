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
// Existing generic ABI leaves; selected memory material defines these
// two out-of-line without duplicating the selected exception base.
class bad_alloc : public exception {
public:
    bad_alloc() noexcept=default;
    ~bad_alloc() noexcept override;
    const char* what()const noexcept override;
};
class bad_array_new_length : public bad_alloc {
public:
    bad_array_new_length() noexcept=default;
    ~bad_array_new_length() noexcept override;
    const char* what()const noexcept override;
};
}
