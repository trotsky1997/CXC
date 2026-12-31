#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build and atomically install the current Native SDK selected component closure."""
import argparse
import ctypes
import json
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import time

SDK=Path(__file__).resolve().parent
HEADERS=("limits.h","stdint.h","stddef.h","string.h","climits","cstdint","cstddef","cstring","float.h","cfloat")
ARCHIVE="sysroot/usr/lib/libcxrt-minimal.a"
MODULE_BASE="sysroot/usr/lib/cxc/modules/cx.sdk"
MODULE_BMI=MODULE_BASE+".bmi"
MODULE_OBJECT=MODULE_BASE+".obj"
CORE_HEADERS=(
    "cx/core.hpp",
    "cx/core/strict.hpp",
    "cx/core/bounded_buffer.hpp",
    "cx/core/bounded_regex.hpp",
    "cx/core/bounded_utf8.hpp",
    "cx/core/byte_buffer.hpp",
    "cx/core/byte_storage.hpp",
    "cx/core/byte_text.hpp",
    "cx/core/core_scalar_api.hpp",
    "cx/core/regex_match.hpp",
    "cx/core/regex_storage.hpp",
    "cx/core/resource.hpp",
    "cx/core/resource_slot.hpp",
    "cx/core/scalar_buffer_storage.hpp",
    "cx/core/scalar_collection_storage.hpp",
    "cx/core/scalar_csv.hpp",
    "cx/core/scalar_matrix.hpp",
    "cx/core/scalar_matrix_storage.hpp",
    "cx/core/scalar_numeric.hpp",
    "cx/core/scalar_numeric_bounds.hpp",
    "cx/core/scalar_regex.hpp",
    "cx/core/scalar_result.hpp",
    "cx/core/scalar_result_storage.hpp",
    "cx/core/scalar_ring.hpp",
    "cx/core/scalar_static_vec.hpp",
)
CORE_INCLUDE="sysroot/usr/lib/cxc/core-headers/include"
CORE_MODULE_BASE="sysroot/usr/lib/cxc/modules/cx.core"
SYSTEM_BASE="sysroot/usr/lib/cxc/system"
SYSTEM_HEADER=SYSTEM_BASE+"/include/cxc/system.h"
SYSTEM_ARCHIVE=SYSTEM_BASE+"/libcxrt-system.a"
NETWORK_BASE="sysroot/usr/lib/cxc/network"
NETWORK_HEADER=NETWORK_BASE+"/include/cxc/network.h"
NETWORK_ARCHIVE=NETWORK_BASE+"/libcxrt-loopback.a"
ERRNO_BASE="sysroot/usr/lib/cxc/freestanding-errno"
ERRNO_INCLUDE=ERRNO_BASE+"/include"
ERRNO_ARCHIVE=ERRNO_BASE+"/libcxrt-errno.a"
ERRNO_HEADERS=(("native-minimal/freestanding-errno/include/cerrno","cerrno"),
               ("runtime/include/cx/cerrno.hpp","cx/cerrno.hpp"),
               ("runtime/include/cx/errno.hpp","cx/errno.hpp"))
STDIO_BASE="sysroot/usr/lib/cxc/freestanding-stdio"
STDIO_INCLUDE=STDIO_BASE+"/include"
STDIO_ARCHIVE=STDIO_BASE+"/libcxrt-stdio.a"
STDIO_HEADERS=(("native-minimal/freestanding-stdio/include/cstdio","cstdio"),)+tuple(
    ("runtime/include/cx/"+name,"cx/"+name) for name in
    ("stdio.hpp","stdio_text.hpp","stdio_position.hpp","mbstate.hpp","error_text.hpp","error_string_buffer.hpp",
     "integer_format.hpp","stdio_format.hpp"))
STDIO_MEMBERS=(("stdio.cpp","stdio.obj"),("host.cpp","host.obj"),("sync.cpp","sync.obj"),
               ("wide_multibyte.cpp","wide.obj"),("utf8.cpp","utf8.obj"),("utf32.cpp","utf32.obj"),
               ("stdio_text.cpp","stdio_text.obj"),("stdio_position.cpp","stdio_pos.obj"),
               ("strerror.cpp","strerror.obj"),("error_string_buffer.cpp","error_buf.obj"),
               ("integer_format.cpp","intformat.obj"),("stdio_format.cpp","format.obj"))
FREESTANDING_HEADERS_BASE="sysroot/usr/lib/cxc/freestanding-headers"
FREESTANDING_HEADERS_INCLUDE=FREESTANDING_HEADERS_BASE+"/include"
FREESTANDING_HEADERS=tuple(("native-minimal/freestanding-headers/include/"+name,name) for name in
    ("algorithm","utility","type_traits","iterator","initializer_list","iosfwd","limits","array","expected","span","cmath","numbers","tuple","string_view","concepts","complex","typeinfo","typeindex","compare","numeric","atomic","coroutine","ratio","cctype","bit","ranges","source_location","meta","any"))+tuple(
    ("runtime/include/cx/"+name,"cx/"+name) for name in
    ("any.hpp","source_location.hpp","algorithm_primitives.hpp","ratio.hpp","utility_core.hpp","type_traits_core.hpp","iterator_core.hpp","iosfwd_declarations.hpp","native_numeric_limits.hpp","array.hpp","native_expected.hpp","native_span.hpp","native_floating_classification.hpp","math_sqrt.hpp","math_scale.hpp","basic_math.hpp","math_roundeven.hpp","math_exp.hpp","math_log.hpp","math_near_zero.hpp","math_hyperbolic.hpp","math_geometry.hpp","math_next.hpp","math_error_functions.hpp","math_reduced_trig.hpp","math_power_extended.hpp","numbers.hpp","native_bounded_sine.hpp","math_trig_reduction.hpp","native_tuple.hpp","native_string_view.hpp","native_char_traits.hpp","char_traits_core.hpp","native_concepts.hpp","native_string_fwd.hpp","type_identity_patterns.hpp","native_compare.hpp","native_accumulate.hpp","char_int_traits_core.hpp","value_identity_patterns.hpp","bool_selector_patterns.hpp","same_type_patterns.hpp","cv_composition_patterns.hpp","unary_type_predicates.hpp","reference_or_patterns.hpp","pointer_predicate_patterns.hpp","remove_pointer_patterns.hpp","trivial_copy_patterns.hpp","declval_core.hpp","native_expected_alternative.hpp","native_expected_storage.hpp","native_expected_primary.hpp","native_unexpected.hpp"))
CSTDLIB_BASE="sysroot/usr/lib/cxc/freestanding-cstdlib"
CSTDLIB_INCLUDE=CSTDLIB_BASE+"/include"
CSTDLIB_ARCHIVE=CSTDLIB_BASE+"/libcxrt-cstdlib.a"
CSTDLIB_HEADERS=(("native-minimal/freestanding-cstdlib/include/cstdlib","cstdlib"),
                 ("runtime/include/cx/freestanding_cstdlib.hpp","cx/freestanding_cstdlib.hpp"),
                 ("runtime/include/cx/float_parse.hpp","cx/float_parse.hpp"),
                 ("runtime/include/cx/native_allocation_api.hpp","cx/native_allocation_api.hpp"))
CSTDLIB_MEMBERS=(("mkdtemp.cpp","mkdtemp.obj"),("alloc.cpp","alloc.obj"),("strto.cpp","strto.obj"),("float_parse.cpp","float_parse.obj"),
                 ("basic_math.cpp","basicmath.obj"),("math_scale.cpp","scale.obj"),
                 ("math_sqrt.cpp","sqrt.obj"),("math_roundeven.cpp","roundeven.obj"),
                 ("math_exp.cpp","exp.obj"),("math_log.cpp","log.obj"),
                 ("math_near_zero.cpp","nearzero.obj"),("math_hyperbolic.cpp","hyperbolic.obj"),
                 ("math_geometry.cpp","geometry.obj"),("math_next.cpp","next.obj"),
                 ("math_error_functions.cpp","erf.obj"),("math_reduced_trig.cpp","trigs.obj"),
                 ("math_power_extended.cpp","power80.obj"),("native_abort.cpp","abort.obj"))
OUTPUT_BASE="sysroot/usr/lib/cxc/freestanding-output"
OUTPUT_INCLUDE=OUTPUT_BASE+"/include"
OUTPUT_ARCHIVE=OUTPUT_BASE+"/libcxrt-output.a"
OUTPUT_HEADERS=(("runtime/include/cx/native_output.hpp","cx/native_output.hpp"),
                ("native-minimal/freestanding-output/include/cassert","cassert"),
                ("runtime/include/cx/native_assert.hpp","cx/native_assert.hpp"),
                ("runtime/include/cx/native_output_api.hpp","cx/native_output_api.hpp"))
