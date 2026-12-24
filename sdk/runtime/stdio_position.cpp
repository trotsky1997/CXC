// SPDX-License-Identifier: Apache-2.0
#include "include/cx/stdio_position.hpp"
extern "C" int fgetpos(FILE* stream,fpos_t* position) {
    return cx_stdio_capture_position(stream,position);
}
extern "C" int fsetpos(FILE* stream,const fpos_t* position) {
    return cx_stdio_restore_position(stream,position);
}
