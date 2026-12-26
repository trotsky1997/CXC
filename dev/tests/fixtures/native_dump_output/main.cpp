// SPDX-License-Identifier: Apache-2.0
#include "support/dump_output.h"
#include "driver/native_output_transaction.h"
using cxc::support::DumpIndent;
using cxc::support::PhysicalDumpLines;
using driver::NativeOutputTransaction;
int main() {
    const char lead[5]={'A',0,static_cast<char>(0xff),'\n','\n'};
    char chunk[4096];
    for(unsigned i=0;i<sizeof(chunk);++i)chunk[i]='x';
    {
        NativeOutputTransaction tx("view.bin");
        if(!tx.open())return 1;
        PhysicalDumpLines lines(tx.output(),DumpIndent::module_subtree);
        if(!lines.write(nullptr,0)||!lines.write(lead,3)||!lines.write(lead+3,2))return 2;
        for(unsigned i=0;i<17;++i)if(!lines.write(chunk,sizeof(chunk)))return 3;
        if(!lines.write("\n",1)||!lines.write("tail",4)||!lines.finish()||!lines.finish())return 4;
        if(!tx.commit())return 5;
    }
    {
        NativeOutputTransaction tx("raw.bin");
        if(!tx.open())return 6;
        PhysicalDumpLines lines(tx.output());
        if(!lines.write(lead,sizeof(lead))||!lines.write("end",3)||!lines.finish())return 7;
        if(!tx.commit())return 8;
    }
    {
        NativeOutputTransaction tx("view.bin");
        if(!tx.open())return 9;
        PhysicalDumpLines lines(tx.output(),DumpIndent::module_subtree);
        if(!lines.write("discard",7))return 10;
        // Actual selected provider enters sticky invalid-input status.
        tx.output().write(nullptr,1);
        if(lines.write("suppressed",10)||lines.finish()||lines.good()||tx.commit())return 11;
    }
    {
        NativeOutputTransaction tx("view.bin");
        if(!tx.open())return 12;
        PhysicalDumpLines lines(tx.output(),DumpIndent::module_subtree);
        if(lines.write(nullptr,1)||lines.write("suppressed",10)||lines.finish()||lines.good())return 13;
        // The serializer signalled failure; do not publish and leave owner scope.
    }
    return 42;
}
