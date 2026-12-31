// SPDX-License-Identifier: Apache-2.0
#include <vector>
#include <string>
#include <stdexcept>
#include <cstddef>

static bool exact_message(const std::exception& e) {
    return std::string(e.what())=="selected vector index exceeds size";
}

int main(int argc,char** argv) {
    std::vector<std::size_t> empty;
    if(argc==2) {
        if(argv[1][0]=='i')return static_cast<int>(empty[0]);
        if(argv[1][0]=='f')return static_cast<int>(empty.front());
        if(argv[1][0]=='b')return static_cast<int>(empty.back());
        return 90;
    }
    std::vector<std::size_t> values{11,22,33};
    const auto& view=values;
    auto* const data=values.data();
    const auto capacity=values.capacity();
    if(&values.at(0)!=data || &view.at(2)!=data+2)return 1;
    values.at(1)=42;
    if(view.at(1)!=42 || values.front()!=11 || values.back()!=33)return 2;
    try { (void)values.at(values.size());return 3; }
    catch(const std::out_of_range& e) {if(!exact_message(e))return 4;}
    catch(...) {return 5;}
    try { (void)view.at(static_cast<std::size_t>(-1));return 6; }
    catch(const std::logic_error& e) {if(!exact_message(e))return 7;}
    catch(...) {return 8;}
    if(values.data()!=data || view.size()!=3 || view.capacity()!=capacity ||
       view.at(0)!=11 || view.at(1)!=42 || view.at(2)!=33)return 9;
    const auto& const_empty=empty;
    try { (void)empty.at(0);return 10; }
    catch(const std::out_of_range& e) {if(!exact_message(e))return 11;}
    catch(...) {return 12;}
    try { (void)const_empty.at(0);return 13; }
    catch(const std::out_of_range& e) {if(!exact_message(e))return 14;}
    catch(...) {return 15;}
    if(empty.size()!=0 || empty.capacity()!=0 || empty.data()!=nullptr)return 16;
    std::vector<std::string> strings{"first","second"};
    const auto& texts=strings;
    auto* const string_data=strings.data();
    const auto string_cap=strings.capacity();
    strings.at(1)="edited";
    if(&texts.at(1)!=string_data+1 || texts.at(0)!="first" || texts.at(1)!="edited")return 17;
    try { (void)texts.at(2);return 18; }
    catch(const std::out_of_range& e) {if(!exact_message(e))return 19;}
    catch(...) {return 20;}
    if(strings.data()!=string_data || texts.size()!=2 || texts.capacity()!=string_cap ||
       texts.at(0)!="first" || texts.at(1)!="edited")return 21;
    return 42;
}
