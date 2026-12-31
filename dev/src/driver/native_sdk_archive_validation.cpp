// SPDX-License-Identifier: Apache-2.0
#include "driver/native_sdk_archive_validation.h"
#include "native/link/link_input_validation.h"
#include "native/object/elf_object.h"
#include "support/archive.h"
#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace driver {
namespace {
using native::object::Binding;
using native::object::ObjectFile;
using native::object::SectionKind;
using native::object::SymbolType;
using native::object::Visibility;
constexpr size_t kArchiveLimit=1024*1024;
// Exact per-thread EH import emitted by the actual three selected providers.
// No general TLS or alternate compiler/runtime symbol admission.
constexpr std::string_view kSelectedEhTop="__cppgm_eh_top";
bool selected_eh_top_import(const ObjectFile& object,uint32_t symbol) {
    if(symbol>=object.symbols.size()||object.symbol_name(symbol)!=kSelectedEhTop)return false;
    const auto& sym=object.symbols[symbol];
    return sym.section==native::object::kUndefinedSection&&sym.binding==Binding::Global&&
           sym.visibility==Visibility::Default&&sym.type==SymbolType::Tls&&!sym.size&&!sym.value;
}
bool selected_eh_top_site(const ObjectFile& object,const native::object::Section& section,
                          const native::object::Relocation& rel) {
    // Exactly the actual FS absolute SIB disp32 memory load/store sequences:
    // r10 load, r11 load and r11 store. No other segment/register/opcode,
    // displacement/addend, relocation target or site beyond the stored bytes.
    if(section.kind!=SectionKind::Text||rel.type!=native::object::R_X86_64_TPOFF32||
       rel.addend||!selected_eh_top_import(object,rel.symbol)||
       rel.offset<5||rel.offset>section.size||section.size-rel.offset<4||
       rel.offset>section.bytes.size()||section.bytes.size()-rel.offset<4)return false;
    const auto at=static_cast<size_t>(rel.offset);
    const auto& b=section.bytes;
    if(b[at-5]!=0x64||b[at-4]!=0x4c||b[at-1]!=0x25)return false;
    const bool load=b[at-3]==0x8b&&(b[at-2]==0x14||b[at-2]==0x1c);
    const bool store=b[at-3]==0x89&&b[at-2]==0x1c;
    return (load||store)&&b[at]==0&&b[at+1]==0&&b[at+2]==0&&b[at+3]==0;
}

constexpr std::array<std::string_view,2> kMembers={"memory.obj","string.obj"};
const std::set<std::string_view> kMemoryExports={"memcpy","memmove","memset","memcmp"};
const std::set<std::string_view> kNetworkExports={
    "cx_net_listen","cx_net_connect","cx_net_accept","cx_net_wait","cx_net_send","cx_net_recv",
    "cx_net_shutdown_write","cx_net_close"};
const std::set<std::string_view> kErrnoExports={"cx_errno_location","cx_errno_from_os","cxcrt_errno_location"};
const std::set<std::string_view> kSystemExports={
    "cx_sys_fs_open_dir","cx_sys_fs_open_read","cx_sys_fs_open_exclusive","cx_sys_fs_read","cx_sys_fs_write",
    "cx_sys_fs_sync","cx_sys_fs_close","cx_sys_fs_rename","cx_sys_fs_unlink","cx_sys_env_get","cx_sys_run_task",
    "cx_sys_fd_duplicate","cx_sys_fd_replace","cx_sys_fd_flags","cx_sys_fd_close_owned"};
const std::set<std::string_view> kStringExports={
    "strlen","strnlen","strncmp","strcmp","strchr","strrchr","memchr",
    "wcslen","wmemcpy","wmemmove","wmemset","wmemcmp","wmemchr"};

// The standalone system/network profiles and the selected runtime package
// share exactly the same object, export, relocation and lifetime checks.
// Archive order and the full symbol index remain the caller's obligation.
bool validate_foundation_member(const std::vector<uint8_t>& bytes,const archive::Member& member,
                                size_t i,const std::set<std::string_view>& expected,bool freestanding_errno,
                                std::map<std::string,size_t>& definitions,std::string& error)
{
    const auto reject=[&](std::string why){error=std::move(why);return false;};
    std::string material_error;
    if(!member.size)return reject(member.name+": empty member");
    // members() already checked representable contained spans. Repeat
    // the cheap span predicate at this independent consumer boundary.
    if(member.offset>bytes.size()||member.size>bytes.size()-member.offset)
        return reject("member span exceeds the archive");
    ObjectFile object;
    object.path=member.name;
    const auto first=bytes.begin()+member.offset;
    if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),
                                          object,material_error))
        return reject(member.name+": "+material_error);
    if(object.architecture!=target_model::Architecture::X86_64)
        return reject(member.name+": expected Linux x86-64 ELF object");
    native::link::LinkInputValidationStats checked;
    if(!native::link::validate_x86_link_input(object,checked,material_error))
        return reject(member.name+": "+material_error);
    uint32_t tls_index=0;size_t tls_sections=0;
    for(uint32_t j=0;j<object.sections.size();++j) {
        const auto& section=object.sections[j];
        if(section.kind==SectionKind::InitArray||section.kind==SectionKind::FiniArray)
            return reject(member.name+": unexpected process lifecycle material");
        if(section.kind==SectionKind::TlsData||section.kind==SectionKind::TlsBss) {
            if(!freestanding_errno||section.size!=4||section.align!=4||!section.relocations.empty()||
               std::any_of(section.bytes.begin(),section.bytes.end(),[](uint8_t b){return b!=0;}))
                return reject(member.name+": unexpected TLS material");
            tls_index=j;++tls_sections;
        }
        if(freestanding_errno&&(section.kind==SectionKind::Data||section.kind==SectionKind::Bss)&&section.size)
            return reject(member.name+": unexpected non-TLS writable state");
    }
    if(freestanding_errno&&tls_sections!=1)return reject(member.name+": requires exactly one four-byte initial-thread TLS slot");
    if(!object.groups.empty())
        return reject(member.name+": unexpected COMDAT material");
    size_t exported=0,tls_symbols=0;
    for(size_t n=1;n<object.symbols.size();++n) {
        const auto& symbol=object.symbols[n];
        if(symbol.binding==Binding::Local) {
            if(symbol.type==SymbolType::Tls) {
                if(!freestanding_errno||symbol.section!=tls_index||symbol.value||symbol.size!=4)
                    return reject(member.name+": unexpected local TLS symbol");
                ++tls_symbols;
            }
            continue;
        }
        const std::string_view name=object.symbol_name(static_cast<uint32_t>(n));
        if(symbol.section==native::object::kUndefinedSection)
            return reject(member.name+": unresolved nonlocal symbol "+std::string(name));
        if(symbol.binding!=Binding::Global||symbol.visibility!=Visibility::Default||
           symbol.type!=SymbolType::Function||!expected.count(name)||
           symbol.section>=object.sections.size()||
           object.sections[symbol.section].kind!=SectionKind::Text||
           symbol.size==0||symbol.value>=object.sections[symbol.section].size)
            return reject(member.name+": unexpected or non-callable export "+std::string(name));
        if(!definitions.emplace(std::string(name),i).second)
            return reject(member.name+": duplicate export "+std::string(name));
        ++exported;
    }
    if(freestanding_errno&&tls_symbols!=1)return reject(member.name+": missing unique local TLS identity");
    if(exported!=expected.size())
        return reject(member.name+": required exports are missing");
    return true;
}
}

bool validate_native_sdk_archive(const std::vector<uint8_t>& bytes,
                                 uint64_t& member_count,std::string& error,bool system,bool network,bool freestanding_errno)
{
    member_count=0;
    error.clear();
    const auto reject=[&](std::string reason){
        error="native SDK runtime archive: "+std::move(reason);return false;
    };
    if(bytes.empty()||bytes.size()>kArchiveLimit)
        return reject("size is outside the bounded native-minimal profile");
    std::vector<archive::Member> members;
    std::string material_error;
    if(!archive::members(bytes,members,material_error))
        return reject(material_error);
    if(unsigned(system)+unsigned(network)+unsigned(freestanding_errno)>1||members.size()!=((system||network||freestanding_errno)?1:kMembers.size()))
        return reject(freestanding_errno?"must contain exactly errno.obj":network?"must contain exactly loopback.obj":system?"must contain exactly system.obj":"must contain exactly memory.obj and string.obj");
    std::map<std::string,size_t> definitions;
    for(size_t i=0;i<members.size();++i) {
        const auto& member=members[i];
        if(member.name!=(freestanding_errno?std::string_view("errno.obj"):network?std::string_view("loopback.obj"):system?std::string_view("system.obj"):kMembers[i])||member.size==0)
            return reject("member identity/order must be memory.obj then string.obj");
        const auto& expected=freestanding_errno?kErrnoExports:network?kNetworkExports:system?kSystemExports:i==0?kMemoryExports:kStringExports;
        if(!validate_foundation_member(bytes,member,i,expected,freestanding_errno,definitions,material_error))
            return reject(material_error);
    }
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32)
        return reject("required GNU32 symbol index is invalid: "+index.reason);
    if(index.entries.size()!=definitions.size())
        return reject("symbol index does not cover the actual exports");
    for(const auto& entry:index.entries) {
        const auto found=definitions.find(entry.name);
        if(found==definitions.end()||found->second!=entry.member)
            return reject("symbol index does not bind the actual member definition: "+entry.name);
    }
    member_count=members.size();
    return true;
}

bool validate_native_sdk_stdio_archive(const std::vector<uint8_t>& bytes,
                                      uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why) {error="native freestanding stdio archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    const std::array<std::string_view,12> names={"stdio.obj","host.obj","sync.obj","wide.obj","utf8.obj","utf32.obj",
        "stdio_text.obj","stdio_pos.obj","strerror.obj","error_buf.obj","intformat.obj","format.obj"};
    const std::array<std::set<std::string_view>,12> expected={{
        {"cx_stdio_init","cx_stdio_stdin","cx_stdio_stdout","cx_stdio_stderr","cx_stdio_adopt_native",
         "fdopen","fileno","rename","fopen","fclose","ungetc","fread","fwrite","fflush","cx_fseek64","fseek",
         "cx_ftell64","ftell","rewind","feof","ferror","clearerr","cx_stdio_set_error",
         "cx_stdio_write_text","cx_stdio_read_line","cx_stdio_capture_position","cx_stdio_restore_position",
         "fwide","fgetwc","fputwc","ungetwc","getwc","getwchar","putwc","putwchar","fgetws","fputws"},
        {"cxcrt_allocate","cxcrt_allocation_size","cxcrt_deallocate","cxcrt_write","cxcrt_exit"},
        {"cxcrt_wait32","cxcrt_wake32"},
        {"mbsinit","mbrtowc","mbrlen","wcrtomb","mbsrtowcs","wcsrtombs","btowc","wctob","mbrtoc32","c32rtomb"},
        {"cx_utf8_decode_one","cx_utf8_to_utf16","cx_utf16_to_utf8"},
        {"cx_utf8_to_utf32","cx_utf32_to_utf8","_ZN2cx4text13utf8_to_utf32EPKcmPDim","_ZN2cx4text13utf32_to_utf8EPKDimPcm"},
        {"fgetc","getc","getchar","fputc","putc","putchar","fgets","fputs","puts"},
        {"fgetpos","fsetpos"},
        {"cx_strerror","strerror"},
        {"cx_strerror_r","cx_perror","perror"},
        {"vsnprintf","snprintf"},
        {"vfprintf","fprintf","vprintf","printf"}
    }};
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=names.size())return reject("requires exactly twelve actual stdio closure members");
    std::map<std::string,size_t> definitions;
    std::set<std::string> imports;
    for(size_t i=0;i<members.size();++i) {
        const auto& member=members[i];
        if(member.name!=names[i]||!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)
            return reject("member identity/order/extent mismatch: "+member.name);
        ObjectFile object;object.path=member.name;
        const auto first=bytes.begin()+member.offset;
        if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))
            return reject(member.name+": "+why);
        if(object.architecture!=target_model::Architecture::X86_64)return reject(member.name+": expected x86-64 ELF object");
        native::link::LinkInputValidationStats checked;
        if(!native::link::validate_x86_link_input(object,checked,why))return reject(member.name+": "+why);
        if(!object.groups.empty())return reject(member.name+": unexpected COMDAT material");
        uint64_t tls_extent=0;size_t tls_symbols=0,exports=0;
        for(const auto& section:object.sections) {
            if(section.kind==SectionKind::InitArray||section.kind==SectionKind::FiniArray)
                return reject(member.name+": unexpected lifecycle material");
            if(section.kind==SectionKind::TlsData||section.kind==SectionKind::TlsBss) {
                if(i!=3||section.align>16||section.size>128-tls_extent||!section.relocations.empty()||
                   std::any_of(section.bytes.begin(),section.bytes.end(),[](uint8_t v){return v!=0;}))
                    return reject(member.name+": unexpected TLS material");
                tls_extent+=section.size;
            }
        }
        for(size_t n=1;n<object.symbols.size();++n) {
            const auto& sym=object.symbols[n];
            const std::string name=object.symbol_name(static_cast<uint32_t>(n));
            if(sym.binding==Binding::Local) {
                if(sym.type==SymbolType::Tls) {
                    if(i!=3||sym.size!=8||sym.section>=object.sections.size()||
                       (object.sections[sym.section].kind!=SectionKind::TlsData&&object.sections[sym.section].kind!=SectionKind::TlsBss)||
                       sym.value>object.sections[sym.section].size||sym.size>object.sections[sym.section].size-sym.value)
                        return reject(member.name+": unexpected local TLS symbol");
                    ++tls_symbols;
                }
                continue;
            }
            if(sym.section==native::object::kUndefinedSection) {
                if(sym.binding!=Binding::Global||name.empty())return reject(member.name+": unexpected unresolved symbol");
                imports.insert(name);continue;
            }
            if(sym.binding!=Binding::Global||sym.visibility!=Visibility::Default||sym.type!=SymbolType::Function||
               !expected[i].count(name)||sym.section>=object.sections.size()||object.sections[sym.section].kind!=SectionKind::Text||
               !sym.size||sym.value>=object.sections[sym.section].size)
                return reject(member.name+": unexpected or non-callable export "+name);
            if(!definitions.emplace(name,i).second)return reject(member.name+": duplicate export "+name);
            ++exports;
        }
        if(exports!=expected[i].size())return reject(member.name+": required exports are missing");
        if(i==3?(tls_symbols!=7||tls_extent<56):tls_symbols||tls_extent)
            return reject(member.name+": local initial-thread TLS closure mismatch");
    }
    for(const auto& name:imports)
        if(!definitions.count(name)&&!kMemoryExports.count(name)&&!kStringExports.count(name)&&!kErrnoExports.count(name))
            return reject("unproved external import "+name);
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=definitions.size())
        return reject("required GNU32 index does not cover actual definitions");
    for(const auto& entry:index.entries) {
        const auto found=definitions.find(entry.name);
        if(found==definitions.end()||found->second!=entry.member)return reject("index/member definition mismatch: "+entry.name);
    }
    member_count=members.size();return true;
}

