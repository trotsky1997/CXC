// SPDX-License-Identifier: Apache-2.0
#include "model.hpp"

int main(){
    std::string output;
    output.reserve(64);
    Counts counts;
    std::shared_ptr<Protocol> empty=nullptr;
    if(empty || empty.get() || empty.use_count()!=0)return 1;
    auto concrete=std::make_shared<Adapter>(output,counts,false);
    if(!concrete||concrete.use_count()!=1||counts.created!=1)return 2;
    auto* concrete_address=concrete.get();
    std::shared_ptr<Protocol> base=concrete;
    if(base.get()!=static_cast<Protocol*>(concrete_address) ||
       static_cast<void*>(base.get())==static_cast<void*>(concrete_address) ||
       base.use_count()!=2)return 3;
    base->write_character('A');
    const char bytes[3]={'B','\0','C'};
    base->write_characters(bytes,3);
    if(output.size()!=4||output[0]!='A'||output[1]!='B'||output[2]!='\0'||output[3]!='C')return 4;
    std::shared_ptr<Protocol> another(base);
    if(another.use_count()!=3 || another->stable_value()!=42)return 5;
    empty=another;
    if(empty.use_count()!=4)return 6;
    std::shared_ptr<Protocol> moved(cx::rt::move(base));
    if(base||base.use_count()!=0||moved.use_count()!=4)return 7;
    empty=cx::rt::move(another);
    if(another||empty.use_count()!=3)return 8;
    concrete.reset();
    if(concrete||moved.use_count()!=2||counts.destroyed)return 9;
    empty=nullptr;
    if(empty||moved.use_count()!=1||counts.destroyed)return 10;
    moved.reset();
    if(moved||counts.destroyed!=1)return 11;
    bool failed=false;
    try { (void)std::make_shared<Adapter>(output,counts,true); }
    catch(int reason){if(reason!=19)return 12;failed=true;}
    if(!failed||counts.attempted!=2||counts.created!=1||counts.destroyed!=1||output.size()!=4)return 13;
    auto next=std::make_shared<Adapter>(output,counts,false);
    std::shared_ptr<Protocol> last(cx::rt::move(next));
    if(next||last.use_count()!=1||last->stable_value()!=42)return 14;
    last.reset();
    if(counts.attempted!=3||counts.created!=2||counts.destroyed!=2)return 15;
    return 42;
}
