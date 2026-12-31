// SPDX-License-Identifier: Apache-2.0
// This exact selected provider contract derives from the real linked worker
// and TLS, wait queue and deadline objects, not a generic TLS/COMDAT exception. Ordinary runtime only.
namespace driver {
bool validate_native_sdk_worker_archive(const std::vector<uint8_t>& bytes,
                                         uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why){error="native freestanding worker archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=4||members[0].name!="worker.obj"||members[1].name!="tls.obj"||
       members[2].name!="condition.obj"||members[3].name!="timer.obj")
        return reject("requires exact worker, TLS, condition and timer members in order");
    using native::object::Relocation;
    struct Sym {std::string_view name; SymbolType type; Binding binding; Visibility vis;
        SectionKind kind; uint64_t value,size; bool undefined;};
    struct Site {uint64_t offset;uint32_t type;std::string_view name;int addend;};
    const std::vector<Sym> worker_symbols={
        {"_ZN12_GLOBAL__N_13runEPNS_6WorkerE",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x0,202,false},
        {"_ZN12_GLOBAL__N_15startEPNS_6WorkerEm",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0xf0,347,false},
        {"_ZN12_GLOBAL__N_17reclaimEPNS_6WorkerE",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x250,81,false},
        {"@cppgm_call_terminate",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x5c0,16,false},
        {"_ZN12_GLOBAL__N_16kernelElllllll",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x5d0,106,false},
        {"",SymbolType::None,Binding::Local,Visibility::Default,SectionKind::Text,0x681,0,false},
        {"cxcrt_thread_entry",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0xd0,11,false},
        {"cxcrt_thread_complete",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0xe0,13,false},
        {"cxcrt_thread_id",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x2b0,45,false},
        {"cxcrt_thread_yield",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x2e0,43,false},
        {"cxcrt_launch",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x310,256,false},
        {"cxcrt_join",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x410,188,false},
        {"cxcrt_hardware_concurrency",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x4d0,239,false},
        {"__cppgm_eh_top",SymbolType::Tls,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_eh_catch",SymbolType::None,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_eh_payload",SymbolType::Tls,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_make_tls",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_stack_bounds",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_clone",SymbolType::Function,Binding::Global,Visibility::Hidden,SectionKind::Text,0x63a,72,false},
        {"cxcrt_free_tls",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_allocate",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_worker_reserve",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_deallocate",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_worker_release",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cxa_begin_catch",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"_ZSt9terminatev",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_finish_thread",SymbolType::None,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true}};
    const std::vector<Site> worker_sites={
        {0x15,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x48,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x70,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x7c,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x8a,native::object::R_X86_64_PLT32,"__cppgm_eh_catch",-4},
        {0x93,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0xae,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0xb7,native::object::R_X86_64_TPOFF32,"__cppgm_eh_payload",0},
        {0xc4,native::object::R_X86_64_PLT32,"@cppgm_call_terminate",-4},
        {0xd5,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_13runEPNS_6WorkerE",-4},
        {0x17f,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x1c3,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x1d8,native::object::R_X86_64_PLT32,"cxcrt_make_tls",-4},
        {0x209,native::object::R_X86_64_PLT32,"cxcrt_stack_bounds",-4},
        {0x228,native::object::R_X86_64_PLT32,"cxcrt_clone",-4},
        {0x261,native::object::R_X86_64_PLT32,"cxcrt_free_tls",-4},
        {0x28d,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x2d1,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x301,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x35a,native::object::R_X86_64_PLT32,"cxcrt_allocate",-4},
        {0x3ab,native::object::R_X86_64_PLT32,"__cppgm_worker_reserve",-4},
        {0x3bb,native::object::R_X86_64_PLT32,"cxcrt_deallocate",-4},
        {0x3d7,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_15startEPNS_6WorkerEm",-4},
        {0x3ea,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_17reclaimEPNS_6WorkerE",-4},
        {0x3fa,native::object::R_X86_64_PLT32,"__cppgm_worker_release",-4},
        {0x403,native::object::R_X86_64_PLT32,"cxcrt_deallocate",-4},
        {0x429,native::object::R_X86_64_PLT32,"cxcrt_thread_id",-4},
        {0x472,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x4af,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_17reclaimEPNS_6WorkerE",-4},
        {0x4b8,native::object::R_X86_64_PLT32,"__cppgm_worker_release",-4},
        {0x4c0,native::object::R_X86_64_PLT32,"cxcrt_deallocate",-4},
        {0x500,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x5c5,native::object::R_X86_64_PLT32,"__cxa_begin_catch",-4},
        {0x5ca,native::object::R_X86_64_PLT32,"_ZSt9terminatev",-4},
        {0x664,native::object::R_X86_64_PLT32,"cxcrt_thread_entry",-4},
        {0x669,native::object::R_X86_64_PLT32,"__cppgm_finish_thread",-4},
        {0x672,native::object::R_X86_64_PLT32,"cxcrt_thread_complete",-4}};
    const std::vector<Sym> tls_symbols={
        {"@cx__native__thread_abi__Control__Control__aggregate",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x1d0,21,false},
        {"_ZN12_GLOBAL__N_114max_static_tlsE",SymbolType::Object,Binding::Local,Visibility::Default,SectionKind::Rodata,0x0,8,false},
        {"cxcrt_make_tls",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x0,318,false},
        {"cxcrt_free_tls",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x140,70,false},
        {"cxcrt_stack_bounds",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x190,59,false},
        {"_ZN2cx6native10thread_abi11self_offsetE",SymbolType::Object,Binding::Weak,Visibility::Default,SectionKind::Rodata,0x0,4,false},
        {"_ZN2cx6native10thread_abi14storage_offsetE",SymbolType::Object,Binding::Weak,Visibility::Default,SectionKind::Rodata,0x0,4,false},
        {"_ZN2cx6native10thread_abi12floor_offsetE",SymbolType::Object,Binding::Weak,Visibility::Default,SectionKind::Rodata,0x0,4,false},
        {"_ZN2cx6native10thread_abi14ceiling_offsetE",SymbolType::Object,Binding::Weak,Visibility::Default,SectionKind::Rodata,0x0,4,false},
        {"__cppgm_tls_template_start",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_tls_template_end",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_tls_block_start",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_tls_thread_pointer",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_tls_template_alignment",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_allocate",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"memset",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cppgm_builtin_memcpy",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_deallocate",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true}};
    const std::vector<Site> tls_sites={
        {0xc,native::object::R_X86_64_PC32,"__cppgm_tls_template_start",-4},
        {0x13,native::object::R_X86_64_PC32,"__cppgm_tls_template_end",-4},
        {0x1a,native::object::R_X86_64_PC32,"__cppgm_tls_block_start",-4},
        {0x21,native::object::R_X86_64_PC32,"__cppgm_tls_thread_pointer",-4},
        {0x28,native::object::R_X86_64_PC32,"__cppgm_tls_template_alignment",-4},
        {0xd2,native::object::R_X86_64_PLT32,"cxcrt_allocate",-4},
        {0xf0,native::object::R_X86_64_PLT32,"memset",-4},
        {0x102,native::object::R_X86_64_PC32,"__cppgm_tls_template_start",-4},
        {0x10b,native::object::R_X86_64_PLT32,"cppgm_builtin_memcpy",-4},
        {0x134,native::object::R_X86_64_PLT32,"@cx__native__thread_abi__Control__Control__aggregate",-4},
        {0x180,native::object::R_X86_64_PLT32,"cxcrt_deallocate",-4}};
    const std::map<std::string_view,uint32_t> offsets={
        {"_ZN2cx6native10thread_abi11self_offsetE",0},
        {"_ZN2cx6native10thread_abi14storage_offsetE",8},
        {"_ZN2cx6native10thread_abi12floor_offsetE",16},
        {"_ZN2cx6native10thread_abi14ceiling_offsetE",24}};
    const std::vector<Sym> condition_symbols={
        {"_ZN2cx6detail12_GLOBAL__N_18gate_forERKNS0_10wait_queueE",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x0,31,false},
        {"_ZN2cx6detail12_GLOBAL__N_16cancelERNS0_9wait_nodeE",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x20,369,false},
        {"_ZN2cx6detail12_GLOBAL__N_16detachERNS0_10wait_queueEb",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x1a0,378,false},
        {"@cppgm_call_terminate",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x660,16,false},
        {"_ZN2cx6detail12_GLOBAL__N_111queue_guardC1ERh",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x670,30,false},
        {"_ZN2cx6detail12_GLOBAL__N_111queue_guardD1Ev",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x690,12,false},
        {"_ZN2cx6detail12_GLOBAL__N_15gatesE",SymbolType::Object,Binding::Local,Visibility::Default,SectionKind::Bss,0x0,2048,false},
        {"_ZN2cx6detail12_GLOBAL__N_111queue_guardC2ERh",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x670,30,false},
        {"_ZN2cx6detail12_GLOBAL__N_111queue_guardD2Ev",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x690,12,false},
        {"_ZN2cx6detail7enqueueERNS0_10wait_queueERNS0_9wait_nodeEPKv",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x320,363,false},
        {"_ZN2cx6detail4parkERNS0_9wait_nodeENS0_10wait_timerE",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x490,341,false},
        {"_ZN2cx6detail6notifyERNS0_10wait_queueEb",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x5f0,100,false},
        {"__cppgm_eh_top",SymbolType::Tls,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_eh_catch",SymbolType::None,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_eh_payload",SymbolType::Tls,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_wait32",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_wake32",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cxa_begin_catch",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"_ZSt9terminatev",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true}};
    const std::vector<Site> condition_sites={
        {0x7,native::object::R_X86_64_PC32,"_ZN2cx6detail12_GLOBAL__N_15gatesE",-4},
        {0x38,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x6b,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x7c,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_111queue_guardC1ERh",-4},
        {0x9c,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0xa8,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0xba,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_111queue_guardD1Ev",-4},
        {0x14f,native::object::R_X86_64_PLT32,"__cppgm_eh_catch",-4},
        {0x158,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x173,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x17c,native::object::R_X86_64_TPOFF32,"__cppgm_eh_payload",0},
        {0x189,native::object::R_X86_64_PLT32,"@cppgm_call_terminate",-4},
        {0x1bd,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x1f0,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x1fd,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_18gate_forERKNS0_10wait_queueE",-4},
        {0x208,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_111queue_guardC1ERh",-4},
        {0x2b0,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_111queue_guardD1Ev",-4},
        {0x2b9,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2c5,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2d7,native::object::R_X86_64_PLT32,"__cppgm_eh_catch",-4},
        {0x2e0,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2fb,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x304,native::object::R_X86_64_TPOFF32,"__cppgm_eh_payload",0},
        {0x311,native::object::R_X86_64_PLT32,"@cppgm_call_terminate",-4},
        {0x340,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x373,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x37c,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_18gate_forERKNS0_10wait_queueE",-4},
        {0x395,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_111queue_guardC1ERh",-4},
        {0x3bc,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x3c8,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x3da,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_111queue_guardD1Ev",-4},
        {0x449,native::object::R_X86_64_PLT32,"__cppgm_eh_catch",-4},
        {0x452,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x46d,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x476,native::object::R_X86_64_TPOFF32,"__cppgm_eh_payload",0},
        {0x483,native::object::R_X86_64_PLT32,"@cppgm_call_terminate",-4},
        {0x4b0,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x4e3,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x532,native::object::R_X86_64_PLT32,"cxcrt_wait32",-4},
        {0x559,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_16cancelERNS0_9wait_nodeE",-4},
        {0x566,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x572,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x58b,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x597,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x5a5,native::object::R_X86_64_PLT32,"__cppgm_eh_catch",-4},
        {0x5ae,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x5c9,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x5d2,native::object::R_X86_64_TPOFF32,"__cppgm_eh_payload",0},
        {0x5df,native::object::R_X86_64_PLT32,"@cppgm_call_terminate",-4},
        {0x5f9,native::object::R_X86_64_PLT32,"_ZN2cx6detail12_GLOBAL__N_16detachERNS0_10wait_queueEb",-4},
        {0x638,native::object::R_X86_64_PLT32,"cxcrt_wake32",-4},
        {0x665,native::object::R_X86_64_PLT32,"__cxa_begin_catch",-4},
        {0x66a,native::object::R_X86_64_PLT32,"_ZSt9terminatev",-4}};
    const std::vector<Sym> condition_time_symbols={
        {"_ZN12_GLOBAL__N_16kernelElllllll",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x250,106,false},
        {"_ZN2cx6detail12_GLOBAL__N_17billionE",SymbolType::Object,Binding::Local,Visibility::Default,SectionKind::Rodata,0x0,8,false},
        {"_ZN2cx6detail12monotonic_nsEv",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x0,359,false},
        {"_ZN2cx6detail12timed_wait32EPKjjy",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x170,221,false}};
    const std::vector<Site> condition_time_sites={
        {0x3d,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x187,native::object::R_X86_64_PLT32,"_ZN2cx6detail12monotonic_nsEv",-4},
        {0x203,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x239,native::object::R_X86_64_PLT32,"_ZN2cx6detail12monotonic_nsEv",-4}};
    const std::array<uint64_t,4> text_bytes={0x682,0x1e5,0x69c,0x2ba};
    std::map<std::string,size_t> definitions;
    for(size_t i=0;i<members.size();++i) {
        const auto& member=members[i];
        if(!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)
            return reject("invalid member extent");
        ObjectFile object;object.path=member.name;const auto first=bytes.begin()+member.offset;
        if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))return reject(why);
        if(object.architecture!=target_model::Architecture::X86_64)return reject("expected x86-64 ELF object");
        native::link::LinkInputValidationStats checked;
        if(!native::link::validate_x86_link_input(object,checked,why))return reject(why);
        const auto& expected=i==0?worker_symbols:i==1?tls_symbols:i==2?condition_symbols:condition_time_symbols;
        const auto& sites=i==0?worker_sites:i==1?tls_sites:i==2?condition_sites:condition_time_sites;
        if(object.symbols.size()!=expected.size()+1||object.groups.size()!=(i==1?4u:0u))
            return reject("unexpected symbol or immutable group count");
        std::set<std::string_view> seen;
        for(uint32_t n=1;n<object.symbols.size();++n) {
            const auto& sym=object.symbols[n];const std::string_view name=object.symbol_name(n);
            const auto want=std::find_if(expected.begin(),expected.end(),[&](const Sym& a){return a.name==name;});
            if(want==expected.end()||!seen.insert(name).second||sym.type!=want->type||
               sym.binding!=want->binding||sym.visibility!=want->vis||sym.value!=want->value||sym.size!=want->size||
               (sym.section==native::object::kUndefinedSection)!=want->undefined)
                return reject("unexpected symbol identity/type/extent "+std::string(name));
            if(want->undefined)continue;
            if(sym.section>=object.sections.size())return reject("unbounded defined symbol");
            const auto& section=object.sections[sym.section];
            if(section.kind!=want->kind||sym.value>section.size||sym.size>section.size-sym.value)
                return reject("unexpected defined symbol section");
            if(sym.binding!=Binding::Local&&!definitions.emplace(std::string(name),i).second)
                return reject("duplicate provider identity");
            if(sym.binding==Binding::Weak) {
                const auto offset=offsets.find(name);
                if(i!=1||offset==offsets.end()||section.group>=object.groups.size()||section.size!=4||section.align!=4||
                   section.bytes!=std::vector<uint8_t>{static_cast<uint8_t>(offset->second),0,0,0}||
                   !section.relocations.empty())return reject("unexpected immutable control offset bytes");
                const auto& group=object.groups[section.group];
                if(group.signature!=n||group.sections.size()!=1||group.sections[0]!=sym.section)
                    return reject("unexpected immutable control offset group");
            } else if(section.group!=native::object::kNoGroup)return reject("unexpected grouped non-offset symbol");
        }
        if(seen.size()!=expected.size())return reject("missing exact provider symbol");
        unsigned text=0,rodata=0,grouped=0,waiting=0;
        for(const auto& section:object.sections) {
            if(section.kind==SectionKind::Text) {
                if(++text!=1||section.group!=native::object::kNoGroup||section.align!=16||
                   section.size!=text_bytes[i]||section.bytes.size()!=section.size||
                   section.relocations.size()!=sites.size())return reject("unexpected member text shape");
                std::set<uint64_t> matched;
                for(const Relocation& rel:section.relocations) {
                    const auto want=std::find_if(sites.begin(),sites.end(),[&](const Site& a){return a.offset==rel.offset;});
                    if(want==sites.end()||!matched.insert(rel.offset).second||rel.symbol>=object.symbols.size()||
                       rel.type!=want->type||rel.addend!=want->addend||object.symbol_name(rel.symbol)!=want->name||
                       rel.offset<1||rel.offset>section.bytes.size()||section.bytes.size()-rel.offset<4)
                        return reject("unexpected worker relocation identity/type/addend/site");
                    const auto at=static_cast<size_t>(rel.offset);const auto& b=section.bytes;
                    if(b[at]||b[at+1]||b[at+2]||b[at+3])return reject("unexpected relocation placeholder");
                    if(rel.type==native::object::R_X86_64_TPOFF32) {
                        if(want->name=="__cppgm_eh_top") {
                            if(!selected_eh_top_site(object,section,rel))return reject("unexpected worker EH top encoding");
                        } else if((i!=0&&i!=2)||want->name!="__cppgm_eh_payload"||at<5||!std::equal(b.begin()+at-5,b.begin()+at,
                                   std::array<uint8_t,5>{0x64,0x4c,0x8b,0x04,0x25}.begin()))
                            return reject("unexpected worker EH payload encoding");
                    } else if(rel.type==native::object::R_X86_64_PLT32) {
                        if(b[at-1]!=0xe8)return reject("unexpected worker direct call encoding");
                    } else if(rel.type==native::object::R_X86_64_PC32) {
                        if((i!=1&&i!=2)||at<3||b[at-2]!=0x8d||(b[at-1]&0xc7)!=5||
                           (b[at-3]!=0x48&&b[at-3]!=0x4c))return reject("unexpected worker address encoding");
                    } else return reject("unexpected relocation kind");
                }
            } else if(section.kind==SectionKind::Rodata) {
                if(i==3) {
                    if(++rodata!=1||section.group!=native::object::kNoGroup||section.size!=8||section.align!=8||
                       !section.relocations.empty()||section.bytes!=std::vector<uint8_t>{0,202,154,59,0,0,0,0})
                        return reject("unexpected monotonic timer scale");
                    continue;
                }
                if(i!=1||!section.relocations.empty())return reject("unexpected worker readonly material");
                if(section.group!=native::object::kNoGroup) {
                    if(++grouped>4||section.size!=4||section.align!=4)return reject("unexpected immutable offset section");
                } else {
                    if(++rodata!=1||section.size!=8||section.align!=8||
                       section.bytes!=std::vector<uint8_t>{0,0,0,1,0,0,0,0})return reject("unexpected static TLS bound");
                }
            } else if(i==2&&section.kind==SectionKind::Bss) {
                // One zero-initialized, cacheline-separated bank of 32 queue gates.
                if(++waiting!=1||section.group!=native::object::kNoGroup||section.size!=2048||section.align!=64||
                   !section.bytes.empty()||!section.relocations.empty())return reject("unexpected wait gate storage");
            } else if(section.kind==SectionKind::Data||section.kind==SectionKind::Bss||
                      section.kind==SectionKind::TlsData||section.kind==SectionKind::TlsBss||
                      section.kind==SectionKind::InitArray||section.kind==SectionKind::FiniArray||!section.relocations.empty())
                return reject("unexpected writable/lifecycle/TLS material");
        }
        if(text!=1||rodata!=((i==1||i==3)?1u:0u)||grouped!=(i==1?4u:0u)||waiting!=(i==2?1u:0u))
            return reject("missing exact loaded section closure");
    }
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=definitions.size())
        return reject("required GNU32 index does not cover actual worker definitions");
    std::set<std::string> indexed;
    for(const auto& entry:index.entries) {
        const auto it=definitions.find(entry.name);
        if(it==definitions.end()||it->second!=entry.member||!indexed.insert(entry.name).second)
            return reject("worker index/member definition mismatch: "+entry.name);
    }
    member_count=members.size();return true;
}
}