STRING_INCLUDE="sysroot/usr/lib/cxc/freestanding-string/include"
STRING_HEADERS=tuple(("native-minimal/freestanding-string/include/"+name,name) for name in
    ("string","version","ios","streambuf","ostream","istream","fstream","sstream","iostream","locale","iomanip"))+tuple(
    ("runtime/include/cx/"+name,"cx/"+name) for name in (
        "string.hpp","native_char_string.hpp","native_code_unit_string.hpp","owned_char_storage.hpp","native_decimal_tail.hpp","base64_bytes_core.hpp",
        "native_stream_position.hpp","stream_value_ops.hpp","native_ios.hpp","streambuf.hpp",
        "ostream.hpp","istream.hpp","fstream.hpp","sstream.hpp","iostream.hpp","iomanip.hpp","quoted.hpp",
        "native_stream_number.hpp","decimal_digits_core.hpp","decimal_representation.hpp"))+(
    ("../dev/src/support/content_sha256.h","cx/content_sha256.hpp"),
    ("native-minimal/freestanding-headers/include/charconv","charconv"),
    ("native-minimal/freestanding-string/include/bitset","bitset"),
    ("runtime/include/cx/charconv_integer.hpp","cx/charconv_integer.hpp"),
    ("runtime/include/cx/charconv_float.hpp","cx/charconv_float.hpp"),
    ("runtime/include/cx/decimal.hpp","cx/decimal.hpp"))
MAX_OBJECT=1024*1024

def ordinary(path,directory=False):
    path=Path(path)
    for parent in reversed(path.absolute().parents):
        if not stat.S_ISDIR(parent.lstat().st_mode):
            raise ValueError("linked or non-directory SDK path: "+str(parent))
    s=path.lstat()
    if not (stat.S_ISDIR(s.st_mode) if directory else stat.S_ISREG(s.st_mode)):
        raise ValueError("wrong or linked SDK input kind: "+str(path))
    return s

def actual(command):
    start=time.monotonic_ns()
    result=subprocess.run([str(x) for x in command],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,timeout=120)
    if result.returncode:
        raise ValueError("actual Native SDK command failed: "+result.stderr.strip())
    return result.stdout,time.monotonic_ns()-start

