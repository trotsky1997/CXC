// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cx::rt {
// Interpret the Linux waitpid status word, never a waitpid syscall result.
// WIFEXITED, WIFSIGNALED, signal core-bit and stopped/continued semantics.
static inline int decode_linux_wait_status(int status) noexcept {
    const int signal = status & 127;
    if (signal == 0) return (status >> 8) & 255;
    if (signal == 127) return 2;
    return 128 + signal;
}
}
