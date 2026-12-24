// SPDX-License-Identifier: Apache-2.0
#pragma once
struct Prefix { int marker; Prefix() : marker(91) {} };
struct SessionError { int code; explicit SessionError(int value) : code(value) {} };
struct SessionFailure : Prefix, SessionError {
    explicit SessionFailure(int value) : Prefix(), SessionError(value) {}
};
void construct_pending_session();
void process_owned_record();
int incomplete_session_destructors();