def elf_symbols(data):
    """Use the actual emitted ELF64 symbol table to construct GNU ar index."""
    if len(data)<64 or len(data)>MAX_OBJECT or data[:6]!=b"\x7fELF\x02\x01":
        raise ValueError("runtime object must be bounded little-endian ELF64")
    if struct.unpack_from("<HH",data,16)!=(1,62):
        raise ValueError("runtime object must be x86-64 ET_REL")
    shoff=struct.unpack_from("<Q",data,40)[0]
    shentsize,shnum=struct.unpack_from("<HH",data,58)
    if shentsize!=64 or not shnum or shoff>len(data) or shnum>(len(data)-shoff)//64:
        raise ValueError("invalid runtime ELF section table")
    sections=[struct.unpack_from("<II4QII2Q",data,shoff+i*64) for i in range(shnum)]
    tables=[s for s in sections if s[1]==2]
    if len(tables)!=1: raise ValueError("runtime object must have one symbol table")
    sym=tables[0];off,size,link,entsize=sym[4],sym[5],sym[6],sym[9]
    if entsize!=24 or size%24 or off>len(data) or size>len(data)-off or link>=shnum or sections[link][1]!=3:
        raise ValueError("invalid runtime object symbol table")
    st=sections[link];so,sz=st[4],st[5]
    if so>len(data) or sz>len(data)-so: raise ValueError("invalid runtime string table")
    names=data[so:so+sz]
    result=[]
    for i in range(size//24):
        name,info,_,section,_,_=struct.unpack_from("<IBBHQQ",data,off+i*24)
        if not name or info>>4==0 or section==0:continue
        if name>=len(names):raise ValueError("invalid runtime symbol name offset")
        end=names.find(b"\x00",name)
        if end<0:raise ValueError("unterminated runtime symbol name")
        result.append(names[name:end])
    if not result or len(set(result))!=len(result):raise ValueError("missing or duplicate runtime export names")
    return result

def ar_header(name,size):
    fields=(name.ljust(16),b"0".ljust(12),b"0".ljust(6),b"0".ljust(6),b"100644".ljust(8),str(size).encode().ljust(10),b"`\n")
    h=b"".join(fields)
    if len(h)!=60:raise ValueError("archive member header is too large")
    return h

def archive_bytes(members):
    names=[(i,n) for i,(_,data) in enumerate(members) for n in elf_symbols(data)]
    providers={}
    for index,symbol in names:
        if symbol in providers:
            raise ValueError(f"duplicate runtime archive providers for {symbol[:128]!r} in {providers[symbol]} and {members[index][0]}")
        providers[symbol]=members[index][0]
    index_size=4+4*len(names)+sum(len(n)+1 for _,n in names)
    cursor=8+60+index_size+(index_size%2)
    offsets=[]
    for _,data in members:
        offsets.append(cursor);cursor+=60+len(data)+(len(data)%2)
    if cursor>MAX_OBJECT:raise ValueError("minimal runtime archive exceeds bound")
    index=struct.pack(">I",len(names))+b"".join(struct.pack(">I",offsets[i]) for i,_ in names)+b"".join(n+b"\x00" for _,n in names)
    result=bytearray(b"!<arch>\n"+ar_header(b"/",len(index))+index)
    if len(result)%2:result+=b"\n"
    for name,data in members:
        result+=ar_header(name.encode("ascii")+b"/",len(data))+data
        if len(result)%2:result+=b"\n"
    assert len(result)==cursor
    return bytes(result)

def publish_new(source,destination):
    # Linux-only stage profile. Do not overwrite even a concurrent empty
    # destination directory. No shell, host compiler, external archiver.
    libc=ctypes.CDLL(None,use_errno=True)
    fn=getattr(libc,"renameat2",None)
    if fn is None:raise ValueError("atomic no-replace SDK installation unavailable")
    fn.argtypes=[ctypes.c_int,ctypes.c_char_p,ctypes.c_int,ctypes.c_char_p,ctypes.c_uint]
    if fn(-100,os.fsencode(source),-100,os.fsencode(destination),1)!=0:
        raise OSError(ctypes.get_errno(),"cannot publish a new SDK root",str(destination))

FUNCTIONAL_BASE="sysroot/usr/lib/cxc/freestanding-functional"
FUNCTIONAL_INCLUDE=FUNCTIONAL_BASE+"/include"
FUNCTIONAL_ARCHIVE=FUNCTIONAL_BASE+"/libcxrt-functional.a"
FUNCTIONAL_HEADERS=(("native-minimal/freestanding-functional/include/functional","functional"),
                    ("native-minimal/freestanding-functional/include/exception","exception"))+tuple(
    ("runtime/include/cx/"+name,"cx/"+name) for name in ("native_functional.hpp","native_exception_base.hpp",
        "copyable_enum_callback.hpp","inline_object_slot.hpp","functional_core.hpp","floating_hash_core.hpp",
        "scalar_hash_core.hpp","text_hash_core.hpp"))
VECTOR_INCLUDE="sysroot/usr/lib/cxc/freestanding-vector/include"
VECTOR_HEADERS=(("native-minimal/freestanding-vector/include/vector","vector"),
                ("native-minimal/freestanding-vector/include/random","random"),
                ("runtime/include/cx/random_engines.hpp","cx/random_engines.hpp"))+tuple(
    ("runtime/include/cx/"+name,"cx/"+name) for name in ("vector.hpp","native_vector.hpp","native_vector_bool.hpp"))

PLATFORM_BASE="sysroot/usr/lib/cxc/freestanding-platform"
PLATFORM_INCLUDE=PLATFORM_BASE+"/include"
PLATFORM_ARCHIVE=PLATFORM_BASE+"/libcxrt-platform.a"
PLATFORM_HEADERS=(("runtime/include/cx/native_platform_linux.hpp","cx/native_platform_linux.hpp"),
                  ("runtime/include/cx/native_physical_memory.hpp","cx/native_physical_memory.hpp"),
                  ("native-minimal/freestanding-platform/include/chrono","chrono"),
                  ("runtime/include/cx/native_chrono.hpp","cx/native_chrono.hpp"),
                  ("runtime/include/cx/native_linux_io.hpp","cx/native_linux_io.hpp"),
                  ("runtime/include/cx/native_spawn_actions.hpp","cx/native_spawn_actions.hpp"),
                  ("runtime/include/cx/native_linux_calendar.hpp","cx/native_linux_calendar.hpp"),
                  ("runtime/include/cx/calendar_civil.hpp","cx/calendar_civil.hpp"),
                  *((f"native-minimal/freestanding-platform/include/{name}",name)
                    for name in ("sys/types.h","sys/stat.h","fcntl.h","unistd.h","sys/file.h","sys/mman.h","sys/random.h","sys/wait.h","signal.h","csignal","poll.h","spawn.h","ctime","cwchar","dirent.h","sys/inotify.h","sys/prctl.h","stdarg.h","stdio.h","stdlib.h","time.h","inttypes.h","pthread.h","sys/time.h","errno.h","sys/socket.h","sys/uio.h","sys/un.h","netinet/in.h","netinet/tcp.h","arpa/inet.h","netdb.h","sched.h","semaphore.h","dlfcn.h","elf.h","sys/user.h","sys/ptrace.h","sys/syscall.h")),
                  ("runtime/include/cx/native_linux_system.hpp","cx/native_linux_system.hpp"),
                  ("native-minimal/system/include/cxc/system.h","cxc/system.h"),
                  ("native-minimal/network/include/cxc/network.h","cxc/network.h"))
# CX filesystem and event-loop modules import the original bounded C ABI.
# Keep each implementation independently extractable by the real linker.
PLATFORM_MEMBERS=(("native_platform_linux.cpp","platform.obj"),("native_physical_memory.cpp","physmem.obj"),
                  ("system_foundation.cpp","system.obj"),("loopback_foundation.cpp","loopback.obj"))

PROCESS_BASE="sysroot/usr/lib/cxc/freestanding-process"
PROCESS_INCLUDE=PROCESS_BASE+"/include"
PROCESS_ARCHIVE=PROCESS_BASE+"/libcxrt-process.a"
PROCESS_HEADERS=(("runtime/include/cx/native_process_linux.hpp","cx/native_process_linux.hpp"),
                 ("runtime/include/cx/native_formal_process_linux.hpp","cx/native_formal_process_linux.hpp"))
MEMORY_BASE="sysroot/usr/lib/cxc/freestanding-memory"
MEMORY_INCLUDE=MEMORY_BASE+"/include"
MEMORY_ARCHIVE=MEMORY_BASE+"/libcxrt-memory.a"
MEMORY_HEADERS=(("native-minimal/freestanding-memory/include/memory","memory"),
                ("runtime/include/cx/native_allocator.hpp","cx/native_allocator.hpp"),
                ("runtime/include/cx/native_unique_ptr.hpp","cx/native_unique_ptr.hpp"),
                ("native-minimal/freestanding-headers/include/list","list"),
                ("runtime/include/cx/list.hpp","cx/list.hpp"),
                ("native-minimal/freestanding-headers/include/forward_list","forward_list"),
                ("runtime/include/cx/forward_list.hpp","cx/forward_list.hpp"),
                ("runtime/include/cx/linked_container.hpp","cx/linked_container.hpp"),
                ("native-minimal/freestanding-memory/include/map","map"),
                ("runtime/include/cx/native_map.hpp","cx/native_map.hpp"),
                ("native-minimal/freestanding-memory/include/new","new"),
                ("runtime/include/cx/native_placement_new.hpp","cx/native_placement_new.hpp"),
                ("runtime/include/cx/native_expected_owner.hpp","cx/native_expected_owner.hpp"),
                ("native-minimal/freestanding-memory/include/variant","variant"),
                ("runtime/include/cx/native_variant.hpp","cx/native_variant.hpp"),
                ("native-minimal/freestanding-memory/include/optional","optional"),
                ("runtime/include/cx/optional.hpp","cx/optional.hpp"),
                ("runtime/include/cx/native_optional.hpp","cx/native_optional.hpp"),
                ("native-minimal/freestanding-memory/include/unordered_map","unordered_map"),
                ("native-minimal/freestanding-memory/include/unordered_set","unordered_set"),
                ("runtime/include/cx/unordered_map.hpp","cx/unordered_map.hpp"),
                ("runtime/include/cx/unordered_set.hpp","cx/unordered_set.hpp"),
                ("runtime/include/cx/unordered_table.hpp","cx/unordered_table.hpp"),
                ("native-minimal/freestanding-memory/include/valarray","valarray"),
                ("runtime/include/cx/valarray.hpp","cx/valarray.hpp"),
                ("native-minimal/freestanding-memory/include/set","set"),
                ("runtime/include/cx/native_set.hpp","cx/native_set.hpp"),
                ("native-minimal/freestanding-memory/include/queue","queue"),
                ("native-minimal/freestanding-memory/include/stack","stack"),
                ("native-minimal/freestanding-memory/include/deque","deque"),
                ("native-minimal/freestanding-memory/include/memory_resource","memory_resource"))

STDEXCEPT_BASE="sysroot/usr/lib/cxc/freestanding-stdexcept"
STDEXCEPT_INCLUDE=STDEXCEPT_BASE+"/include"
STDEXCEPT_ARCHIVE=STDEXCEPT_BASE+"/libcxrt-stdexcept.a"
STDEXCEPT_HEADERS=(("native-minimal/freestanding-stdexcept/include/stdexcept","stdexcept"),
                   ("runtime/include/cx/native_stdexcept.hpp","cx/native_stdexcept.hpp"),
                   ("runtime/include/cx/native_stdexcept_abi.hpp","cx/native_stdexcept_abi.hpp"),
                   ("native-minimal/freestanding-stdexcept/include/regex","regex"),
                   ("runtime/include/cx/regex.hpp","cx/native_regex/regex.hpp"),
                   ("runtime/include/cx/regex_constants.hpp","cx/native_regex/regex_constants.hpp"),
                   ("runtime/include/cx/regex_compile.hpp","cx/native_regex/regex_compile.hpp"),
                   ("runtime/include/cx/regex_execute.hpp","cx/native_regex/regex_execute.hpp"),
                   ("runtime/include/cx/regex_iteration.hpp","cx/native_regex/regex_iteration.hpp"),
                   ("runtime/include/cx/regex_token.hpp","cx/native_regex/regex_token.hpp"))
WORKER_BASE="sysroot/usr/lib/cxc/freestanding-worker"
WORKER_INCLUDE=WORKER_BASE+"/include"
WORKER_ARCHIVE=WORKER_BASE+"/libcxrt-worker.a"
WORKER_HEADERS=(("runtime/include/cx/native_worker.hpp","cx/native_worker.hpp"),
                ("runtime/include/cx/native_worker_lease_abi.hpp","cx/native_worker_lease_abi.hpp"),
                ("runtime/include/cx/native_system_worker.hpp","cx/native_system_worker.hpp"),
                ("native-minimal/freestanding-worker/include/thread","thread"),
                ("native-minimal/freestanding-worker/include/syncstream","syncstream"),
                ("runtime/include/cx/syncstream.hpp","cx/syncstream.hpp"),
                ("native-minimal/freestanding-worker/include/mutex","mutex"),
                ("runtime/include/cx/mutex.hpp","cx/mutex.hpp"),
                ("native-minimal/freestanding-worker/include/condition_variable","condition_variable"),
                ("runtime/include/cx/condition_state.hpp","cx/condition_state.hpp"),
                ("runtime/include/cx/condition_variable.hpp","cx/condition_variable.hpp"),
                ("native-minimal/freestanding-worker/include/stop_token","stop_token"),
                ("runtime/include/cx/stop_token.hpp","cx/stop_token.hpp"),
                ("runtime/include/cx/jthread.hpp","cx/jthread.hpp"),
                ("native-minimal/freestanding-worker/include/future","future"),
                ("native-minimal/freestanding-worker/include/semaphore","semaphore"),
                ("runtime/include/cx/semaphore.hpp","cx/semaphore.hpp"),
                ("native-minimal/freestanding-worker/include/latch","latch"),
                ("runtime/include/cx/latch.hpp","cx/latch.hpp"))
WORKER_MEMBERS=(("threads.cpp","worker.obj"),("tls_storage.cpp","tls.obj"),
                ("condition.cpp","condition.obj"),("condition_time.cpp","timer.obj"))
SYSTEM_ERROR_BASE="sysroot/usr/lib/cxc/freestanding-system-error"
SYSTEM_ERROR_INCLUDE=SYSTEM_ERROR_BASE+"/include"
SYSTEM_ERROR_ARCHIVE=SYSTEM_ERROR_BASE+"/libcxrt-system-error.a"
SYSTEM_ERROR_HEADERS=(("native-minimal/freestanding-stdexcept/include/system_error","system_error"),
                      ("runtime/include/cx/native_system_error.hpp","cx/native_system_error.hpp"))
SYSTEM_ERROR_MEMBERS=(("native_system_error.cpp","syserror.obj"),)
FS_PATHS_BASE="sysroot/usr/lib/cxc/freestanding-fs-paths"
FS_PATHS_INCLUDE=FS_PATHS_BASE+"/include"
FS_PATHS_ARCHIVE=FS_PATHS_BASE+"/libcxrt-fs-paths.a"
FS_PATHS_HEADERS=(("runtime/include/cx/filesystem_path_native.hpp","cx/filesystem_path_native.hpp"),
                  ("native-minimal/freestanding-fs-paths/include/filesystem","filesystem"),
                  ("runtime/include/cx/native_filesystem.hpp","cx/native_filesystem.hpp"),
                  ("runtime/include/cx/native_filesystem_path.hpp","cx/native_filesystem_path.hpp"),
                  ("runtime/include/cx/filesystem_directory.hpp","cx/filesystem_directory.hpp"),
                  ("runtime/include/cx/filesystem_recursive_directory.hpp","cx/filesystem_recursive_directory.hpp"),
                  ("runtime/include/cx/filesystem_remove_tree.hpp","cx/filesystem_remove_tree.hpp"),
                  ("runtime/include/cx/filesystem_links.hpp","cx/filesystem_links.hpp"),
                  ("runtime/include/cx/filesystem_copy_tree.hpp","cx/filesystem_copy_tree.hpp"),
                  ("runtime/include/cx/native_shared_ptr.hpp","cx/native_shared_ptr.hpp"),
                  ("runtime/include/cx/native_shared_count.hpp","cx/native_shared_count.hpp"),
                  ("runtime/include/cx/native_pinned_regular_read_linux.hpp","cx/native_pinned_regular_read_linux.hpp"))
FS_PATHS_MEMBERS=(("filesystem.cpp","paths.obj"),("filesystem_links.cpp","canonical.obj"),
                  ("filesystem_directory.cpp","directory.obj"),
                  ("native_pinned_regular_read_linux.cpp","pinnedread.obj"))

def component_selection(values):
    if len(values)>1 or any(x not in ("core","modules","core-headers","core-module","system","network","freestanding-errno","freestanding-stdio","freestanding-headers","freestanding-runtime") for x in values):
        raise ValueError("unsupported or duplicate Native SDK component selection")
    if values==["freestanding-runtime"]:return ["core","freestanding-errno","freestanding-stdio","freestanding-headers","freestanding-cstdlib","freestanding-output","freestanding-string","freestanding-functional","freestanding-vector","freestanding-platform","freestanding-process","freestanding-memory","freestanding-stdexcept","freestanding-worker","freestanding-system-error","freestanding-fs-paths"]
    if values==["freestanding-stdio"]:return ["core","freestanding-errno","freestanding-stdio"]
    if values==["freestanding-headers"]:return ["core","freestanding-headers"]
    if values==["freestanding-errno"]:return ["core","freestanding-errno"]
    if values==["network"]:return ["core","network"]
    if values==["system"]:return ["core","system"]
    if values==["core-module"]:return ["core","core-headers","core-module"]
    if values==["core-headers"]:return ["core","core-headers"]
    return ["core","modules"] if values==["modules"] else ["core"]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--root",required=True,type=Path)
    p.add_argument("--target",required=True)
    p.add_argument("--json",action="store_true",required=True)
    p.add_argument("--component",action="append",default=[],help="core (default), modules, core-headers, core-module, system, network, freestanding-errno, freestanding-stdio, freestanding-headers or freestanding-runtime")
    p.add_argument("--cx-include",type=Path,help="explicit CX support include directory for public Core selection")
    a=p.parse_args()
    if a.target!="linux-x64":raise ValueError("unsupported Native SDK target: "+a.target)
    selected=component_selection(a.component)
    modular="modules" in selected
    public_headers="core-headers" in selected
    core_module="core-module" in selected
    system="system" in selected
    network="network" in selected
    freestanding_errno="freestanding-errno" in selected
    freestanding_stdio="freestanding-stdio" in selected
    freestanding_headers="freestanding-headers" in selected
    freestanding_cstdlib="freestanding-cstdlib" in selected
    freestanding_output="freestanding-output" in selected
    freestanding_string="freestanding-string" in selected
    freestanding_functional="freestanding-functional" in selected
    freestanding_vector="freestanding-vector" in selected
    freestanding_platform="freestanding-platform" in selected
    freestanding_process="freestanding-process" in selected
    freestanding_memory="freestanding-memory" in selected
    freestanding_stdexcept="freestanding-stdexcept" in selected
    freestanding_worker="freestanding-worker" in selected
    freestanding_system_error="freestanding-system-error" in selected
    freestanding_fs_paths="freestanding-fs-paths" in selected
    profile="native-freestanding-runtime" if freestanding_stdio and freestanding_headers else "native-freestanding-stdio" if freestanding_stdio else "native-freestanding-headers" if freestanding_headers else "native-freestanding-errno" if freestanding_errno else "native-network" if network else "native-system" if system else "native-core-module" if core_module else "native-core-headers" if public_headers else "native-modular" if modular else "native-minimal"
    if public_headers != (a.cx_include is not None):
        raise ValueError("explicit --cx-include is required only for a public Core component")
    if public_headers:
        if not a.cx_include.is_absolute() or a.cx_include!=Path(os.path.normpath(a.cx_include)):
            raise ValueError("Core include source must be an explicit absolute normalized directory")
        ordinary(a.cx_include,True)
    root=a.root
    if not root.is_absolute() or root==root.parent or root!=Path(os.path.normpath(root)):
        raise ValueError("SDK root must be an explicit new absolute normalized path")
    ordinary(root.parent,True)
    if os.path.lexists(root):raise ValueError("SDK root already exists: "+str(root))
    compiler=a.compiler.absolute();s=ordinary(compiler)
    if not s.st_mode&0o111:raise ValueError("Native CXC is not executable")
    version=json.loads(actual([compiler,"--backend=native","--compile-device=cpu","--version","--json"])[0])
    if version.get("frontend")!="CXCfronted" or version.get("sdkDiscoverySchema")!="cxc.native-sdk-discovery.v1" or version.get("sdkAssemblyScope")!="native-sdk-components-v1" or version.get("corePackagingScope")!="native-core-package-v1" or version.get("systemFoundationScope")!="native-system-foundation-v1" or version.get("networkFoundationScope")!="native-loopback-foundation-v1":
        raise ValueError("current Native CXC SDK producer is required")
    if freestanding_process and version.get("freestandingProcessScope")!="native-pinned-sibling-process-v1":
        raise ValueError("compiler lacks exact Native freestanding process scope")
    if freestanding_memory and version.get("freestandingMemoryScope")!="native-selected-allocation-v1":
        raise ValueError("compiler lacks exact Native freestanding memory scope")
    if freestanding_stdexcept and version.get("freestandingStdexceptScope")!="native-finite-stdexcept-v1":
        raise ValueError("compiler lacks exact Native freestanding stdexcept scope")
    if freestanding_worker and version.get("freestandingWorkerScope")!="native-joinable-worker-v4":
        raise ValueError("compiler lacks exact Native freestanding worker scope")
    if freestanding_system_error and version.get("freestandingSystemErrorScope")!="native-selected-system-error-v1":
        raise ValueError("compiler lacks exact Native freestanding system_error scope")
    if freestanding_fs_paths and version.get("freestandingFsPathsScope")!="native-counted-fs-paths-v4":
        raise ValueError("compiler lacks exact Native freestanding fs_paths scope")
    if freestanding_platform and version.get("freestandingPlatformScope")!="native-linux-platform-paths-v13":
        raise ValueError("compiler lacks exact Native freestanding platform scope")
    if freestanding_functional and version.get("freestandingFunctionalScope")!="native-owning-functional-v2":
        raise ValueError("compiler lacks exact Native freestanding functional scope")
    if freestanding_vector and version.get("freestandingVectorScope")!="native-finite-vector-v1":
        raise ValueError("compiler lacks exact Native freestanding vector scope")
    if freestanding_string and version.get("freestandingStringScope")!="native-owned-char-string-v1":
        raise ValueError("compiler lacks exact Native freestanding string scope")
    if freestanding_output and version.get("freestandingOutputScope")!="native-freestanding-output-v1":
        raise ValueError("selected CXC lacks actual explicit Native output provider")
    if freestanding_cstdlib and version.get("freestandingCstdlibScope")!="native-freestanding-cstdlib-v1":
        raise ValueError("selected CXC lacks actual scoped freestanding cstdlib provider")
    if (freestanding_stdio or freestanding_headers) and version.get("freestandingRuntimeScope")!="native-freestanding-runtime-v1":
        raise ValueError("selected CXC lacks actual scoped freestanding runtime profile")
    if freestanding_errno and version.get("freestandingErrnoScope")!="native-freestanding-errno-v1":
        raise ValueError("current Native freestanding errno producer is required")
    stage=Path(tempfile.mkdtemp(prefix=".cxc-native-sdk-",dir=root.parent))
    committed=False
    try:
        (stage/"bin").mkdir()
        (stage/"sysroot/usr/include").mkdir(parents=True)
        (stage/"sysroot/usr/lib").mkdir(parents=True)
        (stage/"share/cxc").mkdir(parents=True)
        build=stage/"build";build.mkdir()
        driver=stage/"bin/cxc"
        shutil.copy2(compiler,driver)
        files={"bin/cxc":{"kind":"native-driver"}}
        header_bytes=0
        for name in HEADERS:
            src=SDK/"native-minimal/include"/name
            size=ordinary(src).st_size
            if not 0<size<=65536:raise ValueError("invalid bounded native header: "+name)
            rel="sysroot/usr/include/"+name
            shutil.copy2(src,stage/rel)
            files[rel]={"kind":"native-header"}
            header_bytes+=size
        core_header_bytes=0
        if public_headers:
            for name in CORE_HEADERS:
                src=a.cx_include/name
                size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid bounded public Core header: "+name)
                rel=CORE_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel)
                files[rel]={"kind":"native-core-header"}
                core_header_bytes+=size
        members=[];build_elapsed=0
        for name in ("memory","string"):
            src=SDK/"runtime"/(name+".cpp");ordinary(src)
            obj=build/(name+".obj")
            _,elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-ffreestanding","-O0","-nostdinc","-nostdinc++","-c",src,"-o",obj])
            build_elapsed+=elapsed
            size=ordinary(obj).st_size
            if not 0<size<=MAX_OBJECT:raise ValueError("invalid actual SDK runtime object")
            members.append((name+".obj",obj.read_bytes()))
        archive=archive_bytes(members)
        (stage/ARCHIVE).write_bytes(archive)
        files[ARCHIVE]={"kind":"native-runtime-archive"}
        module_elapsed=module_bmi_bytes=module_object_bytes=module_records=0
        core_module_elapsed=core_module_bmi_bytes=core_module_object_bytes=core_module_records=0
        if modular or core_module:
            name="cx.core" if core_module else "cx.sdk"
            module_source=SDK/"native-minimal/modules"/(name+".cppm")
            ordinary(module_source)
            module_base=CORE_MODULE_BASE if core_module else MODULE_BASE
            module_obj=stage/(module_base+".obj"); module_obj.parent.mkdir(parents=True)
            module_bmi=stage/(module_base+".bmi")
            provider_facts=build/"module.json"; safety=build/"module.jsonl"
            _,module_elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                "-std=c++23","-ffreestanding","-O0","-nostdinc","-nostdinc++","--strict","-c",module_source,
                "--module-provider="+name,"--module-bmi="+str(module_bmi),
                "--module-facts="+str(provider_facts),"--safety-report="+str(safety),"-o",module_obj])
            for path in (module_bmi,module_obj,provider_facts,safety):
                if not 0<ordinary(path).st_size<=MAX_OBJECT:
                    raise ValueError("invalid actual SDK module output")
            proof=json.loads(provider_facts.read_text())
            summaries=[row for row in (json.loads(line) for line in safety.read_text().splitlines()) if row.get("kind")=="summary"]
            if (len(summaries)!=1 or not all(summaries[0].get(k) is True for k in ("accepted","validatedABI","validatedObject"))
                or summaries[0].get("errors")!=0
                or proof.get("schema")!="cxc.native-module-provider.v1" or proof.get("module")!=name
                or proof.get("target")!="linux-x64" or proof.get("cxxEdition")!=23
                or not all(proof.get(k) is True for k in ("accepted","validatedBmi","validatedObject"))):
                raise ValueError("actual SDK Native module provider proof was not accepted")
            module_bmi_bytes=module_bmi.stat().st_size;module_object_bytes=module_obj.stat().st_size
            module_records=proof["exportedFunctions"]
            if not (module_records==proof["bmiReadRecords"]==proof["bmiWriteRecords"]==2 and
                    module_bmi_bytes==proof["bmiBytes"] and module_object_bytes==proof["objectBytes"]):
                raise ValueError("actual SDK module provider output extent mismatch")
            provider_facts.unlink();safety.unlink()
            files[module_base+".bmi"]={"kind":"native-module-bmi"}
            files[module_base+".obj"]={"kind":"native-module-object"}
            if core_module:
                core_module_elapsed,core_module_bmi_bytes,core_module_object_bytes,core_module_records=module_elapsed,module_bmi_bytes,module_object_bytes,module_records
                module_elapsed=module_bmi_bytes=module_object_bytes=module_records=0
        system_header_bytes=system_archive_bytes=system_object_bytes=system_elapsed=system_members=0
        network_header_bytes=network_archive_bytes=network_object_bytes=network_elapsed=network_members=0
        if system or network:
            name="network" if network else "system"
            header=SDK/"native-minimal"/name/"include/cxc"/(name+".h")
            header_bytes_selected=ordinary(header).st_size
            if not 0<header_bytes_selected<=65536:raise ValueError("invalid bounded native selected runtime header")
            header_dest=NETWORK_HEADER if network else SYSTEM_HEADER
            archive_dest=NETWORK_ARCHIVE if network else SYSTEM_ARCHIVE
            (stage/header_dest).parent.mkdir(parents=True)
            shutil.copy2(header,stage/header_dest)
            files[header_dest]={"kind":"native-"+name+"-header"}
            src=SDK/"runtime"/("loopback_foundation.cpp" if network else "system_foundation.cpp")
            ordinary(src);ordinary(SDK/"runtime/kernel.hpp")
            member="loopback.obj" if network else "system.obj"
            obj=build/member
            _,elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-ffreestanding","-O0","-nostdinc","-nostdinc++","-c",src,"-o",obj])
            object_bytes=ordinary(obj).st_size
            if not 0<object_bytes<=MAX_OBJECT:raise ValueError("invalid actual native selected runtime object")
            image=archive_bytes([(member,obj.read_bytes())])
            (stage/archive_dest).write_bytes(image)
            files[archive_dest]={"kind":"native-"+name+"-archive"}
            obj.unlink()
            if network:
                network_header_bytes,network_archive_bytes,network_object_bytes,network_elapsed,network_members=header_bytes_selected,len(image),object_bytes,elapsed,1
            else:
                system_header_bytes,system_archive_bytes,system_object_bytes,system_elapsed,system_members=header_bytes_selected,len(image),object_bytes,elapsed,1
        errno_header_bytes=errno_archive_bytes=errno_object_bytes=errno_elapsed=errno_members=0
        if freestanding_errno:
            for original,name in ERRNO_HEADERS:
                src=SDK/original
                size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine freestanding errno header")
                rel=ERRNO_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel)
                files[rel]={"kind":"native-errno-header"}
                errno_header_bytes+=size
            src=SDK/"runtime/errno.cpp";ordinary(src)
            obj=build/"errno.obj"
            _,errno_elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                "-std=c++23","-ffreestanding","-O0","-nostdinc","-nostdinc++","-c",src,"-o",obj])
            errno_object_bytes=ordinary(obj).st_size
            if not 0<errno_object_bytes<=MAX_OBJECT:raise ValueError("invalid actual errno runtime object")
            image=archive_bytes([("errno.obj",obj.read_bytes())])
            (stage/ERRNO_ARCHIVE).write_bytes(image);files[ERRNO_ARCHIVE]={"kind":"native-errno-archive"}
            errno_archive_bytes=len(image);errno_members=1;obj.unlink()
        stdio_header_bytes=stdio_archive_bytes=stdio_object_bytes=stdio_elapsed=stdio_members=freestanding_header_bytes=0
        if freestanding_stdio:
            # The genuine already-built core+errno subset is a complete
            # freestanding-errno SDK in the private, unpublished stage.
            # Consume that real selected subset for each actual stdio
            # runtime compile; bare C++ -ffreestanding is not an implicit
            # Native compiler mode. Final manifest is written only after
            # every stdio member and selected header has been produced.
            (stage/"share/cxc/sdk.json").write_text(json.dumps({"schema":"cxc.sdk.v1",
                "profile":"native-freestanding-errno","version":version["version"],
                "host":"linux","triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc","sysroot":"sysroot",
                "files":files},separators=(",",":")))
            for original,name in STDIO_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine freestanding stdio header")
                rel=STDIO_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-stdio-header"};stdio_header_bytes+=size
            actual_members=[]
            # The explicit selected SDK is input-only. Keep actual compile
            # outputs in a distinct private sibling directory; the driver
            # must continue to refuse mutation inside any selected SDK root.
            with tempfile.TemporaryDirectory(prefix=".cxc-native-stdio-",dir=root.parent) as private_build:
                output=Path(private_build)
                for filename,member in STDIO_MEMBERS:
                    src=SDK/"runtime"/filename;ordinary(src);obj=output/member
                    _,elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                        "-std=c++23","-ffreestanding","-fno-exceptions","--sysroot="+str(stage/"sysroot"),
                        "--sdk-component=freestanding-errno","-O0","-nostdinc","-nostdinc++",
                        "-I",SDK/"runtime/include","-c",src,"-o",obj])
                    size=ordinary(obj).st_size
                    if not 0<size<=MAX_OBJECT:raise ValueError("invalid actual freestanding stdio object")
                    stdio_elapsed+=elapsed;stdio_object_bytes+=size
                    actual_members.append((member,obj.read_bytes()));obj.unlink()
            image=archive_bytes(actual_members)
            (stage/STDIO_ARCHIVE).write_bytes(image);files[STDIO_ARCHIVE]={"kind":"native-stdio-archive"}
            stdio_archive_bytes=len(image);stdio_members=len(actual_members)
        output_header_bytes=output_archive_bytes=output_object_bytes=output_elapsed=output_members=0
        if freestanding_output:
            # The genuinely completed core+errno+stdio subset is a private
            # complete stdio SDK. The selected output provider consumes its
            # real <cstdio>/FILE ABI, never a host stream facade.
            (stage/"share/cxc/sdk.json").write_text(json.dumps({"schema":"cxc.sdk.v1",
                "profile":"native-freestanding-stdio","version":version["version"],
                "host":"linux","triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc","sysroot":"sysroot",
                "files":files},separators=(",",":")))
            for original,name in OUTPUT_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native output header")
                rel=OUTPUT_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-output-header"};output_header_bytes+=size
            with tempfile.TemporaryDirectory(prefix=".cxc-native-output-",dir=root.parent) as private_build:
                obj=Path(private_build)/"output.obj";src=SDK/"runtime/native_output.cpp";ordinary(src)
                _,output_elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                    "-std=c++23","-ffreestanding","-fno-exceptions","--sysroot="+str(stage/"sysroot"),
                    "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++","-c",src,"-o",obj])
                output_object_bytes=ordinary(obj).st_size
                if not 0<output_object_bytes<=MAX_OBJECT:raise ValueError("invalid actual Native output object")
                image=archive_bytes([("output.obj",obj.read_bytes())])
            (stage/OUTPUT_ARCHIVE).write_bytes(image);files[OUTPUT_ARCHIVE]={"kind":"native-output-archive"}
            output_archive_bytes=len(image);output_members=1
        if freestanding_headers:
            for original,name in FREESTANDING_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine freestanding bounded header")
                rel=FREESTANDING_HEADERS_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-freestanding-header"};freestanding_header_bytes+=size
        cstdlib_header_bytes=cstdlib_archive_bytes=cstdlib_object_bytes=cstdlib_elapsed=cstdlib_members=0
        if freestanding_cstdlib:
            # Combined profile shares the actual host allocator already
            # provided by the stdio archive. Compile only the four actual
            # cstdlib providers against the genuine private core+errno
            # manifest, in an output-only sibling as for stdio.
            for original,name in CSTDLIB_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine freestanding cstdlib header")
                rel=CSTDLIB_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-cstdlib-header"};cstdlib_header_bytes+=size
            actual_members=[]
            with tempfile.TemporaryDirectory(prefix=".cxc-native-cstdlib-",dir=root.parent) as private_build:
                output=Path(private_build)
                for filename,member in CSTDLIB_MEMBERS:
                    src=SDK/"runtime"/filename;ordinary(src);obj=output/member
                    _,elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                        "-std=c++23","-ffreestanding","-fno-exceptions","--sysroot="+str(stage/"sysroot"),
                        "--sdk-component=freestanding-errno","-O0","-nostdinc","-nostdinc++",
                        "-I",SDK/"runtime/include","-c",src,"-o",obj])
                    size=ordinary(obj).st_size
                    if not 0<size<=MAX_OBJECT:raise ValueError("invalid actual freestanding cstdlib object")
                    cstdlib_elapsed+=elapsed;cstdlib_object_bytes+=size
                    actual_members.append((member,obj.read_bytes()));obj.unlink()
            image=archive_bytes(actual_members)
            (stage/CSTDLIB_ARCHIVE).write_bytes(image);files[CSTDLIB_ARCHIVE]={"kind":"native-cstdlib-archive"}
            cstdlib_archive_bytes=len(image);cstdlib_members=len(actual_members)
        string_header_bytes=0
        if freestanding_string:
            for original,name in STRING_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native string header")
                rel=STRING_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-string-header"};string_header_bytes+=size
        functional_header_bytes=functional_archive_bytes=functional_object_bytes=functional_elapsed=functional_members=0
        if freestanding_functional:
            # The true private core+errno+stdio SDK is complete already.
            # This provider is the existing exception_base source and its
            # direct local declaration only; keep actual EH enabled and do
            # not consume the not-yet-published combined component.
            for original,name in FUNCTIONAL_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native functional header")
                rel=FUNCTIONAL_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-functional-header"};functional_header_bytes+=size
            with tempfile.TemporaryDirectory(prefix=".cxc-native-functional-",dir=root.parent) as private_build:
                obj=Path(private_build)/"exception.obj";src=SDK/"runtime/exception_base.cpp";ordinary(src)
                _,functional_elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                    "-std=c++23","-ffreestanding","--sysroot="+str(stage/"sysroot"),
                    "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++",
                    "-DCX_NATIVE_SELECTED_FUNCTIONAL=1","-c",src,"-o",obj])
                functional_object_bytes=ordinary(obj).st_size
                if not 0<functional_object_bytes<=MAX_OBJECT:raise ValueError("invalid actual Native functional object")
                image=archive_bytes([("exception.obj",obj.read_bytes())])
            (stage/FUNCTIONAL_ARCHIVE).write_bytes(image);files[FUNCTIONAL_ARCHIVE]={"kind":"native-functional-archive"}
            functional_archive_bytes=len(image);functional_members=1
        vector_header_bytes=0
        if freestanding_vector:
            for original,name in VECTOR_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native vector header")
                rel=VECTOR_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-vector-header"};vector_header_bytes+=size
        platform_header_bytes=platform_archive_bytes=platform_object_bytes=platform_elapsed=platform_members=0
        if freestanding_platform:
            for original,name in PLATFORM_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native platform header")
                rel=PLATFORM_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-platform-header"};platform_header_bytes+=size
            actual_members=[]
            with tempfile.TemporaryDirectory(prefix=".cxc-native-platform-",dir=root.parent) as private_build:
                output=Path(private_build)
                for filename,member in PLATFORM_MEMBERS:
                    src=SDK/"runtime"/filename;ordinary(src);obj=output/member
                    _,elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                        "-std=c++23","-ffreestanding","-fno-exceptions","--sysroot="+str(stage/"sysroot"),
                        "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++","-c",src,"-o",obj])
                    size=ordinary(obj).st_size
                    if not 0<size<=MAX_OBJECT:raise ValueError("invalid actual Native platform object")
                    platform_elapsed+=elapsed;platform_object_bytes+=size
                    actual_members.append((member,obj.read_bytes()));obj.unlink()
                image=archive_bytes(actual_members)
            (stage/PLATFORM_ARCHIVE).write_bytes(image);files[PLATFORM_ARCHIVE]={"kind":"native-platform-archive"}
            platform_archive_bytes=len(image);platform_members=len(actual_members)
        process_header_bytes=process_archive_bytes=process_object_bytes=process_elapsed=process_members=0
        if freestanding_process:
            for original,name in PROCESS_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native process header")
                rel=PROCESS_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-process-header"};process_header_bytes+=size
            with tempfile.TemporaryDirectory(prefix=".cxc-native-process-",dir=root.parent) as private_build:
                obj=Path(private_build)/"process.obj";src=SDK/"runtime/native_process_linux.cpp";ordinary(src)
                _,process_elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                    "-std=c++23","-ffreestanding","-fno-exceptions","--sysroot="+str(stage/"sysroot"),
                    "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++","-c",src,"-o",obj])
                process_object_bytes=ordinary(obj).st_size
                if not 0<process_object_bytes<=MAX_OBJECT:raise ValueError("invalid actual Native process object")
                image=archive_bytes([("process.obj",obj.read_bytes())])
            (stage/PROCESS_ARCHIVE).write_bytes(image);files[PROCESS_ARCHIVE]={"kind":"native-process-archive"}
            process_archive_bytes=len(image);process_members=1
        memory_header_bytes=memory_archive_bytes=memory_object_bytes=memory_elapsed=memory_members=0
        if freestanding_memory:
            for original,name in MEMORY_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native memory header")
                rel=MEMORY_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-memory-header"};memory_header_bytes+=size
            # The existing private stdio manifest remains complete while
            # the complete actual combined runtime is still being assembled.
            # The provider includes the actual source-owned C allocator
            # declarations directly, without routing an unselected SDK header.
            # EH is required.
            with tempfile.TemporaryDirectory(prefix=".cxc-native-memory-",dir=root.parent) as private_build:
                obj=Path(private_build)/"allocation.obj";src=SDK/"runtime/native_memory_allocation.cpp";ordinary(src)
                _,memory_elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                    "-std=c++23","-ffreestanding","--sysroot="+str(stage/"sysroot"),
                    "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++",
                    "-c",src,"-o",obj])
                memory_object_bytes=ordinary(obj).st_size
                if not 0<memory_object_bytes<=MAX_OBJECT:raise ValueError("invalid actual Native memory object")
                image=archive_bytes([("allocation.obj",obj.read_bytes())])
            (stage/MEMORY_ARCHIVE).write_bytes(image);files[MEMORY_ARCHIVE]={"kind":"native-memory-archive"}
            memory_archive_bytes=len(image);memory_members=1
        stdexcept_header_bytes=stdexcept_archive_bytes=stdexcept_object_bytes=stdexcept_elapsed=stdexcept_members=0
        if freestanding_stdexcept:
            for original,name in STDEXCEPT_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native stdexcept header")
                rel=STDEXCEPT_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-stdexcept-header"};stdexcept_header_bytes+=size
            # The existing private stdio manifest remains complete while
            # the complete actual combined runtime is still being assembled.
            # Use the genuine owned ABI source include directory; never
            # expose the unselected partially assembled sysroot headers.
            # EH is required.
            with tempfile.TemporaryDirectory(prefix=".cxc-native-stdexcept-",dir=root.parent) as private_build:
                obj=Path(private_build)/"stdexcept.obj";src=SDK/"runtime/native_stdexcept.cpp";ordinary(src)
                _,stdexcept_elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                    "-std=c++23","-ffreestanding","--sysroot="+str(stage/"sysroot"),
                    "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++",
                    "-I",SDK/"runtime/include","-c",src,"-o",obj])
                stdexcept_object_bytes=ordinary(obj).st_size
                if not 0<stdexcept_object_bytes<=MAX_OBJECT:raise ValueError("invalid actual Native stdexcept object")
                image=archive_bytes([("stdexcept.obj",obj.read_bytes())])
            (stage/STDEXCEPT_ARCHIVE).write_bytes(image);files[STDEXCEPT_ARCHIVE]={"kind":"native-stdexcept-archive"}
            stdexcept_archive_bytes=len(image);stdexcept_members=1
        worker_header_bytes=worker_archive_bytes=worker_object_bytes=worker_elapsed=worker_members=0
        if freestanding_worker:
            for original,name in WORKER_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native worker header")
                rel=WORKER_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-worker-header"};worker_header_bytes+=size
            actual_members=[]
            with tempfile.TemporaryDirectory(prefix=".cxc-native-worker-",dir=root.parent) as private_build:
                output=Path(private_build)
                for filename,member in WORKER_MEMBERS:
                    src=SDK/"runtime"/filename;ordinary(src);obj=output/member
                    _,elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                        "-std=c++23","-ffreestanding","--sysroot="+str(stage/"sysroot"),
                        "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++",
                        "-I",SDK/"native-minimal/freestanding-memory/include","-I",SDK/"runtime/include",
                        "-c",src,"-o",obj])
                    size=ordinary(obj).st_size
                    if not 0<size<=MAX_OBJECT:raise ValueError("invalid actual Native worker object")
                    worker_elapsed+=elapsed;worker_object_bytes+=size
                    actual_members.append((member,obj.read_bytes()));obj.unlink()
            image=archive_bytes(actual_members)
            (stage/WORKER_ARCHIVE).write_bytes(image);files[WORKER_ARCHIVE]={"kind":"native-worker-archive"}
            worker_archive_bytes=len(image);worker_members=len(actual_members)
        system_error_header_bytes=system_error_archive_bytes=system_error_object_bytes=system_error_elapsed=system_error_members=0
        if freestanding_system_error:
            for original,name in SYSTEM_ERROR_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native system_error header")
                rel=SYSTEM_ERROR_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-system-error-header"};system_error_header_bytes+=size
            actual_members=[]
            with tempfile.TemporaryDirectory(prefix=".cxc-native-system-error-",dir=root.parent) as private_build:
                output=Path(private_build)
                for filename,member in SYSTEM_ERROR_MEMBERS:
                    src=SDK/"runtime"/filename;ordinary(src);obj=output/member
                    _,elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                        "-std=c++23","-ffreestanding","--sysroot="+str(stage/"sysroot"),
                        "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++",
                        "-I",SDK/"native-minimal/freestanding-stdexcept/include",
                        "-I",SDK/"native-minimal/freestanding-string/include",
                        "-I",SDK/"native-minimal/freestanding-cstdlib/include",
                        "-I",SDK/"native-minimal/freestanding-headers/include","-I",SDK/"runtime/include",
                        "-c",src,"-o",obj])
                    size=ordinary(obj).st_size
                    if not 0<size<=MAX_OBJECT:raise ValueError("invalid actual Native system_error object")
                    system_error_elapsed+=elapsed;system_error_object_bytes+=size
                    actual_members.append((member,obj.read_bytes()));obj.unlink()
            image=archive_bytes(actual_members)
            (stage/SYSTEM_ERROR_ARCHIVE).write_bytes(image);files[SYSTEM_ERROR_ARCHIVE]={"kind":"native-system-error-archive"}
            system_error_archive_bytes=len(image);system_error_members=len(actual_members)
        fs_paths_header_bytes=fs_paths_archive_bytes=fs_paths_object_bytes=fs_paths_elapsed=fs_paths_members=0
        if freestanding_fs_paths:
            for original,name in FS_PATHS_HEADERS:
                src=SDK/original;size=ordinary(src).st_size
                if not 0<size<=65536:raise ValueError("invalid genuine Native fs_paths header")
                rel=FS_PATHS_INCLUDE+"/"+name
                (stage/rel).parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(src,stage/rel);files[rel]={"kind":"native-fs-paths-header"};fs_paths_header_bytes+=size
            actual_members=[]
            with tempfile.TemporaryDirectory(prefix=".cxc-native-fs-paths-",dir=root.parent) as private_build:
                output=Path(private_build)
                for filename,member in FS_PATHS_MEMBERS:
                    src=SDK/"runtime"/filename;ordinary(src);obj=output/member
                    _,elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux",
                        "-std=c++23","-ffreestanding","--sysroot="+str(stage/"sysroot"),
                        "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++",
                        "-DCX_NATIVE_SELECTED_FS_PATHS=1","-fno-exceptions",
                        "-c",src,"-o",obj])
                    size=ordinary(obj).st_size
                    if not 0<size<=MAX_OBJECT:raise ValueError("invalid actual Native fs_paths object")
                    fs_paths_elapsed+=elapsed;fs_paths_object_bytes+=size
                    actual_members.append((member,obj.read_bytes()));obj.unlink()
            image=archive_bytes(actual_members)
            (stage/FS_PATHS_ARCHIVE).write_bytes(image);files[FS_PATHS_ARCHIVE]={"kind":"native-fs-paths-archive"}
            fs_paths_archive_bytes=len(image);fs_paths_members=len(actual_members)
        (stage/"share/cxc/sdk.json").write_text(json.dumps({"schema":"cxc.sdk.v1","profile":profile,
            "version":version["version"],"host":"linux","triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc","sysroot":"sysroot","files":files},separators=(",",":")))
        for name,_ in members:(build/name).unlink()
        build.rmdir()
        def discovery(prefix):
            raw,_=actual([prefix/"bin/cxc","sdk","inspect","--root",prefix,"--target","linux-x64","--json"]+(["--component",a.component[0]] if len(selected)>1 else []))
            d=json.loads(raw)
            if (not d.get("accepted") or d.get("root")!=str(prefix) or d["work"]["archiveMembers"]!=2 or d.get("assemblyScope")!="native-sdk-components-v1" or d.get("installedComponents")!=selected or d.get("selectedComponents")!=selected or
                (d["work"]["moduleBmiBytes"],d["work"]["moduleObjectBytes"],d["work"]["moduleRecords"])!=(module_bmi_bytes,module_object_bytes,module_records) or
                (d["work"]["coreModuleBmiBytes"],d["work"]["coreModuleObjectBytes"],d["work"]["coreModuleRecords"])!=(core_module_bmi_bytes,core_module_object_bytes,core_module_records) or
                d["work"]["coreHeaderFiles"]!=(len(CORE_HEADERS) if public_headers else 0) or
                (public_headers and d["components"]["core-headers"]["headerExtentBytes"]!=core_header_bytes) or
                d["work"]["systemHeaderFiles"]!=int(system) or d["work"]["systemArchiveBytes"]!=system_archive_bytes or
                d["work"]["systemArchiveMembers"]!=system_members or
                (system and d["components"]["system"]["headerExtentBytes"]!=system_header_bytes) or
                d["work"]["networkHeaderFiles"]!=int(network) or d["work"]["networkArchiveBytes"]!=network_archive_bytes or
                d["work"]["networkArchiveMembers"]!=network_members or
                (network and d["components"]["network"]["headerExtentBytes"]!=network_header_bytes) or
                d["work"]["errnoHeaderFiles"]!=(len(ERRNO_HEADERS) if freestanding_errno else 0) or
                d["work"]["errnoArchiveBytes"]!=errno_archive_bytes or
                d["work"]["errnoArchiveMembers"]!=errno_members or
                (freestanding_errno and d["components"]["freestanding-errno"]["headerExtentBytes"]!=errno_header_bytes) or
                d["work"]["stdioHeaderFiles"]!=(len(STDIO_HEADERS) if freestanding_stdio else 0) or
                d["work"]["stdioArchiveBytes"]!=stdio_archive_bytes or d["work"]["stdioArchiveMembers"]!=stdio_members or
                (freestanding_stdio and d["components"]["freestanding-stdio"]["headerExtentBytes"]!=stdio_header_bytes) or
                d["work"]["freestandingHeaderFiles"]!=(len(FREESTANDING_HEADERS) if freestanding_headers else 0) or
                (freestanding_headers and d["components"]["freestanding-headers"]["headerExtentBytes"]!=freestanding_header_bytes) or
                d["work"]["cstdlibHeaderFiles"]!=(len(CSTDLIB_HEADERS) if freestanding_cstdlib else 0) or
                d["work"]["cstdlibArchiveBytes"]!=cstdlib_archive_bytes or d["work"]["cstdlibArchiveMembers"]!=cstdlib_members or
                (freestanding_cstdlib and d["components"]["freestanding-cstdlib"]["headerExtentBytes"]!=cstdlib_header_bytes) or
                d["work"]["outputHeaderFiles"]!=(len(OUTPUT_HEADERS) if freestanding_output else 0) or
                d["work"]["outputArchiveBytes"]!=output_archive_bytes or d["work"]["outputArchiveMembers"]!=output_members or
                (freestanding_output and d["components"]["freestanding-output"]["headerExtentBytes"]!=output_header_bytes) or
                d["work"]["stringHeaderFiles"]!=(len(STRING_HEADERS) if freestanding_string else 0) or
                d["work"]["stringHeaderBytes"]!=0 or
                (freestanding_string and d["components"]["freestanding-string"]["headerExtentBytes"]!=string_header_bytes) or
                d["work"]["functionalHeaderFiles"]!=(len(FUNCTIONAL_HEADERS) if freestanding_functional else 0) or
                d["work"]["functionalHeaderBytes"]!=0 or
                d["work"]["functionalArchiveBytes"]!=functional_archive_bytes or d["work"]["functionalArchiveMembers"]!=functional_members or
                (freestanding_functional and d["components"]["freestanding-functional"]["headerExtentBytes"]!=functional_header_bytes) or
                d["work"]["vectorHeaderFiles"]!=(len(VECTOR_HEADERS) if freestanding_vector else 0) or
                d["work"]["vectorHeaderBytes"]!=0 or
                (freestanding_vector and d["components"]["freestanding-vector"]["headerExtentBytes"]!=vector_header_bytes) or
                d["work"]["platformHeaderFiles"]!=(len(PLATFORM_HEADERS) if freestanding_platform else 0) or
                d["work"]["platformHeaderBytes"]!=0 or
                d["work"]["platformArchiveBytes"]!=platform_archive_bytes or d["work"]["platformArchiveMembers"]!=platform_members or
                (freestanding_platform and d["components"]["freestanding-platform"]["headerExtentBytes"]!=platform_header_bytes) or
                d["work"]["processHeaderFiles"]!=(len(PROCESS_HEADERS) if freestanding_process else 0) or
                d["work"]["processHeaderBytes"]!=0 or
                d["work"]["processArchiveBytes"]!=process_archive_bytes or d["work"]["processArchiveMembers"]!=process_members or
                (freestanding_process and d["components"]["freestanding-process"]["headerExtentBytes"]!=process_header_bytes) or
                d["work"]["memoryHeaderFiles"]!=(len(MEMORY_HEADERS) if freestanding_memory else 0) or
                d["work"]["memoryHeaderBytes"]!=0 or
                d["work"]["memoryArchiveBytes"]!=memory_archive_bytes or d["work"]["memoryArchiveMembers"]!=memory_members or
                (freestanding_memory and d["components"]["freestanding-memory"]["headerExtentBytes"]!=memory_header_bytes) or
                d["work"]["stdexceptHeaderFiles"]!=(len(STDEXCEPT_HEADERS) if freestanding_stdexcept else 0) or
                d["work"]["stdexceptHeaderBytes"]!=0 or
                d["work"]["stdexceptArchiveBytes"]!=stdexcept_archive_bytes or d["work"]["stdexceptArchiveMembers"]!=stdexcept_members or
                (freestanding_stdexcept and d["components"]["freestanding-stdexcept"]["headerExtentBytes"]!=stdexcept_header_bytes) or
                d["work"]["workerHeaderFiles"]!=(len(WORKER_HEADERS) if freestanding_worker else 0) or
                d["work"]["workerHeaderBytes"]!=0 or
                d["work"]["workerArchiveBytes"]!=worker_archive_bytes or d["work"]["workerArchiveMembers"]!=worker_members or
                (freestanding_worker and d["components"]["freestanding-worker"]["headerExtentBytes"]!=worker_header_bytes) or
                d["work"]["systemErrorHeaderFiles"]!=(len(SYSTEM_ERROR_HEADERS) if freestanding_system_error else 0) or
                d["work"]["systemErrorHeaderBytes"]!=0 or
                d["work"]["systemErrorArchiveBytes"]!=system_error_archive_bytes or d["work"]["systemErrorArchiveMembers"]!=system_error_members or
                (freestanding_system_error and d["components"]["freestanding-system-error"]["headerExtentBytes"]!=system_error_header_bytes) or
                d["work"]["fsPathsHeaderFiles"]!=(len(FS_PATHS_HEADERS) if freestanding_fs_paths else 0) or
                d["work"]["fsPathsHeaderBytes"]!=0 or
                d["work"]["fsPathsArchiveBytes"]!=fs_paths_archive_bytes or d["work"]["fsPathsArchiveMembers"]!=fs_paths_members or
                (freestanding_fs_paths and d["components"]["freestanding-fs-paths"]["headerExtentBytes"]!=fs_paths_header_bytes)):
                raise ValueError("actual Native SDK discovery did not accept complete installation")
            return d
        discovery(stage)
        stage_stat=stage.stat()
        publish_new(stage,root)
        committed=True
        try: discovered=discovery(root)
        except Exception:
            # Remove only the directory this installation just published,
            # not an existing or concurrently substituted user directory.
            st=root.lstat()
            if stat.S_ISDIR(st.st_mode) and (st.st_dev,st.st_ino)==(stage_stat.st_dev,stage_stat.st_ino):
                shutil.rmtree(root)
            raise
        installed_bytes=sum((root/name).stat().st_size for name in files)+(root/"share/cxc/sdk.json").stat().st_size
        print(json.dumps({"schema":"cxc.native-sdk-install.v1","accepted":True,"root":str(root),
            "driver":str(root/"bin/cxc"),"sysroot":str(root/"sysroot"),"archive":str(root/ARCHIVE),
            "headerFiles":len(HEADERS),"archiveMembers":len(members),"installedBytes":installed_bytes,
            "runtimeObjectBytes":sum(len(data) for _,data in members),"headerBytes":header_bytes,
            "archiveBytes":len(archive),"runtimeCompileElapsedNs":build_elapsed,
            "assemblyScope":"native-sdk-components-v1","selectedComponents":selected,
            "moduleCompileElapsedNs":module_elapsed,"moduleBmiBytes":module_bmi_bytes,
            "moduleObjectBytes":module_object_bytes,"moduleRecords":module_records,
            "coreHeaderFiles":len(CORE_HEADERS) if public_headers else 0,"coreHeaderBytes":core_header_bytes,
            "coreModuleCompileElapsedNs":core_module_elapsed,"coreModuleBmiBytes":core_module_bmi_bytes,
            "coreModuleObjectBytes":core_module_object_bytes,"coreModuleRecords":core_module_records,
            "systemHeaderFiles":int(system),"systemHeaderBytes":system_header_bytes,"systemArchiveBytes":system_archive_bytes,
            "systemObjectBytes":system_object_bytes,"systemArchiveMembers":system_members,"systemCompileElapsedNs":system_elapsed,
            "networkHeaderFiles":int(network),"networkHeaderBytes":network_header_bytes,"networkArchiveBytes":network_archive_bytes,
            "networkObjectBytes":network_object_bytes,"networkArchiveMembers":network_members,"networkCompileElapsedNs":network_elapsed,
            "errnoHeaderFiles":len(ERRNO_HEADERS) if freestanding_errno else 0,"errnoHeaderBytes":errno_header_bytes,
            "errnoArchiveBytes":errno_archive_bytes,"errnoObjectBytes":errno_object_bytes,"errnoArchiveMembers":errno_members,"errnoCompileElapsedNs":errno_elapsed,
            "stdioHeaderFiles":len(STDIO_HEADERS) if freestanding_stdio else 0,"stdioHeaderBytes":stdio_header_bytes,
            "stdioArchiveBytes":stdio_archive_bytes,"stdioObjectBytes":stdio_object_bytes,"stdioArchiveMembers":stdio_members,"stdioCompileElapsedNs":stdio_elapsed,
            "freestandingHeaderFiles":len(FREESTANDING_HEADERS) if freestanding_headers else 0,"freestandingHeaderBytes":freestanding_header_bytes,
            "cstdlibHeaderFiles":len(CSTDLIB_HEADERS) if freestanding_cstdlib else 0,"cstdlibHeaderBytes":cstdlib_header_bytes,
            "cstdlibArchiveBytes":cstdlib_archive_bytes,"cstdlibObjectBytes":cstdlib_object_bytes,"cstdlibArchiveMembers":cstdlib_members,"cstdlibCompileElapsedNs":cstdlib_elapsed,
            "processHeaderFiles":len(PROCESS_HEADERS) if freestanding_process else 0,"processHeaderBytes":process_header_bytes,
            "processArchiveBytes":process_archive_bytes,"processObjectBytes":process_object_bytes,
            "processArchiveMembers":process_members,"processCompileElapsedNs":process_elapsed,
            "memoryHeaderFiles":len(MEMORY_HEADERS) if freestanding_memory else 0,"memoryHeaderBytes":memory_header_bytes,
            "memoryArchiveBytes":memory_archive_bytes,"memoryObjectBytes":memory_object_bytes,
            "memoryArchiveMembers":memory_members,"memoryCompileElapsedNs":memory_elapsed,
            "stdexceptHeaderFiles":len(STDEXCEPT_HEADERS) if freestanding_stdexcept else 0,"stdexceptHeaderBytes":stdexcept_header_bytes,
            "stdexceptArchiveBytes":stdexcept_archive_bytes,"stdexceptObjectBytes":stdexcept_object_bytes,
            "stdexceptArchiveMembers":stdexcept_members,"stdexceptCompileElapsedNs":stdexcept_elapsed,
            "workerHeaderFiles":len(WORKER_HEADERS) if freestanding_worker else 0,"workerHeaderBytes":worker_header_bytes,
            "workerArchiveBytes":worker_archive_bytes,"workerObjectBytes":worker_object_bytes,
            "workerArchiveMembers":worker_members,"workerCompileElapsedNs":worker_elapsed,
            "systemErrorHeaderFiles":len(SYSTEM_ERROR_HEADERS) if freestanding_system_error else 0,"systemErrorHeaderBytes":system_error_header_bytes,
            "systemErrorArchiveBytes":system_error_archive_bytes,"systemErrorObjectBytes":system_error_object_bytes,
            "systemErrorArchiveMembers":system_error_members,"systemErrorCompileElapsedNs":system_error_elapsed,

            "fsPathsHeaderFiles":len(FS_PATHS_HEADERS) if freestanding_fs_paths else 0,"fsPathsHeaderBytes":fs_paths_header_bytes,
            "fsPathsArchiveBytes":fs_paths_archive_bytes,"fsPathsObjectBytes":fs_paths_object_bytes,
            "fsPathsArchiveMembers":fs_paths_members,"fsPathsCompileElapsedNs":fs_paths_elapsed,

            "platformHeaderFiles":len(PLATFORM_HEADERS) if freestanding_platform else 0,"platformHeaderBytes":platform_header_bytes,
            "platformArchiveBytes":platform_archive_bytes,"platformObjectBytes":platform_object_bytes,
            "platformArchiveMembers":platform_members,"platformCompileElapsedNs":platform_elapsed,
            "functionalHeaderFiles":len(FUNCTIONAL_HEADERS) if freestanding_functional else 0,"functionalHeaderBytes":functional_header_bytes,
            "functionalArchiveBytes":functional_archive_bytes,"functionalObjectBytes":functional_object_bytes,
            "functionalArchiveMembers":functional_members,"functionalCompileElapsedNs":functional_elapsed,
            "vectorHeaderFiles":len(VECTOR_HEADERS) if freestanding_vector else 0,"vectorHeaderBytes":vector_header_bytes,
            "stringHeaderFiles":len(STRING_HEADERS) if freestanding_string else 0,"stringHeaderBytes":string_header_bytes,
            "outputHeaderFiles":len(OUTPUT_HEADERS) if freestanding_output else 0,"outputHeaderBytes":output_header_bytes,
            "outputArchiveBytes":output_archive_bytes,"outputObjectBytes":output_object_bytes,"outputArchiveMembers":output_members,"outputCompileElapsedNs":output_elapsed,
            "discovery":discovered},separators=(",",":")))
    finally:
        if not committed and stage.exists():shutil.rmtree(stage)

if __name__=="__main__":
    try:main()
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        print("native SDK installation: "+str(error),file=sys.stderr);sys.exit(2)