namespace {
// New fourth member only. Actual errno-only, no-EH selected float_parse.obj
// has precisely four strong C functions and four known weak helper groups.
// The three existing cstdlib member rules below remain unchanged.
bool validate_selected_float_parse(const ObjectFile& object,size_t member,
                                   std::map<std::string,size_t>& definitions,
                                   std::set<std::string>& imports,std::string& error) {
    const auto reject=[&](std::string why){error=std::move(why);return false;};
    constexpr std::string_view from_f="_ZN2cx6detail4math9from_bitsIfEET_NS1_6binaryIS3_E4bitsE";
    constexpr std::string_view from_d="_ZN2cx6detail4math9from_bitsIdEET_NS1_6binaryIS3_E4bitsE";
    constexpr std::string_view nan_f="_ZN2cx6detail4math9quiet_nanIfEET_NS1_6binaryIS3_E4bitsE";
    constexpr std::string_view nan_d="_ZN2cx6detail4math9quiet_nanIdEET_NS1_6binaryIS3_E4bitsE";
    const std::map<std::string_view,std::pair<uint64_t,uint64_t>> strong={
        {"strtof",{0x1e0,11}},
        {"strtod",{0x1f0,11}},
        {"atof",{0x200,13}},
        {"strtold",{0x210,21}}};
    const std::map<std::string_view,uint64_t> weak={{from_f,26},{from_d,27},{nan_f,25},{nan_d,37}};
    const std::map<std::string_view,std::pair<uint64_t,uint64_t>> local_functions={
        {"_ZN12_GLOBAL__N_15spaceEc",{0x0,74}},
        {"_ZN12_GLOBAL__N_16letterEcc",{0x50,60}},
        {"_ZN12_GLOBAL__N_15digitEc",{0x90,81}},
        {"_ZN12_GLOBAL__N_14wordERPKcS1_",{0xf0,101}},
        {"_ZN12_GLOBAL__N_19x87_valueEmt",{0x160,125}},
        {"_ZN12_GLOBAL__N_15parseIfEET_PKcPPc",{0x230,1563}},
        {"_ZN12_GLOBAL__N_15parseIdEET_PKcPPc",{0x850,1563}},
        {"_ZN12_GLOBAL__N_15parseIeEET_PKcPPc",{0xe70,1680}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE3infEb",{0x1500,46}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE3nanEb",{0x1530,39}},
        {"_ZN12_GLOBAL__N_17naturalILj128EEC1Ej",{0x1560,35}},
        {"_ZN12_GLOBAL__N_17naturalILj128EE8multiplyEjj",{0x1590,151}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE4zeroEb",{0x1630,39}},
        {"_ZNK12_GLOBAL__N_17naturalILj128EE5widthEv",{0x1660,84}},
        {"_ZN12_GLOBAL__N_111range_valueIfEET_bb",{0x16c0,71}},
        {"_ZN12_GLOBAL__N_110from_ratioIfLj128EEET_RNS_7naturalIXT0_EEEibbb",{0x1710,817}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE3infEb",{0x1a50,61}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE3nanEb",{0x1a90,48}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE4zeroEb",{0x1ac0,48}},
        {"_ZN12_GLOBAL__N_111range_valueIdEET_bb",{0x1af0,71}},
        {"_ZN12_GLOBAL__N_110from_ratioIdLj128EEET_RNS_7naturalIXT0_EEEibbb",{0x1b40,825}},
        {"_ZN12_GLOBAL__N_112parse_formatIeE3infEb",{0x1e80,39}},
        {"_ZN12_GLOBAL__N_112parse_formatIeE3nanEb",{0x1eb0,39}},
        {"_ZN12_GLOBAL__N_17naturalILj1280EEC1Ej",{0x1ee0,35}},
        {"_ZN12_GLOBAL__N_17naturalILj1280EE8multiplyEjj",{0x1f10,151}},
        {"_ZN12_GLOBAL__N_112parse_formatIeE4zeroEb",{0x1fb0,28}},
        {"_ZNK12_GLOBAL__N_17naturalILj1280EE5widthEv",{0x1fd0,84}},
        {"_ZN12_GLOBAL__N_111range_valueIeEET_bb",{0x2030,119}},
        {"_ZN12_GLOBAL__N_110from_ratioIeLj1280EEET_RNS_7naturalIXT0_EEEibbb",{0x20b0,830}},
        {"_ZN12_GLOBAL__N_17naturalILj128EE6power5Ej",{0x23f0,114}},
        {"_ZN12_GLOBAL__N_17naturalILj128EE4leftEj",{0x2470,220}},
        {"_ZNK12_GLOBAL__N_17naturalILj128EE7compareERKS1_",{0x2550,154}},
        {"_ZN12_GLOBAL__N_17naturalILj128EE8subtractERKS1_",{0x25f0,199}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE6finishEjiibb",{0x26c0,151}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE6finishEmiibb",{0x2760,168}},
        {"_ZN12_GLOBAL__N_112parse_formatIeE4packEmjb",{0x2810,67}},
        {"_ZN12_GLOBAL__N_17naturalILj1280EE6power5Ej",{0x2860,114}},
        {"_ZN12_GLOBAL__N_17naturalILj1280EE4leftEj",{0x28e0,220}},
        {"_ZNK12_GLOBAL__N_17naturalILj1280EE7compareERKS1_",{0x29c0,154}},
        {"_ZN12_GLOBAL__N_17naturalILj1280EE8subtractERKS1_",{0x2a60,199}},
        {"_ZN12_GLOBAL__N_112parse_formatIeE6finishEmiibb",{0x2b30,198}},
        {"_ZN12_GLOBAL__N_17naturalILj128EEC2Ej",{0x1560,35}},
        {"_ZN12_GLOBAL__N_17naturalILj1280EEC2Ej",{0x1ee0,35}}};
    const std::map<std::string_view,std::pair<uint64_t,uint64_t>> literals={
        {"@__strlit__1",{0x0,4}},
        {"@__strlit__2",{0x4,6}},
        {"@__strlit__3",{0xa,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE12decimal_keepE",{0x10,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE8capacityE",{0x14,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE4biasE",{0x18,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE5upperE",{0x1c,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE8fractionE",{0x20,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIfE5lowerE",{0x24,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE12decimal_keepE",{0x28,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE8capacityE",{0x2c,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE4biasE",{0x30,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE5upperE",{0x34,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE8fractionE",{0x38,4}},
        {"_ZN12_GLOBAL__N_112parse_formatIdE5lowerE",{0x3c,4}}};
    constexpr std::array<uint8_t,64> robytes={
        0x69,0x6e,0x66,0x00,0x69,0x6e,0x69,0x74,0x79,0x00,0x6e,0x61,0x6e,0x00,0x00,0x00,
        0x2a,0x03,0x00,0x00,0x80,0x00,0x00,0x00,0x7f,0x00,0x00,0x00,0x26,0x00,0x00,0x00,
        0x17,0x00,0x00,0x00,0xd2,0xff,0xff,0xff,0x2a,0x03,0x00,0x00,0x80,0x00,0x00,0x00,
        0xff,0x03,0x00,0x00,0x34,0x01,0x00,0x00,0x34,0x00,0x00,0x00,0xbc,0xfe,0xff,0xff};
    const std::map<std::string_view,size_t> expected_calls={
        {"_ZN12_GLOBAL__N_110from_ratioIdLj128EEET_RNS_7naturalIXT0_EEEibbb",1},
        {"_ZN12_GLOBAL__N_110from_ratioIeLj1280EEET_RNS_7naturalIXT0_EEEibbb",1},
        {"_ZN12_GLOBAL__N_110from_ratioIfLj128EEET_RNS_7naturalIXT0_EEEibbb",1},
        {"_ZN12_GLOBAL__N_111range_valueIdEET_bb",8},
        {"_ZN12_GLOBAL__N_111range_valueIeEET_bb",4},
        {"_ZN12_GLOBAL__N_111range_valueIfEET_bb",8},
        {"_ZN12_GLOBAL__N_112parse_formatIdE3infEb",3},
        {"_ZN12_GLOBAL__N_112parse_formatIdE3nanEb",1},
        {"_ZN12_GLOBAL__N_112parse_formatIdE4zeroEb",2},
        {"_ZN12_GLOBAL__N_112parse_formatIdE6finishEmiibb",1},
        {"_ZN12_GLOBAL__N_112parse_formatIeE3infEb",3},
        {"_ZN12_GLOBAL__N_112parse_formatIeE3nanEb",1},
        {"_ZN12_GLOBAL__N_112parse_formatIeE4packEmjb",4},
        {"_ZN12_GLOBAL__N_112parse_formatIeE4zeroEb",2},
        {"_ZN12_GLOBAL__N_112parse_formatIeE6finishEmiibb",1},
        {"_ZN12_GLOBAL__N_112parse_formatIfE3infEb",3},
        {"_ZN12_GLOBAL__N_112parse_formatIfE3nanEb",1},
        {"_ZN12_GLOBAL__N_112parse_formatIfE4zeroEb",2},
        {"_ZN12_GLOBAL__N_112parse_formatIfE6finishEjiibb",1},
        {"_ZN12_GLOBAL__N_14wordERPKcS1_",9},
        {"_ZN12_GLOBAL__N_15digitEc",12},
        {"_ZN12_GLOBAL__N_15parseIdEET_PKcPPc",2},
        {"_ZN12_GLOBAL__N_15parseIeEET_PKcPPc",1},
        {"_ZN12_GLOBAL__N_15parseIfEET_PKcPPc",1},
        {"_ZN12_GLOBAL__N_15spaceEc",3},
        {"_ZN12_GLOBAL__N_16letterEcc",4},
        {"_ZN12_GLOBAL__N_17naturalILj1280EE4leftEj",4},
        {"_ZN12_GLOBAL__N_17naturalILj1280EE6power5Ej",2},
        {"_ZN12_GLOBAL__N_17naturalILj1280EE8multiplyEjj",4},
        {"_ZN12_GLOBAL__N_17naturalILj1280EE8subtractERKS1_",1},
        {"_ZN12_GLOBAL__N_17naturalILj1280EEC1Ej",2},
        {"_ZN12_GLOBAL__N_17naturalILj128EE4leftEj",8},
        {"_ZN12_GLOBAL__N_17naturalILj128EE6power5Ej",4},
        {"_ZN12_GLOBAL__N_17naturalILj128EE8multiplyEjj",5},
        {"_ZN12_GLOBAL__N_17naturalILj128EE8subtractERKS1_",2},
        {"_ZN12_GLOBAL__N_17naturalILj128EEC1Ej",4},
        {"_ZN12_GLOBAL__N_19x87_valueEmt",1},
        {"_ZN2cx6detail4math9from_bitsIdEET_NS1_6binaryIS3_E4bitsE",3},
        {"_ZN2cx6detail4math9from_bitsIfEET_NS1_6binaryIS3_E4bitsE",3},
        {"_ZN2cx6detail4math9quiet_nanIdEET_NS1_6binaryIS3_E4bitsE",1},
        {"_ZN2cx6detail4math9quiet_nanIfEET_NS1_6binaryIS3_E4bitsE",1},
        {"_ZNK12_GLOBAL__N_17naturalILj1280EE5widthEv",3},
        {"_ZNK12_GLOBAL__N_17naturalILj1280EE7compareERKS1_",3},
        {"_ZNK12_GLOBAL__N_17naturalILj128EE5widthEv",6},
        {"_ZNK12_GLOBAL__N_17naturalILj128EE7compareERKS1_",6},
        {"cx_errno_location",12}};
    const std::map<std::string_view,size_t> expected_literal_refs={
        {"@__strlit__1",3},
        {"@__strlit__2",3},
        {"@__strlit__3",3}};
    if(object.groups.size()!=weak.size())return reject("unexpected float parse COMDAT count");
    std::map<std::string_view,uint32_t> groups;
    for(uint32_t i=0;i<object.groups.size();++i) {
        const auto& group=object.groups[i];
        if(!group.signature||group.signature>=object.symbols.size()||group.sections.size()!=1)
            return reject("unexpected float parse COMDAT extent");
        const auto& sym=object.symbols[group.signature];
        const std::string_view name=object.symbol_name(group.signature);
        const auto expected=weak.find(name);
        if(expected==weak.end()||!sym.section||sym.section>=object.sections.size()||
           sym.section!=group.sections[0]||sym.binding!=Binding::Weak||sym.type!=SymbolType::Function||
           sym.visibility!=Visibility::Default||sym.value||sym.size!=expected->second||
           !groups.emplace(name,i).second)return reject("unexpected float parse COMDAT identity");
        const auto& section=object.sections[sym.section];
        if(section.kind!=SectionKind::Text||section.group!=i||section.size!=sym.size)
            return reject("unexpected float parse COMDAT text extent");
    }
    uint32_t main_text=0,rodata=0;size_t text_count=0;
    for(uint32_t i=1;i<object.sections.size();++i) {
        const auto& section=object.sections[i];
        if(section.kind==SectionKind::Text) {
            ++text_count;
            if(section.group==native::object::kNoGroup) {
                if(main_text||section.size!=0x2bf6)return reject("unexpected float parse main text extent");
                main_text=i;
            }
        } else if(section.kind==SectionKind::Rodata) {
            if(rodata||section.group!=native::object::kNoGroup||section.size!=robytes.size()||
               section.bytes.size()!=robytes.size()||!std::equal(robytes.begin(),robytes.end(),section.bytes.begin()))
                return reject("unexpected float parse literal section");
            rodata=i;
        } else if(section.size&&section.kind!=SectionKind::Metadata&&section.kind!=SectionKind::MetadataStrings)
            return reject("unexpected float parse loaded material");
        if((section.kind!=SectionKind::Text)&&!section.relocations.empty())return reject("unexpected float parse relocation section");
    }
    if(text_count!=5||!main_text||!rodata)return reject("missing float parse text/literal closure");
    std::set<std::string_view> seen_strong,seen_weak,seen_locals,seen_literals;
    bool errno_import=false;
    for(uint32_t n=1;n<object.symbols.size();++n) {
        const auto& sym=object.symbols[n];const std::string_view name=object.symbol_name(n);
        if(!sym.section) {
            if(errno_import||name!="cx_errno_location"||sym.binding!=Binding::Global||
               sym.visibility!=Visibility::Default||sym.type!=SymbolType::Function||sym.size||sym.value)
                return reject("unproved float parse external import "+std::string(name));
            errno_import=true;imports.insert(std::string(name));continue;
        }
        if(sym.visibility!=Visibility::Default||sym.section>=object.sections.size()||!sym.size)
            return reject("unexpected float parse symbol identity");
        const auto& section=object.sections[sym.section];
        if(sym.value>section.size||sym.size>section.size-sym.value)return reject("unbounded float parse symbol extent");
        if(sym.binding==Binding::Local) {
            if(const auto local=local_functions.find(name);local!=local_functions.end()) {
                if(sym.type!=SymbolType::Function||sym.section!=main_text||sym.value!=local->second.first||sym.size!=local->second.second||
                   !seen_locals.insert(name).second)return reject("unexpected float parse local function");
            } else if(const auto literal=literals.find(name);literal!=literals.end()) {
                if(sym.type!=SymbolType::Object||sym.section!=rodata||sym.value!=literal->second.first||
                   sym.size!=literal->second.second||!seen_literals.insert(name).second)
                    return reject("unexpected float parse literal identity");
            } else return reject("unexpected float parse local symbol");
            continue;
        }
        if(const auto exact=strong.find(name);exact!=strong.end()) {
            if(sym.binding!=Binding::Global||sym.type!=SymbolType::Function||sym.section!=main_text||
               sym.value!=exact->second.first||sym.size!=exact->second.second||!seen_strong.insert(name).second)
                return reject("unexpected float parse strong export");
        } else if(const auto exact=weak.find(name);exact!=weak.end()) {
            if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Function||sym.value||sym.size!=exact->second||
               section.group!=groups.at(name)||object.groups[section.group].signature!=n||
               !seen_weak.insert(name).second)return reject("unexpected float parse weak definition");
        } else return reject("unexpected float parse export "+std::string(name));
        if(!definitions.emplace(std::string(name),member).second)return reject("duplicate float parse export");
    }
    if(!errno_import||seen_strong.size()!=strong.size()||seen_weak.size()!=weak.size()||
       seen_locals.size()!=local_functions.size()||seen_literals.size()!=literals.size())
        return reject("missing exact float parse symbol closure");
    size_t plt32=0,errno_calls=0;
    std::map<std::string_view,size_t> literal_refs,calls;
    for(const auto& rel:object.sections[main_text].relocations) {
        if(rel.symbol>=object.symbols.size()||rel.addend!=-4)return reject("unexpected float parse text relocation");
        const std::string_view name=object.symbol_name(rel.symbol);
        if(rel.type==native::object::R_X86_64_PC32&&expected_literal_refs.count(name))++literal_refs[name];
        else if(rel.type==native::object::R_X86_64_PLT32&&expected_calls.count(name)) {
            ++calls[name];++plt32;if(name=="cx_errno_location")++errno_calls;
        } else return reject("unexpected float parse text relocation");
    }
    if(plt32!=155||errno_calls!=12||literal_refs!=expected_literal_refs||calls!=expected_calls)
        return reject("unexpected float parse main text relocation closure");
    for(const auto& [name,i]:groups) {
        const auto& section=object.sections[object.groups[i].sections[0]];
        if(name==from_f||name==from_d) {
            if(!section.relocations.empty())return reject("unexpected float parse bit helper relocation");
        } else {
            if(section.relocations.size()!=1)return reject("unexpected float parse NaN helper relocation count");
            const auto& rel=section.relocations[0];
            const bool single=name==nan_f;
            if(rel.symbol>=object.symbols.size()||rel.offset!=(single?0x13u:0x1fu)||
               rel.type!=native::object::R_X86_64_PLT32||rel.addend!=-4||
               object.symbol_name(rel.symbol)!=(single?from_f:from_d))
                return reject("unexpected float parse same-width NaN helper relocation");
        }
    }
    return true;
}
}
bool validate_native_sdk_cstdlib_archive(const std::vector<uint8_t>& bytes,
                                        uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why){error="native freestanding cstdlib archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    const std::array<std::string_view,18> names={"mkdtemp.obj","alloc.obj","strto.obj","float_parse.obj",
        "basicmath.obj","scale.obj","sqrt.obj","roundeven.obj",
        "exp.obj","log.obj","nearzero.obj","hyperbolic.obj","geometry.obj","next.obj","erf.obj","trigs.obj","power80.obj","abort.obj"};
    const std::array<std::set<std::string_view>,18> expected={{{"mkdtemp"},
        {"malloc","calloc","aligned_alloc","realloc","free"},
        {"strtol","strtoul","strtoll","strtoull","atoi","atol","atoll"},
        {}, // float_parse has a separate physical/COMDAT contract below.
        {"ceil","ceilf","copysign","copysignf","fabs","fabsf","floor","floorf","round","roundf","trunc","truncf"},
        {"frexp","frexpf","ldexp","ldexpf","modf","modff","scalbn","scalbnf"},
        {"sqrt","sqrtf"},{"roundeven","roundevenf"},
        {"exp","expf","exp2","exp2f"},{"log","logf","log2","log2f"},
        {"expm1","expm1f","log1p","log1pf"},{"sinh","sinhf","cosh","coshf","tanh","tanhf"},
        {"hypot","hypotf","pow","powf"},{"nextafter","nextafterf","logb","logbf"},
        {"erf","erff","erfc","erfcf"},
        {"cx_native_sin","cx_native_sinf","cx_native_sinl","cx_native_cos","cx_native_cosf","cx_native_cosl"},
        {"cx_native_powl"},{"abort"}}};
    const std::set<std::string_view> allocator_imports={"cxcrt_allocate","cxcrt_deallocate","cxcrt_allocation_size"};
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=names.size())return reject("requires exactly eighteen actual cstdlib closure members");
    std::map<std::string,size_t> definitions;std::set<std::string> imports;
    for(size_t i=0;i<members.size();++i) {
        const auto& member=members[i];
        if(member.name!=names[i]||!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)
            return reject("member identity/order/extent mismatch: "+member.name);
        ObjectFile object;object.path=member.name;
        const auto first=bytes.begin()+member.offset;
        if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))
            return reject(member.name+": "+why);
        if(object.architecture!=target_model::Architecture::X86_64)return reject(member.name+": expected x86-64 ELF object");
        native::link::LinkInputValidationStats checked;
        if(!native::link::validate_x86_link_input(object,checked,why))return reject(member.name+": "+why);
        if(i==3) {
            // Exact measured physical member/section and symbol-table extent.
            // ELF decoding above has already validated the header and bounds.
            if(member.size!=21128||first[60]!=18||first[61]!=0||object.symbols.size()!=68)
                return reject(member.name+": unexpected float parse physical member extent");
            if(!validate_selected_float_parse(object,i,definitions,imports,why))return reject(member.name+": "+why);
            continue;
        }
        if(!object.groups.empty())return reject(member.name+": unexpected COMDAT material");
        for(const auto& section:object.sections)
            if(section.kind==SectionKind::InitArray||section.kind==SectionKind::FiniArray||
               section.kind==SectionKind::TlsData||section.kind==SectionKind::TlsBss)
                return reject(member.name+": unexpected lifecycle/TLS material");
        size_t exports=0;
        for(size_t n=1;n<object.symbols.size();++n) {
            const auto& sym=object.symbols[n];
            const std::string name=object.symbol_name(static_cast<uint32_t>(n));
            if(sym.binding==Binding::Local) {
                if(sym.type==SymbolType::Tls)return reject(member.name+": unexpected local TLS symbol");
                continue;
            }
            if(sym.section==native::object::kUndefinedSection) {
                if(sym.binding!=Binding::Global||name.empty())return reject(member.name+": unexpected unresolved symbol");
                imports.insert(name);continue;
            }
            if(sym.binding!=Binding::Global||sym.visibility!=Visibility::Default||sym.type!=SymbolType::Function||
               !expected[i].count(name)||sym.section>=object.sections.size()||object.sections[sym.section].kind!=SectionKind::Text||
               !sym.size||sym.value>=object.sections[sym.section].size)
                return reject(member.name+": unexpected or non-callable export "+name);
            if(!definitions.emplace(name,i).second)return reject(member.name+": duplicate export "+name);
            ++exports;
        }
        if(exports!=expected[i].size())return reject(member.name+": required exports are missing");
    }
    for(const auto& name:imports)
        if(!definitions.count(name)&&!kMemoryExports.count(name)&&!kStringExports.count(name)&&
           !kErrnoExports.count(name)&&!allocator_imports.count(name))
            return reject("unproved external import "+name);
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=definitions.size())
        return reject("required GNU32 index does not cover actual definitions");
    for(const auto& entry:index.entries) {
        const auto found=definitions.find(entry.name);
        if(found==definitions.end()||found->second!=entry.member)return reject("index/member definition mismatch: "+entry.name);
    }
    member_count=members.size();return true;
}

bool validate_native_sdk_output_archive(const std::vector<uint8_t>& bytes,
                                       uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why){error="native freestanding output archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    // Exact current concrete OutputStream implementation, not the standard
    // ostream ABI. No runtime standard stream ctor or broad weak imports.
    const std::set<std::string_view> expected={
      "_ZN2cx6native12OutputStreamC1EP7cx_FILE","_ZN2cx6native12OutputStreamC2EP7cx_FILE",
      "_ZNK2cx6native12OutputStream4goodEv","_ZNK2cx6native12OutputStreamcvbEv",
      "_ZNK2cx6native12OutputStream6statusEv","_ZNK2cx6native12OutputStream4fileEv",
      "_ZN2cx6native12OutputStream4failENS0_12OutputStatusE",
      "_ZN2cx6native12OutputStream5writeEPKcm","_ZN2cx6native12OutputStream4textEPKc",
      "_ZN2cx6native12OutputStream9characterEc","_ZN2cx6native12OutputStream7decimalEyb",
      "_ZN2cx6native12OutputStream14signed_decimalEx","_ZN2cx6native12OutputStream16unsigned_decimalEy",
      "_ZN2cx6native12OutputStream7booleanEb","_ZN2cx6native12OutputStream5flushEv",
      "_ZN2cx6native15standard_outputEv","_ZN2cx6native14standard_errorEv","_ZN2cx6native21flush_standard_outputEv",
      "_ZN2cx6native11output_goodERKNS0_12OutputStreamE","_ZN2cx6native12output_writeERNS0_12OutputStreamEPKcm",
      "_ZN2cx6native11output_textERNS0_12OutputStreamEPKc","_ZN2cx6native21output_signed_decimalERNS0_12OutputStreamEx",
      "_ZN2cx6native23output_unsigned_decimalERNS0_12OutputStreamEy","_ZN2cx6native12output_flushERNS0_12OutputStreamE"};
    const std::set<std::string_view> expected_imports={"cx_stdio_stdout","cx_stdio_stderr","fwrite","fflush"};
    const std::set<std::string_view> standard_storage={"_ZN2cx6native12_GLOBAL__N_13outE","_ZN2cx6native12_GLOBAL__N_13errE"};
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=1||members[0].name!="output.obj")return reject("requires exactly actual output.obj");
    const auto& member=members[0];
    if(!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)return reject("invalid member extent");
    ObjectFile object;object.path=member.name;
    const auto first=bytes.begin()+member.offset;
    if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))return reject(why);
    if(object.architecture!=target_model::Architecture::X86_64)return reject("expected x86-64 ELF object");
    native::link::LinkInputValidationStats checked;
    if(!native::link::validate_x86_link_input(object,checked,why))return reject(why);
    if(!object.groups.empty())return reject("unexpected COMDAT material");
    for(const auto& section:object.sections)
        if(section.kind==SectionKind::InitArray||section.kind==SectionKind::FiniArray||
           section.kind==SectionKind::TlsData||section.kind==SectionKind::TlsBss)
            return reject("unexpected dynamic lifecycle/TLS material");
    std::set<std::string_view> imports,definitions,storage;
    for(size_t n=1;n<object.symbols.size();++n) {
        const auto& sym=object.symbols[n];
        const std::string_view name=object.symbol_name(static_cast<uint32_t>(n));
        if(sym.binding==Binding::Local) {
            if(sym.type==SymbolType::Tls)return reject("unexpected local TLS symbol");
            if(standard_storage.count(name)) {
                if(sym.size!=16||sym.section>=object.sections.size()||
                   (object.sections[sym.section].kind!=SectionKind::Data&&object.sections[sym.section].kind!=SectionKind::Bss)||
                   sym.value>object.sections[sym.section].size||sym.size>object.sections[sym.section].size-sym.value||
                   !storage.insert(name).second)
                    return reject("unexpected standard output object extent");
            }
            continue;
        }
        if(sym.section==native::object::kUndefinedSection) {
            if(sym.binding!=Binding::Global||!expected_imports.count(name)||!imports.insert(name).second)
                return reject("unproved external import "+std::string(name));
            continue;
        }
        if(sym.binding!=Binding::Global||sym.visibility!=Visibility::Default||sym.type!=SymbolType::Function||
           !expected.count(name)||sym.section>=object.sections.size()||object.sections[sym.section].kind!=SectionKind::Text||
           !sym.size||sym.value>=object.sections[sym.section].size||!definitions.insert(name).second)
            return reject("unexpected or non-callable export "+std::string(name));
    }
    if(imports!=expected_imports||definitions!=expected||storage!=standard_storage)return reject("actual required output identities are missing");
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=definitions.size())
        return reject("required GNU32 index does not cover actual definitions");
    for(const auto& entry:index.entries)
        if(entry.member!=0||!definitions.count(entry.name))return reject("index/member definition mismatch: "+entry.name);
    member_count=1;return true;
}
bool validate_native_sdk_functional_archive(const std::vector<uint8_t>& bytes,
                                            uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why){error="native freestanding functional archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    // Actual selected exception.obj: two out-of-line exception leaves,
    // their vtables and only the four typed RTTI COMDAT identities observed
    // in the actual Native object. No general weak/COMDAT/EH admission.
    const std::set<std::string_view> functions={
        "_ZNSt9exceptionD0Ev","_ZNSt9exceptionD1Ev","_ZNSt9exceptionD2Ev","_ZNKSt9exception4whatEv",
        "_ZNSt17bad_function_callD0Ev","_ZNSt17bad_function_callD1Ev","_ZNSt17bad_function_callD2Ev","_ZNKSt17bad_function_call4whatEv"};
    const std::set<std::string_view> tables={"_ZTVSt9exception","_ZTVSt17bad_function_call"};
    const std::map<std::string_view,uint64_t> weak={
        {"_ZTSSt9exception",13},{"_ZTISt9exception",16},{"_ZTSSt17bad_function_call",22},{"_ZTISt17bad_function_call",24}};
    const std::set<std::string_view> imports_expected={
        "__cppgm_eh_top","cppgm_builtin_operator_delete","__cppgm_eh_dispatch",
        "_ZTVN10__cxxabiv117__class_type_infoE","_ZTVN10__cxxabiv120__si_class_type_infoE"};
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=1||members[0].name!="exception.obj")return reject("requires exactly actual exception.obj");
    const auto& member=members[0];
    if(!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)return reject("invalid member extent");
    ObjectFile object;object.path=member.name;
    const auto first=bytes.begin()+member.offset;
    if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))return reject(why);
    if(object.architecture!=target_model::Architecture::X86_64)return reject("expected x86-64 ELF object");
    native::link::LinkInputValidationStats checked;
    if(!native::link::validate_x86_link_input(object,checked,why))return reject(why);
    if(object.groups.size()!=weak.size())return reject("unexpected RTTI COMDAT count");
    std::map<std::string_view,uint32_t> group_indices;
    for(uint32_t i=0;i<object.groups.size();++i) {
        const auto& group=object.groups[i];
        if(!group.signature||group.signature>=object.symbols.size()||group.sections.size()!=1)
            return reject("unexpected RTTI COMDAT signature or member extent");
        const auto& sym=object.symbols[group.signature];
        const std::string_view name=object.symbol_name(group.signature);
        const auto expected=weak.find(name);
        if(expected==weak.end()||sym.section==0||sym.section>=object.sections.size()||
           sym.section!=group.sections[0]||sym.binding!=Binding::Weak||sym.type!=SymbolType::Object||
           sym.visibility!=Visibility::Default||sym.value||sym.size!=expected->second||
           !group_indices.emplace(name,i).second)return reject("unexpected RTTI COMDAT identity "+std::string(name));
        const auto& section=object.sections[sym.section];
        if(section.kind!=SectionKind::Rodata||section.group!=i||section.size!=sym.size)
            return reject("unexpected RTTI COMDAT rodata extent "+std::string(name));
        if(name=="_ZTSSt9exception"||name=="_ZTSSt17bad_function_call") {
            const std::string_view spelling=name=="_ZTSSt9exception"?"St9exception":"St17bad_function_call";
            if(section.bytes.size()!=spelling.size()+1||section.bytes.back()!=0||
               !std::equal(spelling.begin(),spelling.end(),section.bytes.begin()))
                return reject("unexpected RTTI type-name payload");
        }
    }
    std::set<std::string_view> imports,definitions,local_literals,used_imports;
    std::map<std::string_view,uint32_t> object_symbols;
    size_t text_sections=0,rodata_sections=0,eh_sites=0,pc32=0,plt32=0,abs64=0;
    for(uint32_t i=1;i<object.sections.size();++i) {
        const auto& section=object.sections[i];
        if(section.kind==SectionKind::Text) {
            ++text_sections;
            if(section.size!=0x35d||section.group!=native::object::kNoGroup)return reject("unexpected exception text extent");
        }
        else if(section.kind==SectionKind::Rodata)++rodata_sections;
        else if(section.size&&(section.kind!=SectionKind::Metadata&&section.kind!=SectionKind::MetadataStrings))
            return reject("unexpected writable, TLS, lifecycle or other loaded material");
        for(const auto& rel:section.relocations) {
            if(rel.symbol>=object.symbols.size())return reject("invalid relocation symbol");
            const auto name=object.symbol_name(rel.symbol);
            if(imports_expected.count(name))used_imports.insert(name);
            if(rel.type==native::object::R_X86_64_TPOFF32||name==kSelectedEhTop) {
                if(!selected_eh_top_site(object,section,rel))return reject("unexpected exception EH TLS relocation");
                ++eh_sites;
            } else if(section.kind==SectionKind::Text) {
                if(rel.type==native::object::R_X86_64_PC32)++pc32;
                else if(rel.type==native::object::R_X86_64_PLT32)++plt32;
                else return reject("unexpected exception text relocation");
            } else if(section.kind==SectionKind::Rodata) {
                if(rel.type!=native::object::R_X86_64_64)return reject("unexpected exception rodata relocation");
                ++abs64;
            } else return reject("unexpected relocation section");
        }
    }
    if(text_sections!=1||rodata_sections!=5||eh_sites!=30||pc32!=8||plt32!=16||abs64!=13)
        return reject("unexpected exception text/rodata relocation closure");
    for(uint32_t n=1;n<object.symbols.size();++n) {
        const auto& sym=object.symbols[n];const std::string_view name=object.symbol_name(n);
        if(sym.binding==Binding::Local) {
            if(sym.type!=SymbolType::Object||sym.section>=object.sections.size()||
               object.sections[sym.section].kind!=SectionKind::Rodata||
               object.sections[sym.section].group!=native::object::kNoGroup||
               !local_literals.insert(name).second)return reject("unexpected local exception symbol "+std::string(name));
            const auto& section=object.sections[sym.section];
            const std::string_view expected=name=="@__strlit__1"?std::string_view("std::exception"):
                  name=="@__strlit__2"?std::string_view("std::bad_function_call"):std::string_view();
            if(expected.empty()||sym.size!=expected.size()+1||sym.value>section.bytes.size()||
               sym.size>section.bytes.size()-sym.value||
               !std::equal(expected.begin(),expected.end(),section.bytes.begin()+sym.value)||
               section.bytes[sym.value+expected.size()]!=0)return reject("unexpected exception literal extent");
            continue;
        }
        if(sym.section==native::object::kUndefinedSection) {
            if(sym.binding!=Binding::Global||sym.visibility!=Visibility::Default||
               !imports_expected.count(name)||(name==kSelectedEhTop&&!selected_eh_top_import(object,n))||!imports.insert(name).second)
                return reject("unproved external import "+std::string(name));
            continue;
        }
        if(sym.visibility!=Visibility::Default||sym.section>=object.sections.size()||!sym.size||
           sym.value>object.sections[sym.section].size||sym.size>object.sections[sym.section].size-sym.value||
           !definitions.insert(name).second)return reject("unexpected or malformed exception definition "+std::string(name));
        const auto& section=object.sections[sym.section];
        if(functions.count(name)) {
            if(sym.binding!=Binding::Global||sym.type!=SymbolType::Function||section.kind!=SectionKind::Text||
               section.group!=native::object::kNoGroup)return reject("unexpected exception function definition");
        } else if(tables.count(name)) {
            if(sym.binding!=Binding::Global||sym.type!=SymbolType::Object||section.kind!=SectionKind::Rodata||
               section.group!=native::object::kNoGroup||sym.size!=40)return reject("unexpected exception vtable definition");
            object_symbols.emplace(name,n);
        } else if(weak.count(name)) {
            if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Object||section.kind!=SectionKind::Rodata||
               sym.value||sym.size!=weak.at(name)||section.group!=group_indices.at(name)||
               object.groups[section.group].signature!=n)return reject("unexpected RTTI definition");
            object_symbols.emplace(name,n);
        } else return reject("unexpected exception export "+std::string(name));
    }
    if(imports!=imports_expected||used_imports!=imports_expected||definitions.size()!=functions.size()+tables.size()+weak.size()||
       local_literals.size()!=2||object_symbols.size()!=tables.size()+weak.size())return reject("missing exact exception ABI identity closure");
    // Validate the named vtable/RTTI pointer slots, not just their sizes.
    using Slot=std::pair<std::string_view,int64_t>;
    const auto slots=[&](std::string_view name,const std::vector<Slot>& wanted,uint64_t first_offset) {
        const auto& sym=object.symbols[object_symbols.at(name)];
        const auto& section=object.sections[sym.section];
        unsigned seen=0;
        if(first_offset && (sym.value>section.bytes.size()||first_offset>section.bytes.size()-sym.value||
            std::any_of(section.bytes.begin()+sym.value,section.bytes.begin()+sym.value+first_offset,[](uint8_t b){return b!=0;})))
            return false;
        for(const auto& rel:section.relocations)if(rel.offset>=sym.value&&rel.offset-sym.value<sym.size) {
            const auto off=rel.offset-sym.value;
            if(off<first_offset||(off-first_offset)%8)return false;
            const size_t n=(off-first_offset)/8;
            if(n>=wanted.size()||(seen&(1u<<n))||object.symbol_name(rel.symbol)!=wanted[n].first||rel.addend!=wanted[n].second)return false;
            seen|=1u<<n;
        }
        return seen==(1u<<wanted.size())-1;
    };
    if(!slots("_ZTVSt9exception",{{"_ZTISt9exception",0},{"_ZNSt9exceptionD1Ev",0},{"_ZNSt9exceptionD0Ev",0},{"_ZNKSt9exception4whatEv",0}},8)||
       !slots("_ZTVSt17bad_function_call",{{"_ZTISt17bad_function_call",0},{"_ZNSt17bad_function_callD1Ev",0},{"_ZNSt17bad_function_callD0Ev",0},{"_ZNKSt17bad_function_call4whatEv",0}},8)||
       !slots("_ZTISt9exception",{{"_ZTVN10__cxxabiv117__class_type_infoE",16},{"_ZTSSt9exception",0}},0)||
       !slots("_ZTISt17bad_function_call",{{"_ZTVN10__cxxabiv120__si_class_type_infoE",16},{"_ZTSSt17bad_function_call",0},{"_ZTISt9exception",0}},0)||
       !slots("_ZTSSt9exception",{},0)||!slots("_ZTSSt17bad_function_call",{},0))
        return reject("exception vtable/RTTI pointer slot identity mismatch");
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=definitions.size())
        return reject("required GNU32 index does not cover exact exception definitions");
    std::set<std::string_view> indexed;
    for(const auto& entry:index.entries)
        if(entry.member!=0||!definitions.count(entry.name)||!indexed.insert(entry.name).second)return reject("index/member definition mismatch: "+entry.name);
    member_count=1;return true;
}
bool validate_native_sdk_platform_archive(const std::vector<uint8_t>& bytes,
                                         uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why){error="native freestanding platform archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    // Each selected descriptor/metadata wrapper makes exactly one call to
    // the private Linux kernel trampoline with a fixed syscall number.
    struct LinuxOperation {
        std::string_view name;
        uint32_t number, extent, load_offset, call_offset;
    };
    static constexpr LinuxOperation operations[]={
        {"cx_linux_openat",257,46,20,36},
        {"cx_linux_fcntl",72,98,55,83},
        {"cx_linux_flock",73,45,14,35},
        {"cx_linux_fstat",5,45,14,35},
        {"cx_linux_fstatat",262,46,20,36},
        {"cx_linux_fchmod",91,45,14,35},
        {"cx_linux_memfd_create",319,45,14,35},
        {"cx_linux_read",0,43,17,33},
        {"cx_linux_write",1,46,17,36},
        {"cx_linux_pread",17,46,20,36},
        {"cx_linux_close",3,44,11,34},
        {"cx_linux_lseek",8,46,17,36},
        {"cx_linux_fsync",74,44,11,34},
        {"cx_linux_ftruncate",77,45,14,35},
        {"cx_linux_access",21,45,14,35},
        {"cx_linux_getcwd",79,45,14,35},
        {"cx_linux_chdir",80,44,11,34},
        {"cx_linux_unlink",87,44,11,34},
        {"cx_linux_readlink",89,46,17,36},
        {"cx_linux_pipe2",293,45,14,35},
        {"cx_linux_dup2",33,45,14,35},
        {"cx_linux_isatty",16,53,19,43},
        {"cx_linux_getpid",39,43,8,33},
        {"cx_linux_getppid",110,43,8,33},
        {"cx_linux_getuid",102,43,8,33},
        {"cx_linux_geteuid",107,43,8,33},
        {"cx_linux_getgid",104,43,8,33},
        {"cx_linux_getegid",108,43,8,33},
        {"cx_linux_getrandom",318,46,17,36},
        {"cx_linux_waitpid",61,46,17,36},
        {"cx_linux_kill",62,45,14,35},
        {"cx_linux_gettid",186,43,8,33},
        {"cx_linux_tgkill",234,46,17,36},
        {"cx_linux_signal",13,184,121,146},
        {"cx_linux_poll",7,46,17,36},
        {"cx_linux_execve",59,46,17,36},
        {"cx_linux_getdents64",217,46,17,36},
        {"cx_linux_chmod",90,45,14,35},
        {"cx_linux_chmod_nofollow",452,53,11,43},
        {"cx_linux_inotify_init1",294,44,11,34},
        {"cx_linux_inotify_add_watch",254,46,17,36},
        {"cx_linux_set_parent_signal",157,47,16,37},
        {"cx_linux_setpgid",109,45,14,35},
        {"cx_linux_fork",57,43,8,33},
        {"cx_linux_exit_group",231,44,11,34},
        {"cx_linux_map_file",9,93,66,83},
        {"cx_linux_unmap_file",11,45,14,35},
        {"cx_linux_sync_file",26,48,14,38},
        {"cx_linux_willneed",221,49,17,39},
        {"cx_linux_socket",41,178,135,163},
        {"cx_linux_socketpair",53,139,94,122},
        {"cx_linux_connect",42,46,17,36},
        {"cx_linux_bind",49,46,17,36},
        {"cx_linux_listen",50,45,14,35},
        {"cx_linux_accept4",288,46,20,36},
        {"cx_linux_getsockname",51,46,17,36},
        {"cx_linux_getsockopt",55,143,104,133},
        {"cx_linux_setsockopt",54,143,104,133},
        {"cx_linux_shutdown",48,45,14,35},
        {"cx_linux_sendto",44,43,27,33},
        {"cx_linux_recvfrom",45,43,27,33},
        {"cx_linux_recvmsg",47,46,17,36},
    };
    std::set<std::string_view> expected={
      "_ZN2cx6native20read_executable_pathEPcm","_ZN2cx6native13is_executableEPKcm",
      "_ZN2cx6native15open_read_inputEPKcm","_ZN2cx6native19set_executable_modeEPKcm",
      "_ZN2cx6native18regular_input_infoEiRNS0_16RegularInputInfoE",
      "_ZN2cx6native12open_captureEPKcm","_ZN2cx6native13close_captureERi",
      "_ZN2cx6native19remove_capture_fileEPKcm","_ZN2cx6native24remove_capture_directoryEPKcm",
      "_ZN2cx6native26output_destination_allowedEPKcm","_ZN2cx6native21publish_staged_outputEPKcmS2_m",
      "_ZN2cx6native20retain_output_backupEPKcmS2_m",
      "_ZN2cx6native21read_stack_soft_limitERy","_ZN2cx6native17read_monotonic_nsERy",
      "_ZN2cx6native16read_realtime_nsERy",
      "_ZN2cx6native21read_realtime_secondsERx","_ZN2cx6native17read_peak_rss_kibERy"};
    for(const auto& op:operations)expected.insert(op.name);
    // Spawn consists of the public entry and eight private helpers. Each
    // call names either kernel (0) or a one-based entry in this table.
    struct SpawnCall { uint16_t offset; uint8_t target; };
    struct SpawnPart { std::string_view name; uint16_t extent, count; SpawnCall calls[10]; };
    static constexpr SpawnPart spawn[]={
        {"_ZN12_GLOBAL__N_18conflictEPKN2cx6native12spawn_detail6actionEi", 92, 0, {}},
        {"_ZN12_GLOBAL__N_114reserve_writerEPKN2cx6native12spawn_detail6actionEi", 213, 3, {{37,1},{116,0},{168,0}}},
        {"_ZN12_GLOBAL__N_18redirectEii", 176, 3, {{53,0},{96,0},{163,0}}},
        {"_ZN12_GLOBAL__N_113apply_actionsEPKN2cx6native12spawn_detail6actionE", 503, 7, {{59,3},{118,0},{185,0},{244,0},{330,0},{373,0},{429,0}}},
        {"_ZN12_GLOBAL__N_114reset_handlersEv", 236, 2, {{113,0},{191,0}}},
        {"_ZN12_GLOBAL__N_117execute_candidateEPKcS1_PKPcS4_", 657, 2, {{142,0},{539,0}}},
        {"_ZN12_GLOBAL__N_113failed_launchEll", 115, 2, {{51,0},{105,0}}},
        {"_ZN12_GLOBAL__N_112launch_childEPKcS1_PKN2cx6native12spawn_detail6actionEPKPcSA_il", 387, 9, {{87,0},{144,0},{198,0},{207,5},{227,4},{279,0},{315,6},{332,7},{373,0}}},
        {"cx_linux_spawn", 623, 10, {{84,0},{121,2},{173,0},{219,0},{273,8},{316,0},{362,0},{412,0},{465,0},{520,0}}},
    };
    constexpr std::string_view spawn_export="cx_linux_spawn";
    constexpr std::string_view trampoline="_ZN12_GLOBAL__N_16kernelElllllll";
    expected.insert(spawn_export);
    unsigned spawn_parts=0;
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=4 || members[0].name!="platform.obj" || members[1].name!="physmem.obj" ||
       members[2].name!="system.obj" || members[3].name!="loopback.obj")
        return reject("requires platform.obj, physmem.obj, system.obj then loopback.obj");
    const auto& member=members[0];
    if(!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)return reject("invalid member extent");
    ObjectFile object;object.path=member.name;
    const auto first=bytes.begin()+member.offset;
    if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))return reject(why);
    if(object.architecture!=target_model::Architecture::X86_64)return reject("expected x86-64 ELF object");
    native::link::LinkInputValidationStats checked;
    if(!native::link::validate_x86_link_input(object,checked,why))return reject(why);
    if(!object.groups.empty())return reject("unexpected COMDAT material");
    for(const auto& section:object.sections) {
        if(section.kind==SectionKind::InitArray||section.kind==SectionKind::FiniArray||section.kind==SectionKind::TlsData||
           section.kind==SectionKind::TlsBss||((section.kind==SectionKind::Data||section.kind==SectionKind::Bss)&&section.size))
            return reject("unexpected writable, lifecycle or TLS material");
        for(const auto& rel:section.relocations)
            if(section.kind!=SectionKind::Text||
               (rel.type!=native::object::R_X86_64_PC32&&rel.type!=native::object::R_X86_64_PLT32))
                return reject("unexpected platform relocation");
    }
    std::set<std::string_view> definitions;
    unsigned literal_mask=0;
    constexpr std::string_view restorer="_ZN12_GLOBAL__N_120restore_signal_frameEv";
    uint32_t signal_text=0,frame_text=0,frame_symbol=0;
    for(uint32_t n=1;n<object.symbols.size();++n) {
        const auto& sym=object.symbols[n];const std::string_view name=object.symbol_name(n);
        if(sym.section==native::object::kUndefinedSection||sym.section>=object.sections.size())
            return reject("unproved external or unbounded symbol "+std::string(name));
        const auto& section=object.sections[sym.section];
        // The naked restorer emits one unnamed local .text section symbol
        // for its unwind row. The ELF reader leaves unwind data nonloaded.
        if(sym.type==SymbolType::Section) {
            if(frame_text || sym.binding!=Binding::Local || sym.visibility!=Visibility::Default ||
               !name.empty() || sym.value || sym.size || section.kind!=SectionKind::Text ||
               std::string_view(object.string(section.name))!=".text")
                return reject("unexpected signal frame section symbol");
            frame_text=sym.section;
            continue;
        }
        if(!sym.size||sym.value>section.size||sym.size>section.size-sym.value)return reject("unbounded symbol extent");
        for(unsigned i=0;i<std::size(spawn);++i)if(name==spawn[i].name) {
            const auto& part=spawn[i];
            const auto binding=name==spawn_export?Binding::Global:Binding::Local;
            if((spawn_parts&(1u<<i)) || sym.binding!=binding || sym.visibility!=Visibility::Default ||
               sym.type!=SymbolType::Function || section.kind!=SectionKind::Text || sym.size!=part.extent ||
               sym.value>section.bytes.size() || sym.size>section.bytes.size()-sym.value)
                return reject("unexpected spawn symbol identity/extent "+std::string(name));
            spawn_parts|=1u<<i;
            unsigned seen=0;
            for(const auto& rel:section.relocations) {
                if(rel.offset<sym.value || rel.offset-sym.value>=sym.size)continue;
                unsigned k=0;
                while(k<part.count && part.calls[k].offset!=rel.offset-sym.value)++k;
                if(k==part.count || (seen&(1u<<k)) || rel.type!=native::object::R_X86_64_PLT32 ||
                   rel.addend!=-4 || rel.symbol>=object.symbols.size() || section.bytes[rel.offset-1]!=0xe8)
                    return reject("unexpected spawn callsite "+std::string(name));
                const auto target=part.calls[k].target;
                const auto wanted=target?spawn[target-1].name:trampoline;
                const auto& callee=object.symbols[rel.symbol];
                if(callee.section!=sym.section || callee.binding!=Binding::Local ||
                   callee.type!=SymbolType::Function || object.symbol_name(rel.symbol)!=wanted)
                    return reject("unexpected spawn call target "+std::string(name));
                seen|=1u<<k;
            }
            if(seen!=(1u<<part.count)-1)return reject("incomplete spawn operations "+std::string(name));
        }
        if(name==restorer) {
            // mov $15,%rax; syscall; ud2. No prologue, stack adjustment or return.
            constexpr uint8_t code[]={0x48,0xc7,0xc0,15,0,0,0,0x0f,0x05,0x0f,0x0b};
            if(frame_symbol || sym.binding!=Binding::Local || sym.type!=SymbolType::Function ||
               sym.visibility!=Visibility::Default || section.kind!=SectionKind::Text ||
               sym.size!=sizeof(code) || sym.value>section.bytes.size() || sym.size>section.bytes.size()-sym.value ||
               !std::equal(std::begin(code),std::end(code),section.bytes.begin()+sym.value))
                return reject("unexpected Linux signal restorer");
            for(const auto& rel:section.relocations)
                if(rel.offset>=sym.value && rel.offset-sym.value<sym.size)
                    return reject("unexpected Linux signal restorer relocation");
            frame_symbol=n;
        }
        if(sym.binding==Binding::Local) {
            if((sym.type!=SymbolType::Function||section.kind!=SectionKind::Text)&&
               (sym.type!=SymbolType::Object||section.kind!=SectionKind::Rodata))
                return reject("unexpected local platform material");
            // Actual provider ELF has exactly these four emitted
            // path/stage literals. Preserve the old self-executable
            // identity check at its new physical symbol, and validate
            // every newly observed readonly path fragment by identity,
            // length and bytes. No arbitrary compiler-literal allowance.
            std::string_view literal;
            unsigned bit=0;
            if(name=="@__strlit__1"){literal="./";bit=1;}
            else if(name=="@__constexpr_template__1"){literal=".cxc-output-";bit=2;}
            else if(name=="@__constexpr_template__2"){literal="/payload";bit=4;}
            else if(name=="@__strlit__2"){literal="/proc/self/exe";bit=8;}
            if(bit) {
                if((literal_mask&bit)||sym.type!=SymbolType::Object||sym.size!=literal.size()+1||
                   sym.value>section.bytes.size()||sym.size>section.bytes.size()-sym.value||
                   !std::equal(literal.begin(),literal.end(),section.bytes.begin()+sym.value)||
                   section.bytes[sym.value+literal.size()]!=0)
                    return reject("unexpected platform literal extent or bytes "+std::string(name));
                literal_mask|=bit;
            } else {
                const auto prefix=[&](std::string_view p){
                    return name.size()>=p.size()&&std::equal(p.begin(),p.end(),name.begin());
                };
                if(prefix("@__strlit__")||prefix("@__constexpr_template__"))
                    return reject("unexpected platform literal identity "+std::string(name));
            }
            continue;
        }
        if(sym.binding!=Binding::Global||sym.visibility!=Visibility::Default||sym.type!=SymbolType::Function||
           section.kind!=SectionKind::Text||!expected.count(name)||!definitions.insert(name).second)
            return reject("unexpected or non-callable export "+std::string(name));
        for(const auto& op:operations)if(name==op.name) {
            if(sym.size!=op.extent || sym.value>section.bytes.size() || sym.size>section.bytes.size()-sym.value)
                return reject("unexpected Linux operation extent "+std::string(name));
            const auto* text=section.bytes.data()+sym.value;
            const auto* load=text+op.load_offset;
            // mov edi, imm32, except read (xor edi, edi).
            if(op.number==0 ? (load[0]!=0x33 || load[1]!=0xff) :
                (load[0]!=0xbf || load[1]!=(op.number&255u) || load[2]!=(op.number>>8) || load[3] || load[4]))
                return reject("unexpected Linux operation number "+std::string(name));
            // Pin syscall suboperations with narrower contracts. The map
            // provider checks the protection mask and both sharing modes
            // before calling the kernel with a null address hint.
            static constexpr uint8_t map_guard[]={
                0x48,0x83,0xe6,0xfc,0x85,0xf6,0x75,0x0b,0x83,0xfa,0x01,0x74,0x0f,
                0x83,0x7d,0xe8,0x02,0x74,0x09,0x48,0xc7,0xc0,0xea,0xff,0xff,0xff,0xeb,0x26};
            static constexpr uint8_t nofollow[]={0x41,0xb8,0,1,0,0};
            static constexpr uint8_t willneed[]={0x41,0xb8,3,0,0,0};
            static constexpr uint8_t parent_signal[]={0xbe,1,0,0,0};
            static constexpr uint8_t sync[]={0xb9,4,0,0,0};
            if((op.number==9 && (!std::equal(std::begin(map_guard),std::end(map_guard),text+25) ||
                                 text[61]!=0x33 || text[62]!=0xf6)) ||
               (op.number==452 && !std::equal(std::begin(nofollow),std::end(nofollow),text+26)) ||
               (op.number==221 && !std::equal(std::begin(willneed),std::end(willneed),text+22)) ||
               (op.number==157 && !std::equal(std::begin(parent_signal),std::end(parent_signal),text+8)) ||
               (op.number==26 && !std::equal(std::begin(sync),std::end(sync),text+19)))
                return reject("unexpected Linux suboperation "+std::string(name));
            // Linux x86-64 socket creation validates AF_UNIX/INET/INET6,
            // stream/datagram types and protocol before calling the kernel.
            // The pair variant accepts only AF_UNIX and protocol zero.
            static constexpr uint8_t socket_family[]={
                0x83,0xfb,1,0x74,0x16,0x83,0xfb,2,0x74,0x11,0x83,0xfb,10,0x74,0x0c,
                0x48,0xc7,0xc0,0x9f,0xff,0xff,0xff,0xe9,0x7a,0,0,0};
            static constexpr uint8_t pair_family[]={
                0x83,0xfb,1,0x74,9,0x48,0xc7,0xc0,0x9f,0xff,0xff,0xff,0xeb,0x59};
            static constexpr uint8_t socket_type[]={
                0x4d,0x8b,0xc4,0x49,0x81,0xe0,0xff,0xf7,0xf7,0xff,0x44,0x89,0x45,0xf8,
                0x83,0x7d,0xf8,1,0x74,15,0x83,0x7d,0xf8,2,0x74,9,
                0x48,0xc7,0xc0,0xa2,0xff,0xff,0xff,0xeb};
            static constexpr uint8_t socket_protocol[]={
                0x57,0x45,0x85,0xed,0x74,0x2a,0x83,0xfb,1,0x74,0x1c,0x83,0x7d,0xf8,1,
                0x75,9,0xc7,0x45,0xf0,6,0,0,0,0xeb,7,0xc7,0x45,0xf0,17,0,0,0,
                0x44,0x3b,0x6d,0xf0,0x74,9,0x48,0xc7,0xc0,0xa3,0xff,0xff,0xff,0xeb,0x28};
            static constexpr uint8_t pair_protocol[]={
                0x36,0x45,0x85,0xed,0x74,9,0x48,0xc7,0xc0,0xa3,0xff,0xff,0xff,0xeb,0x28};
            // The option guard bounds the shift, then checks the allowed
            // SOL_SOCKET bit mask. The only TCP-level option is TCP_NODELAY.
            static constexpr uint8_t option_range[]={
                0x83,0xfe,1,0x75,0x2f,0x8b,0xd2,0x83,0xfa,21,0x77,0x1f,0x44,0x8b,0x45,0xe8,
                0x49,0x8b,0xc8,0x41,0xb8,1,0,0,0,0x49,0xd3,0xe0,0x45,0x8b,0xc0,0x41,0x81,0xe0};
            static constexpr uint8_t option_test[]={
                0x45,0x85,0xc0,0x75,0x1d,0x48,0xc7,0xc0,0xa4,0xff,0xff,0xff,0xeb,0x40,
                0x83,0x7d,0xf0,6,0x75,5,0x83,0xfa,1,0x74,9,0x48,0xc7,0xc0,0xa4,0xff,0xff,0xff,0xeb,0x2c};
            if((op.number==41 && (!std::equal(std::begin(socket_family),std::end(socket_family),text+22) ||
                                  !std::equal(std::begin(socket_type),std::end(socket_type),text+49) ||
                                  !std::equal(std::begin(socket_protocol),std::end(socket_protocol),text+83))) ||
               (op.number==53 && (!std::equal(std::begin(pair_family),std::end(pair_family),text+27) ||
                                  !std::equal(std::begin(socket_type),std::end(socket_type),text+41) ||
                                  !std::equal(std::begin(pair_protocol),std::end(pair_protocol),text+75))) ||
               ((op.number==54 || op.number==55) &&
                (!std::equal(std::begin(option_range),std::end(option_range),text+25) ||
                 text[59]!=(op.number==54?4:0x14) || text[60] ||
                 text[61]!=(op.number==54?0x30:0x32) || text[62] ||
                 !std::equal(std::begin(option_test),std::end(option_test),text+63))))
                return reject("unexpected Linux socket policy "+std::string(name));
            unsigned calls=0,frames=0;
            if(op.number==13)signal_text=sym.section;
            for(const auto& rel:section.relocations) {
                if(rel.offset<sym.value || rel.offset-sym.value>=sym.size)continue;
                if(op.number==13 && rel.offset-sym.value==76) {
                    if(rel.type!=native::object::R_X86_64_PC32 || rel.addend!=-4 ||
                       !frame_symbol || rel.symbol!=frame_symbol ||
                       text[73]!=0x4c || text[74]!=0x8d || text[75]!=0x05)
                        return reject("unexpected Linux signal restorer reference");
                    ++frames;
                    continue;
                }
                if(rel.offset-sym.value!=op.call_offset || rel.type!=native::object::R_X86_64_PLT32 ||
                   rel.addend!=-4 || rel.symbol>=object.symbols.size() ||
                   std::string_view(object.symbol_name(rel.symbol))!="_ZN12_GLOBAL__N_16kernelElllllll" ||
                   object.symbols[rel.symbol].binding!=Binding::Local ||
                   object.symbols[rel.symbol].type!=SymbolType::Function ||
                   object.symbols[rel.symbol].section!=sym.section || text[op.call_offset-1]!=0xe8)
                    return reject("unexpected Linux operation callsite "+std::string(name));
                ++calls;
            }
            if(calls!=1 || frames!=(op.number==13?1u:0u))
                return reject("missing Linux operation call or reference "+std::string(name));
        }
    }
    if(spawn_parts!=(1u<<std::size(spawn))-1)return reject("missing spawn operation");
    if(!signal_text || signal_text!=frame_text || !frame_symbol || object.symbols[frame_symbol].section!=signal_text)
        return reject("missing Linux signal frame");
    if(definitions!=expected||literal_mask!=15)return reject("exact platform callable/literal closure is missing");
    // The second member is the actual finite Linux x64 RAM query, not
    // a new general sysinfo/POSIX facility. Exact private helper identities,
    // extent and callsites are independent of the original path provider.
    const auto& ram_member=members[1];
    if(!ram_member.size||ram_member.offset>bytes.size()||ram_member.size>bytes.size()-ram_member.offset)
        return reject("invalid physical memory member extent");
    ObjectFile ram;ram.path=ram_member.name;
    const auto ram_first=bytes.begin()+ram_member.offset;
    if(!native::object::decode_elf_object(std::vector<uint8_t>(ram_first,ram_first+ram_member.size),ram,why))return reject(why);
    native::link::LinkInputValidationStats ram_checked;
    if(ram.architecture!=target_model::Architecture::X86_64||!native::link::validate_x86_link_input(ram,ram_checked,why))
        return reject("invalid physical memory ELF "+why);
    if(!ram.groups.empty()||ram.symbols.size()!=4)return reject("unexpected physical memory symbol/group closure");
    constexpr std::string_view ram_export="cxcrt_physical_memory_bytes";
    constexpr std::string_view kernel="_ZN12_GLOBAL__N_16kernelElllllll";
    constexpr std::string_view multiply="_ZN2cx6native6detailL29checked_physical_memory_bytesEyj";
    struct RamSymbol {std::string_view name;Binding binding;uint64_t value,size;};
    const std::array<RamSymbol,3> ram_symbols={{{ram_export,Binding::Global,0,199},
        {kernel,Binding::Local,0xd0,106},{multiply,Binding::Local,0x140,43}}};
    std::set<std::string_view> ram_seen;
    uint32_t ram_text=0;
    for(uint32_t n=1;n<ram.symbols.size();++n) {
        const auto& sym=ram.symbols[n];const std::string_view name=ram.symbol_name(n);
        const auto want=std::find_if(ram_symbols.begin(),ram_symbols.end(),[&](const RamSymbol& v){return v.name==name;});
        if(want==ram_symbols.end()||!ram_seen.insert(name).second||sym.binding!=want->binding||
           sym.type!=SymbolType::Function||sym.visibility!=Visibility::Default||sym.value!=want->value||
           sym.size!=want->size||!sym.section||sym.section>=ram.sections.size()||
           ram.sections[sym.section].kind!=SectionKind::Text||(ram_text&&ram_text!=sym.section))
            return reject("unexpected physical memory symbol identity/extent "+std::string(name));
        ram_text=sym.section;
    }
    if(!ram_text||ram_seen.size()!=ram_symbols.size())return reject("missing physical memory callable closure");
    for(uint32_t i=0;i<ram.sections.size();++i) {
        const auto& section=ram.sections[i];
        if(i==ram_text) {
            if(section.size!=0x16b||section.align!=16||section.bytes.size()!=section.size||
               section.group!=native::object::kNoGroup||section.relocations.size()!=2)
                return reject("unexpected physical memory text extent");
            unsigned mask=0;
            for(const auto& rel:section.relocations) {
                const auto bit=rel.offset==0xa8?1u:rel.offset==0xc1?2u:0u;
                if(!bit||(mask&bit)||rel.symbol>=ram.symbols.size()||
                   ram.symbol_name(rel.symbol)!=(bit==1?kernel:multiply)||
                   rel.type!=native::object::R_X86_64_PLT32||rel.addend!=-4||
                   section.bytes[rel.offset-1]!=0xe8||section.bytes[rel.offset]||section.bytes[rel.offset+1]||
                   section.bytes[rel.offset+2]||section.bytes[rel.offset+3])
                    return reject("unexpected physical memory local call relocation");
                mask|=bit;
            }
            if(mask!=3)return reject("missing physical memory local call closure");
        } else if((section.kind!=SectionKind::Null&&section.kind!=SectionKind::Metadata&&section.kind!=SectionKind::MetadataStrings)||
                  section.size||!section.relocations.empty()||section.group!=native::object::kNoGroup)
            return reject("unexpected physical memory other material");
    }
    std::map<std::string,size_t> providers;
    for(const auto& name:definitions)providers.emplace(std::string(name),0);
    if(!providers.emplace(std::string(ram_export),1).second)
        return reject("duplicate physical memory export");
    if(!validate_foundation_member(bytes,members[2],2,kSystemExports,false,providers,why) ||
       !validate_foundation_member(bytes,members[3],3,kNetworkExports,false,providers,why))
        return reject(why);
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=providers.size())
        return reject("required GNU32 index does not cover actual definitions");
    for(const auto& entry:index.entries) {
        auto pos=providers.find(entry.name);
        if(pos==providers.end()||pos->second!=entry.member)
            return reject("index/member definition mismatch: "+entry.name);
        providers.erase(pos);
    }
    member_count=members.size();return true;
}
bool validate_native_sdk_process_archive(const std::vector<uint8_t>& bytes,
                                        uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why){error="native freestanding process archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=1||members[0].name!="process.obj")return reject("requires exactly actual process.obj");
    const auto& member=members[0];
    if(!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)return reject("invalid member extent");
    ObjectFile object;object.path=member.name;const auto first=bytes.begin()+member.offset;
    if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))return reject(why);
    if(object.architecture!=target_model::Architecture::X86_64)return reject("expected x86-64 ELF object");
    native::link::LinkInputValidationStats checked;
    if(!native::link::validate_x86_link_input(object,checked,why))return reject(why);
    if(!object.groups.empty())return reject("unexpected COMDAT material");

    // Actual CP117 Native process provider physical role. Preserve the
    // interpreter callable and admit only the four measured formal exports.
    // No generic relocation/import policy, and no hash or opaque image check.
    struct ExpectedSymbol {std::string_view name;uint64_t value,size;bool global,text;};
    constexpr ExpectedSymbol expected_symbols[]={
        {"_ZN12_GLOBAL__N_115valid_argumentsEPKPKcPKmm",0x0,290,false,true},
        {"_ZN12_GLOBAL__N_117valid_environmentEPKPKcm",0x130,85,false,true},
        {"_ZN12_GLOBAL__N_123canonical_absolute_pathEPKcm",0x350,284,false,true},
        {"_ZN12_GLOBAL__N_113compiler_pathEPKcm",0x470,141,false,true},
        {"_ZN12_GLOBAL__N_16littleEPKhj",0x500,85,false,true},
        {"_ZN12_GLOBAL__N_112bounded_readElmmPhm",0x560,101,false,true},
        {"_ZN12_GLOBAL__N_110formal_pieElRKN15cxc_native_exec10KernelStatEPKh",0x5d0,1412,false,true},
        {"_ZN12_GLOBAL__N_118open_formal_pinnedEPKc",0xb60,177,false,true},
        {"_ZN12_GLOBAL__N_18same_argEPKcmS1_m",0xc20,81,false,true},
        {"_ZN12_GLOBAL__N_122matches_directory_statERKN15cxc_native_exec10KernelStatE",0xc80,163,false,true},
        {"_ZN12_GLOBAL__N_118directory_identityEiPKcmm",0xd30,259,false,true},
        {"_ZN12_GLOBAL__N_111formal_argvEPKPKcPKmmN2cx6native21FormalCompilerCaptureES1_",0xe40,1358,false,true},
        {"_ZN12_GLOBAL__N_112launch_errorEiili",0x1390,155,false,true},
        {"_ZN12_GLOBAL__N_119open_formal_captureEiPKc",0x1430,126,false,true},
        {"_ZN15cxc_native_execL11open_pinnedEiPKc",0x2050,124,false,true},
        {"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl",0x20d0,38,false,true},
        {"_ZN12_GLOBAL__N_16kernelElllllll",0x2100,106,false,true},
        {"_ZN15cxc_native_execL14execute_pinnedElPKPKcS3_",0x2170,59,false,true},
        {"_ZN2cx2rtL24decode_linux_wait_statusEi",0x21b0,55,false,true},
        {"_ZN15cxc_native_execL18open_pinned_headerEiPKcRNS_10KernelStatEPh",0x21f0,484,false,true},
        {"_ZN12_GLOBAL__N_121cxc_native_descriptor7replaceEii",0x23e0,128,false,true},
        {"_ZN12_GLOBAL__N_121cxc_native_descriptor11interruptedEv",0x2460,13,false,true},
        {"_ZN12_GLOBAL__N_17invalidE",0x0,4,false,false},
        {"_ZN12_GLOBAL__N_113child_missingE",0x4,4,false,false},
        {"_ZN12_GLOBAL__N_18max_argsE",0x8,8,false,false},
        {"_ZN12_GLOBAL__N_115max_environmentE",0x10,8,false,false},
        {"_ZN12_GLOBAL__N_114max_arg_extentE",0x18,8,false,false},
        {"_ZN12_GLOBAL__N_115max_argv_extentE",0x20,8,false,false},
        {"@__constexpr_template__1",0x28,9,false,false},
        {"@__constexpr_template__2",0x31,28,false,false},
        {"@__strlit__1",0x4d,17,false,false},
        {"@__strlit__2",0x5e,10,false,false},
        {"@__strlit__3",0x68,7,false,false},
        {"@__strlit__4",0x6f,4,false,false},
        {"@__strlit__5",0x73,8,false,false},
        {"@__strlit__6",0x7b,7,false,false},
        {"@__strlit__7",0x82,9,false,false},
        {"@__strlit__8",0x8b,10,false,false},
        {"@__strlit__9",0x95,12,false,false},
        {"@__strlit__10",0xa1,21,false,false},
        {"@__strlit__11",0xb6,15,false,false},
        {"@__strlit__12",0xc5,21,false,false},
        {"@__strlit__13",0xda,3,false,false},
        {"@__strlit__14",0xdd,3,false,false},
        {"@__strlit__15",0xe0,15,false,false},
        {"@__strlit__16",0xef,11,false,false},
        {"@__strlit__17",0xfa,16,false,false},
        {"@__strlit__18",0x10a,15,false,false},
        {"@__strlit__19",0x119,11,false,false},
        {"@__strlit__20",0x124,16,false,false},
        {"@__strlit__21",0x134,9,false,false},
        {"@__strlit__22",0x13d,11,false,false},
        {"@__constexpr_template__3",0x148,24,false,false},
        {"@__strlit__23",0x160,1,false,false},
        {"_ZN2cx6native25run_interpreter_componentEPKPKcPKmmS4_mRiRNS0_20ComponentLaunchStageE",0x190,442,true,true},
        {"_ZN2cx6native29FormalCompilerOutputDirectoryD2Ev",0x14b0,64,true,true},
        {"_ZN2cx6native29FormalCompilerOutputDirectoryD1Ev",0x14f0,64,true,true},
        {"_ZN2cx6native29create_formal_compiler_outputEPKcmRNS0_29FormalCompilerOutputDirectoryE",0x1530,573,true,true},
        {"_ZN2cx6native19run_formal_compilerEPKPKcPKmmRNS0_29FormalCompilerOutputDirectoryENS0_21FormalCompilerCaptureERiRNS0_25FormalCompilerLaunchStageE",0x1770,2271,true,true},
    };
    struct ExpectedRelocation {uint64_t offset;uint32_t type;int64_t addend;std::string_view target;};
    // Text first (165), then the two exact readonly environment pointers.
    constexpr ExpectedRelocation expected_relocations[]={
        {0x1b8,4,-4,"_ZN12_GLOBAL__N_115valid_argumentsEPKPKcPKmm"},
        {0x1c9,4,-4,"_ZN12_GLOBAL__N_117valid_environmentEPKPKcm"},
        {0x1f4,4,-4,"_ZN15cxc_native_execL11open_pinnedEiPKc"},
        {0x208,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x236,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x256,4,-4,"_ZN15cxc_native_execL14execute_pinnedElPKPKcS3_"},
        {0x27a,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x2a3,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x2b7,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x2f0,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x312,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x330,4,-4,"_ZN2cx2rtL24decode_linux_wait_statusEi"},
        {0x488,4,-4,"_ZN12_GLOBAL__N_123canonical_absolute_pathEPKcm"},
        {0x49d,2,-4,"@__constexpr_template__1"},
        {0x4a9,2,4,"@__constexpr_template__1"},
        {0x5ab,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x613,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x628,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x63d,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x661,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x674,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x687,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x721,4,-4,"_ZN12_GLOBAL__N_112bounded_readElmmPhm"},
        {0x73a,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x74f,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x764,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x779,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x78e,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x7a3,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0x87e,2,-4,"@__constexpr_template__2"},
        {0x88c,2,12,"@__constexpr_template__2"},
        {0x89a,2,20,"@__constexpr_template__2"},
        {0x8db,4,-4,"_ZN12_GLOBAL__N_112bounded_readElmmPhm"},
        {0x9f9,4,-4,"_ZN12_GLOBAL__N_112bounded_readElmmPhm"},
        {0xa15,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0xa2d,4,-4,"_ZN12_GLOBAL__N_16littleEPKhj"},
        {0xb85,4,-4,"_ZN15cxc_native_execL18open_pinned_headerEiPKcRNS_10KernelStatEPh"},
        {0xbd4,4,-4,"_ZN12_GLOBAL__N_110formal_pieElRKN15cxc_native_exec10KernelStatEPKh"},
        {0xbff,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0xcf2,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0xd6c,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0xdaf,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0xdd9,4,-4,"_ZN12_GLOBAL__N_122matches_directory_statERKN15cxc_native_exec10KernelStatE"},
        {0xde9,4,-4,"_ZN12_GLOBAL__N_122matches_directory_statERKN15cxc_native_exec10KernelStatE"},
        {0xe5f,4,-4,"_ZN12_GLOBAL__N_115valid_argumentsEPKPKcPKmm"},
        {0xe76,4,-4,"_ZN12_GLOBAL__N_113compiler_pathEPKcm"},
        {0xea9,2,-4,"@__strlit__1"},
        {0xeb3,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0xee7,2,-4,"@__strlit__2"},
        {0xef1,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0xf25,2,-4,"@__strlit__3"},
        {0xf2f,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0xf81,2,-4,"@__strlit__4"},
        {0xf8b,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0xfaa,2,-4,"@__strlit__5"},
        {0xfb4,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0xfd3,2,-4,"@__strlit__6"},
        {0xfdd,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0xffc,2,-4,"@__strlit__7"},
        {0x1006,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x1025,2,-4,"@__strlit__8"},
        {0x102f,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x104e,2,-4,"@__strlit__3"},
        {0x1058,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x1073,2,-4,"@__strlit__9"},
        {0x107d,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x1098,2,-4,"@__strlit__10"},
        {0x10a2,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x1151,2,-4,"@__strlit__1"},
        {0x115b,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x117a,2,-4,"@__strlit__11"},
        {0x1184,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x119f,2,-4,"@__strlit__12"},
        {0x11a9,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x11d4,2,-4,"@__strlit__13"},
        {0x11de,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x1229,2,-4,"@__strlit__14"},
        {0x1233,4,-4,"_ZN12_GLOBAL__N_18same_argEPKcmS1_m"},
        {0x12dd,4,-4,"_ZN12_GLOBAL__N_123canonical_absolute_pathEPKcm"},
        {0x13a8,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x13d5,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1421,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x145e,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1492,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x14a7,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x14df,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x151f,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1557,4,-4,"_ZN12_GLOBAL__N_123canonical_absolute_pathEPKcm"},
        {0x15c2,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x15da,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x160f,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1630,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x1641,4,-4,"_ZN12_GLOBAL__N_122matches_directory_statERKN15cxc_native_exec10KernelStatE"},
        {0x167c,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x169d,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x16c6,4,-4,"_ZN12_GLOBAL__N_118directory_identityEiPKcmm"},
        {0x1707,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1721,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x17ce,4,-4,"_ZN12_GLOBAL__N_111formal_argvEPKPKcPKmmN2cx6native21FormalCompilerCaptureES1_"},
        {0x180e,4,-4,"_ZN12_GLOBAL__N_118directory_identityEiPKcmm"},
        {0x1822,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x1841,4,-4,"_ZN12_GLOBAL__N_118open_formal_pinnedEPKc"},
        {0x1855,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x1875,2,-4,"@__strlit__15"},
        {0x188b,2,-4,"@__strlit__16"},
        {0x1898,2,-4,"@__strlit__17"},
        {0x18bc,2,-4,"@__strlit__18"},
        {0x18d2,2,-4,"@__strlit__19"},
        {0x18df,2,-4,"@__strlit__20"},
        {0x1906,4,-4,"_ZN12_GLOBAL__N_119open_formal_captureEiPKc"},
        {0x1932,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1952,4,-4,"_ZN12_GLOBAL__N_119open_formal_captureEiPKc"},
        {0x197e,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x19a5,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x19b9,2,-4,"@__constexpr_template__3"},
        {0x19c0,2,4,"@__constexpr_template__3"},
        {0x19c7,2,12,"@__constexpr_template__3"},
        {0x1a04,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1a3a,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1a61,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1a88,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1a95,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x1acd,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1af4,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1b1b,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1b42,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1b69,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1ba5,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1be1,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1bf3,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor7replaceEii"},
        {0x1c1c,4,-4,"_ZN12_GLOBAL__N_112launch_errorEiili"},
        {0x1c2a,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor7replaceEii"},
        {0x1c53,4,-4,"_ZN12_GLOBAL__N_112launch_errorEiili"},
        {0x1c76,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1c9d,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1cb5,4,-4,"_ZN15cxc_native_execL14execute_pinnedElPKPKcS3_"},
        {0x1cd6,4,-4,"_ZN12_GLOBAL__N_112launch_errorEiili"},
        {0x1cf9,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1d20,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1d47,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1d6e,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1d9f,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1daf,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x1df4,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1e49,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1e63,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x1ea9,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1ee4,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x1f18,4,-4,"_ZN12_GLOBAL__N_118directory_identityEiPKcmm"},
        {0x1f2c,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x1f52,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x1fdc,4,-4,"_ZN2cx2rtL24decode_linux_wait_statusEi"},
        {0x206b,4,-4,"_ZN15cxc_native_execL18open_pinned_headerEiPKcRNS_10KernelStatEPh"},
        {0x20b5,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x2177,2,-4,"@__strlit__23"},
        {0x21a1,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x2225,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x225c,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x22c4,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x2310,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x23a3,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x241f,4,-4,"_ZN12_GLOBAL__N_16kernelElllllll"},
        {0x2430,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor11interruptedEv"},
        {0x2441,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor25checked_descriptor_resultEl"},
        {0x2455,4,-4,"_ZN12_GLOBAL__N_121cxc_native_descriptor11interruptedEv"},
        {0x148,1,0,"@__strlit__21"},
        {0x150,1,0,"@__strlit__22"},
    };
    constexpr uint8_t expected_rodata[]={
        0xea,0xff,0xff,0xff,0xf6,0xff,0xff,0xff,0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x20,0x00,0x00,0x00,0x00,0x00,0x2f,0x62,0x69,0x6e,0x2f,0x63,0x78,0x63,
        0x00,0x2f,0x6c,0x69,0x62,0x36,0x34,0x2f,0x6c,0x64,0x2d,0x6c,0x69,0x6e,0x75,0x78,
        0x2d,0x78,0x38,0x36,0x2d,0x36,0x34,0x2e,0x73,0x6f,0x2e,0x32,0x00,0x2d,0x2d,0x62,
        0x61,0x63,0x6b,0x65,0x6e,0x64,0x3d,0x6e,0x61,0x74,0x69,0x76,0x65,0x00,0x2d,0x2d,
        0x76,0x65,0x72,0x73,0x69,0x6f,0x6e,0x00,0x2d,0x2d,0x6a,0x73,0x6f,0x6e,0x00,0x73,
        0x64,0x6b,0x00,0x69,0x6e,0x73,0x70,0x65,0x63,0x74,0x00,0x2d,0x2d,0x72,0x6f,0x6f,
        0x74,0x00,0x2d,0x2d,0x74,0x61,0x72,0x67,0x65,0x74,0x00,0x6c,0x69,0x6e,0x75,0x78,
        0x2d,0x78,0x36,0x34,0x00,0x2d,0x2d,0x63,0x6f,0x6d,0x70,0x6f,0x6e,0x65,0x6e,0x74,
        0x00,0x66,0x72,0x65,0x65,0x73,0x74,0x61,0x6e,0x64,0x69,0x6e,0x67,0x2d,0x72,0x75,
        0x6e,0x74,0x69,0x6d,0x65,0x00,0x2d,0x2d,0x74,0x61,0x72,0x67,0x65,0x74,0x3d,0x6c,
        0x69,0x6e,0x75,0x78,0x00,0x2d,0x2d,0x63,0x6f,0x6d,0x70,0x69,0x6c,0x65,0x2d,0x64,
        0x65,0x76,0x69,0x63,0x65,0x3d,0x63,0x70,0x75,0x00,0x2d,0x6f,0x00,0x2d,0x63,0x00,
        0x76,0x65,0x72,0x73,0x69,0x6f,0x6e,0x2e,0x73,0x74,0x64,0x6f,0x75,0x74,0x00,0x73,
        0x64,0x6b,0x2e,0x73,0x74,0x64,0x6f,0x75,0x74,0x00,0x63,0x6f,0x6d,0x70,0x69,0x6c,
        0x65,0x72,0x2e,0x73,0x74,0x64,0x6f,0x75,0x74,0x00,0x76,0x65,0x72,0x73,0x69,0x6f,
        0x6e,0x2e,0x73,0x74,0x64,0x65,0x72,0x72,0x00,0x73,0x64,0x6b,0x2e,0x73,0x74,0x64,
        0x65,0x72,0x72,0x00,0x63,0x6f,0x6d,0x70,0x69,0x6c,0x65,0x72,0x2e,0x73,0x74,0x64,
        0x65,0x72,0x72,0x00,0x4c,0x43,0x5f,0x41,0x4c,0x4c,0x3d,0x43,0x00,0x4e,0x4f,0x5f,
        0x43,0x4f,0x4c,0x4f,0x52,0x3d,0x31,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,
    };
    static_assert(std::size(expected_symbols)==59&&std::size(expected_relocations)==167&&sizeof(expected_rodata)==353);
    const auto* text=static_cast<const native::object::Section*>(nullptr);
    const auto* rodata=static_cast<const native::object::Section*>(nullptr);
    for(const auto& section:object.sections) {
        if(section.kind==SectionKind::Text) {
            if(text||section.size!=0x246d||section.bytes.size()!=0x246d)return reject("unexpected process text extent");
            text=&section;
        } else if(section.kind==SectionKind::Rodata) {
            if(rodata||section.size!=sizeof(expected_rodata)||section.bytes.size()!=sizeof(expected_rodata)||
               !std::equal(section.bytes.begin(),section.bytes.end(),std::begin(expected_rodata)))
                return reject("unexpected process readonly bytes");
            rodata=&section;
        } else if(section.kind!=SectionKind::Null||section.size||!section.bytes.empty()||!section.relocations.empty())
            return reject("unexpected writable, lifecycle, TLS or other process material");
    }
    if(!text||!rodata||text->relocations.size()!=165||rodata->relocations.size()!=2)
        return reject("unexpected process section/relocation extent");
    if(object.symbols.size()!=std::size(expected_symbols)+1)return reject("unexpected process symbol count");
    std::set<std::string_view> seen,exports;
    for(uint32_t n=1;n<object.symbols.size();++n) {
        const auto& sym=object.symbols[n];const std::string_view name=object.symbol_name(n);
        if(!sym.section||sym.section>=object.sections.size())return reject("unproved external or unbounded process symbol");
        const auto match=std::find_if(std::begin(expected_symbols),std::end(expected_symbols),
            [&](const ExpectedSymbol& expected){return expected.name==name;});
        if(match==std::end(expected_symbols)||!seen.insert(name).second)return reject("unexpected process symbol "+std::string(name));
        const auto& section=object.sections[sym.section];
        if(sym.visibility!=Visibility::Default||sym.binding!=(match->global?Binding::Global:Binding::Local)||
           sym.type!=(match->text?SymbolType::Function:SymbolType::Object)||
           &section!=(match->text?text:rodata)||sym.value!=match->value||sym.size!=match->size||
           !sym.size||sym.value>section.size||sym.size>section.size-sym.value)
            return reject("unexpected process symbol identity/extent "+std::string(name));
        if(match->global)exports.insert(name);
    }
    if(seen.size()!=std::size(expected_symbols)||exports.size()!=5)return reject("exact process callable closure is missing");
    // Exact section, offset, relocation type, target and addend. The only
    // absolute sites are the two readonly pointer cells in the measured
    // fixed LC_ALL=C / NO_COLOR=1 / null table; no broad rodata allowance.
    for(const auto* section:{text,rodata}) {
        const size_t begin=section==text?0:165;
        std::set<uint64_t> sites;
        for(const auto& rel:section->relocations) {
            const auto* first=expected_relocations+begin;
            const auto* last=first+section->relocations.size();
            const auto* expected=std::find_if(first,last,[&](const ExpectedRelocation& e){return e.offset==rel.offset;});
            if(expected==last||!sites.insert(rel.offset).second||rel.symbol>=object.symbols.size()||
               rel.type!=expected->type||rel.addend!=expected->addend||object.symbol_name(rel.symbol)!=expected->target)
                return reject("unexpected process exact relocation");
        }
    }
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=exports.size())
        return reject("required GNU32 index does not cover actual process definitions");
    std::set<std::string_view> indexed;
    for(const auto& entry:index.entries)
        if(entry.member!=0||!exports.count(entry.name)||!indexed.insert(entry.name).second)
            return reject("process index/member definition mismatch");
    member_count=1;return true;
}

bool validate_native_sdk_memory_archive(const std::vector<uint8_t>& bytes,
                                       uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why){error="native freestanding memory archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    const std::set<std::string_view> functions={
        "cppgm_builtin_operator_new","cppgm_builtin_operator_new_array","cppgm_builtin_operator_delete","cppgm_builtin_operator_delete_array",
        "_ZdlPvm","_ZdaPvm","__cxa_throw_bad_array_new_length",
        "_ZNSt9bad_allocD0Ev","_ZNSt9bad_allocD1Ev","_ZNSt9bad_allocD2Ev","_ZNKSt9bad_alloc4whatEv",
        "_ZNSt20bad_array_new_lengthD0Ev","_ZNSt20bad_array_new_lengthD1Ev","_ZNSt20bad_array_new_lengthD2Ev","_ZNKSt20bad_array_new_length4whatEv"};
    const std::set<std::string_view> tables={"_ZTVSt9bad_alloc","_ZTVSt20bad_array_new_length"};
    constexpr std::string_view combined="__cppgm_comdat_exports.31:_ZNSt20bad_array_new_lengthC1Ev31:_ZNSt20bad_array_new_lengthC2Ev";
    const std::map<std::string_view,std::string_view> constructors={
        {"_ZNSt9bad_allocC1Ev","_ZNSt9bad_allocC1Ev"},{"_ZNSt9bad_allocC2Ev","_ZNSt9bad_allocC2Ev"},
        {"_ZNSt20bad_array_new_lengthC1Ev",combined},{"_ZNSt20bad_array_new_lengthC2Ev",combined},
        {"_ZNSt9exceptionC2Ev","_ZNSt9exceptionC2Ev"}};
    const std::map<std::string_view,uint64_t> rtti={
        {"_ZTSSt9bad_alloc",13},{"_ZTSSt9exception",13},{"_ZTISt9exception",16},
        {"_ZTISt9bad_alloc",24},{"_ZTSSt20bad_array_new_length",25},{"_ZTISt20bad_array_new_length",24}};
    const std::set<std::string_view> group_names={"_ZNSt9bad_allocC1Ev","_ZNSt9bad_allocC2Ev",combined,"_ZNSt9exceptionC2Ev",
        "_ZTSSt9bad_alloc","_ZTSSt9exception","_ZTISt9exception","_ZTISt9bad_alloc","_ZTSSt20bad_array_new_length","_ZTISt20bad_array_new_length"};
    // Imports only actual selected functional base, actual selected C
    // allocator and internal Native EH/RTTI runtime material.
    const std::set<std::string_view> expected_imports={
        "__cxa_allocate_exception","__cxa_throw","malloc","free","__cppgm_eh_top","_ZNSt9exceptionD2Ev",
        "__cppgm_eh_dispatch","_ZTVSt9exception","_ZTVN10__cxxabiv117__class_type_infoE","_ZTVN10__cxxabiv120__si_class_type_infoE"};
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=1||members[0].name!="allocation.obj")return reject("requires exactly actual allocation.obj");
    const auto& member=members[0];
    if(!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)return reject("invalid member extent");
    ObjectFile object;object.path=member.name;const auto first=bytes.begin()+member.offset;
    if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))return reject(why);
    if(object.architecture!=target_model::Architecture::X86_64)return reject("expected x86-64 ELF object");
    native::link::LinkInputValidationStats checked;
    if(!native::link::validate_x86_link_input(object,checked,why))return reject(why);
    if(object.groups.size()!=group_names.size())return reject("unexpected allocation COMDAT count");
    std::map<std::string_view,uint32_t> group_indices;
    for(uint32_t i=0;i<object.groups.size();++i) {
        const auto& g=object.groups[i];
        if(!g.signature||g.signature>=object.symbols.size()||g.sections.size()!=1)return reject("unexpected allocation COMDAT group extent");
        const auto& sym=object.symbols[g.signature];const std::string_view name=object.symbol_name(g.signature);
        if(!group_names.count(name)||!sym.section||sym.section>=object.sections.size()||sym.section!=g.sections[0]||
           sym.visibility!=Visibility::Default||sym.value||!group_indices.emplace(name,i).second)
            return reject("unexpected allocation COMDAT identity "+std::string(name));
        const auto& section=object.sections[sym.section];
        if(section.group!=i)return reject("unexpected allocation COMDAT section ownership");
        if(name==combined) {
            if(sym.binding!=Binding::Local||sym.type!=SymbolType::None||sym.size||section.kind!=SectionKind::Text)
                return reject("unexpected combined constructor COMDAT signature");
        } else if(rtti.count(name)) {
            if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Object||sym.size!=rtti.at(name)||
               section.kind!=SectionKind::Rodata||section.size!=sym.size)return reject("unexpected allocation RTTI group extent");
            if(name.starts_with("_ZTS")) {
                const std::string_view spelling=name.substr(4);
                if(section.bytes.size()!=spelling.size()+1||section.bytes.back()!=0||
                   !std::equal(spelling.begin(),spelling.end(),section.bytes.begin()))return reject("unexpected allocation RTTI name bytes");
            }
        } else if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Function||!sym.size||
                  section.kind!=SectionKind::Text||section.size!=sym.size)
            return reject("unexpected allocation constructor group extent");
    }
    std::set<std::string_view> imports,used_imports,definitions,locals;
    std::map<std::string_view,uint32_t> object_symbols;
    size_t text_sections=0,rodata_sections=0,eh_sites=0,pc32=0,plt32=0,abs64=0;
    for(uint32_t i=1;i<object.sections.size();++i) {
        const auto& section=object.sections[i];size_t expected_eh=0,section_eh=0;
        if(section.kind==SectionKind::Text) {
            ++text_sections;
            if(section.group==native::object::kNoGroup) {
                if(section.size!=0x68e)return reject("unexpected allocation ungrouped text extent");
                expected_eh=48;
            } else {
                if(section.group>=object.groups.size())return reject("unexpected allocation text group");
                const std::string_view name=object.symbol_name(object.groups[section.group].signature);
                if(name=="_ZNSt9exceptionC2Ev") {
                    if(section.size!=0x10)return reject("unexpected allocation base constructor extent");
                } else if(name=="_ZNSt9bad_allocC1Ev"||name=="_ZNSt9bad_allocC2Ev"||name==combined) {
                    if(section.size!=0x9f)return reject("unexpected allocation EH constructor extent");
                    expected_eh=6;
                } else return reject("unexpected allocation text group");
            }
        }
        else if(section.kind==SectionKind::Rodata)++rodata_sections;
        else if(section.size&&(section.kind!=SectionKind::Metadata&&section.kind!=SectionKind::MetadataStrings))
            return reject("unexpected allocation writable, TLS, lifecycle or other loaded material");
        for(const auto& rel:section.relocations) {
            if(rel.symbol>=object.symbols.size())return reject("invalid allocation relocation symbol");
            const std::string_view name=object.symbol_name(rel.symbol);
            if(expected_imports.count(name))used_imports.insert(name);
            if(rel.type==native::object::R_X86_64_TPOFF32||name==kSelectedEhTop) {
                if(!selected_eh_top_site(object,section,rel))return reject("unexpected allocation EH TLS relocation");
                ++eh_sites;++section_eh;
            } else if(section.kind==SectionKind::Text) {
                if(rel.type==native::object::R_X86_64_PC32)++pc32;
                else if(rel.type==native::object::R_X86_64_PLT32)++plt32;
                else return reject("unexpected allocation text relocation");
            } else if(section.kind==SectionKind::Rodata) {
                if(rel.type!=native::object::R_X86_64_64)return reject("unexpected allocation rodata relocation");
                ++abs64;
            } else return reject("unexpected allocation relocation section");
        }
        if(section_eh!=expected_eh)return reject("unexpected allocation EH TLS section count");
    }
    if(text_sections!=5||rodata_sections!=7||eh_sites!=66||pc32!=18||plt32!=52||abs64!=16)
        return reject("unexpected allocation text/rodata relocation closure");
    for(uint32_t n=1;n<object.symbols.size();++n) {
        const auto& sym=object.symbols[n];const std::string_view name=object.symbol_name(n);
        if(sym.binding==Binding::Local) {
            if(!locals.insert(name).second||!sym.section||sym.section>=object.sections.size())return reject("unexpected local allocation identity");
            const auto& section=object.sections[sym.section];
            if(name==combined) {
                if(sym.type!=SymbolType::None||sym.size||sym.value||section.group!=group_indices.at(name)||
                   object.groups[section.group].signature!=n)return reject("unexpected combined allocation identity");
                continue;
            }
            if(!sym.size||sym.value>section.size||sym.size>section.size-sym.value||section.group!=native::object::kNoGroup)
                return reject("unexpected local allocation extent");
            if(name=="_ZN12_GLOBAL__N_18requiredEm"||name=="_ZN12_GLOBAL__N_17releaseEPv") {
                if(sym.type!=SymbolType::Function||section.kind!=SectionKind::Text)return reject("unexpected local allocation function");
            } else {
                const std::string_view literal=name=="@__strlit__1"?"std::bad_alloc":name=="@__strlit__2"?"std::bad_array_new_length":"";
                if(literal.empty()||sym.type!=SymbolType::Object||section.kind!=SectionKind::Rodata||
                   sym.size!=literal.size()+1||sym.value>section.bytes.size()||sym.size>section.bytes.size()-sym.value||
                   !std::equal(literal.begin(),literal.end(),section.bytes.begin()+sym.value)||
                   section.bytes[sym.value+literal.size()]!=0)return reject("unexpected allocation literal extent");
            }
            continue;
        }
        if(!sym.section) {
            if(sym.binding!=Binding::Global||sym.visibility!=Visibility::Default||
               !expected_imports.count(name)||(name==kSelectedEhTop&&!selected_eh_top_import(object,n))||!imports.insert(name).second)return reject("unproved external import "+std::string(name));
            continue;
        }
        if(sym.visibility!=Visibility::Default||sym.section>=object.sections.size()||!sym.size||
           sym.value>object.sections[sym.section].size||sym.size>object.sections[sym.section].size-sym.value||
           !definitions.insert(name).second)return reject("unexpected allocation definition "+std::string(name));
        const auto& section=object.sections[sym.section];
        if(functions.count(name)) {
            if(sym.binding!=Binding::Global||sym.type!=SymbolType::Function||section.kind!=SectionKind::Text||section.group!=native::object::kNoGroup)
                return reject("unexpected strong allocation callable");
        } else if(tables.count(name)) {
            if(sym.binding!=Binding::Global||sym.type!=SymbolType::Object||section.kind!=SectionKind::Rodata||
               section.group!=native::object::kNoGroup||sym.size!=40)return reject("unexpected allocation vtable");
            object_symbols.emplace(name,n);
        } else if(constructors.count(name)) {
            if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Function||section.kind!=SectionKind::Text||sym.value||
               section.group!=group_indices.at(constructors.at(name))||sym.size!=section.size)
                return reject("unexpected selected allocation weak constructor");
        } else if(rtti.count(name)) {
            if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Object||section.kind!=SectionKind::Rodata||
               sym.value||sym.size!=rtti.at(name)||section.group!=group_indices.at(name)||object.groups[section.group].signature!=n)
                return reject("unexpected selected allocation RTTI identity");
            object_symbols.emplace(name,n);
        } else return reject("unexpected allocation export "+std::string(name));
    }
    if(imports!=expected_imports||used_imports!=expected_imports||
       definitions.size()!=functions.size()+tables.size()+constructors.size()+rtti.size()||locals.size()!=5||
       object_symbols.size()!=tables.size()+rtti.size())return reject("missing exact allocation ABI identity closure");
    using Slot=std::pair<std::string_view,int64_t>;
    const auto slots=[&](std::string_view name,const std::vector<Slot>& wanted,uint64_t first_offset) {
        const auto& sym=object.symbols[object_symbols.at(name)];
        const auto& section=object.sections[sym.section];unsigned seen=0;
        if(first_offset&&(sym.value>section.bytes.size()||first_offset>section.bytes.size()-sym.value||
           std::any_of(section.bytes.begin()+sym.value,section.bytes.begin()+sym.value+first_offset,[](uint8_t b){return b!=0;})))return false;
        for(const auto& rel:section.relocations)if(rel.offset>=sym.value&&rel.offset-sym.value<sym.size) {
            const auto off=rel.offset-sym.value;
            if(off<first_offset||(off-first_offset)%8)return false;
            const size_t n=(off-first_offset)/8;
            if(n>=wanted.size()||(seen&(1u<<n))||object.symbol_name(rel.symbol)!=wanted[n].first||rel.addend!=wanted[n].second)return false;
            seen|=1u<<n;
        }
        return seen==(1u<<wanted.size())-1;
    };
    if(!slots("_ZTVSt9bad_alloc",{{"_ZTISt9bad_alloc",0},{"_ZNSt9bad_allocD1Ev",0},{"_ZNSt9bad_allocD0Ev",0},{"_ZNKSt9bad_alloc4whatEv",0}},8)||
       !slots("_ZTVSt20bad_array_new_length",{{"_ZTISt20bad_array_new_length",0},{"_ZNSt20bad_array_new_lengthD1Ev",0},{"_ZNSt20bad_array_new_lengthD0Ev",0},{"_ZNKSt20bad_array_new_length4whatEv",0}},8)||
       !slots("_ZTISt9exception",{{"_ZTVN10__cxxabiv117__class_type_infoE",16},{"_ZTSSt9exception",0}},0)||
       !slots("_ZTISt9bad_alloc",{{"_ZTVN10__cxxabiv120__si_class_type_infoE",16},{"_ZTSSt9bad_alloc",0},{"_ZTISt9exception",0}},0)||
       !slots("_ZTISt20bad_array_new_length",{{"_ZTVN10__cxxabiv120__si_class_type_infoE",16},{"_ZTSSt20bad_array_new_length",0},{"_ZTISt9bad_alloc",0}},0)||
       !slots("_ZTSSt9exception",{},0)||!slots("_ZTSSt9bad_alloc",{},0)||!slots("_ZTSSt20bad_array_new_length",{},0))
        return reject("allocation vtable/RTTI pointer slot identity mismatch");
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=definitions.size())
        return reject("required GNU32 index does not cover actual allocation definitions");
    std::set<std::string_view> indexed;
    for(const auto& entry:index.entries)
        if(entry.member!=0||!definitions.count(entry.name)||!indexed.insert(entry.name).second)return reject("index/member definition mismatch: "+entry.name);
    member_count=1;return true;
}
}

#include "driver/native_sdk_stdexcept_archive_validation.inc"
#include "driver/native_sdk_worker_archive_validation.inc"
#include "driver/native_sdk_cp30_archive_validation.inc"
