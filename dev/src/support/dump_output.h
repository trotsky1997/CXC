// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "support/dump_output_fwd.h"
#include "support/byte_output.h"

namespace cxc::support {
// Borrow the caller-owned actual output. For module subtree views, reproduce
// getline + four spaces per physical line without materializing the subtree.
// Sticky failure, no ownership transfer, no stream flush/close/publication.
class PhysicalDumpLines {
    DumpOutput& output_;
    bool prefix_;
    bool line_start_=true;
    bool ok_=true;
    bool finished_=false;
public:
    explicit PhysicalDumpLines(DumpOutput& output,DumpIndent indent=DumpIndent::none)
        : output_(output),prefix_(indent==DumpIndent::module_subtree) {}
    PhysicalDumpLines(const PhysicalDumpLines&)=delete;
    PhysicalDumpLines& operator=(const PhysicalDumpLines&)=delete;
    bool good() const {return ok_&&byte_output::good(output_);}
    bool write(const char* data,std::size_t count) {
        if(finished_||!good()||(!data&&count)){ok_=false;return false;}
        if(!count)return true;
        if(!prefix_)return ok_=byte_output::write_data(output_,data,count);
        std::size_t begin=0;
        while(begin<count) {
            if(line_start_&&!byte_output::write_data(output_,"    ",4))return ok_=false;
            std::size_t end=begin;
            while(end<count&&data[end]!='\n')++end;
            line_start_=end<count;
            if(line_start_)++end;
            if(!byte_output::write_data(output_,data+begin,end-begin))return ok_=false;
            begin=end;
        }
        return true;
    }
    bool finish() {
        if(finished_)return good();
        finished_=true;
        if(!good())return false;
        if(prefix_&&!line_start_)ok_=byte_output::write_data(output_,"\n",1);
        return good();
    }
};
}
