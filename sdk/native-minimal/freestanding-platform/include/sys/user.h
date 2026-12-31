// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__) || !defined(__CX_NATIVE_SYSTEM_ABI__)
#error "requires explicit Native Linux x86-64 system ABI"
#endif
struct user_regs_struct {
    unsigned long long r15,r14,r13,r12,rbp,rbx,r11,r10,r9,r8,rax,rcx,rdx,rsi,rdi,orig_rax;
    unsigned long long rip,cs,eflags,rsp,ss,fs_base,gs_base,ds,es,fs,gs;
};
static_assert(sizeof(user_regs_struct)==216 && __builtin_offsetof(user_regs_struct,rip)==128);
