// SPDX-License-Identifier: Apache-2.0
#include <fstream>
#include <string>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
std::string content(const char* path){
    std::ifstream input(path,std::ios::binary);std::string result;
    for(auto c=input.get();c!=std::char_traits<char>::eof();c=input.get())result.push_back(char(c));
    return result;
}
int main(){
    const char* path="cx-fstream-modes-owned.tmp";
    {std::ofstream output(path);output<<"abc";}
    {std::fstream stream(path);expect(stream.is_open());stream.seekp(1);stream.put('X');}
    expect(content(path)=="aXc");
    {std::ofstream append(path,std::ios::app);append.seekp(0);append<<"d";}
    expect(content(path)=="aXcd");
    {std::ofstream ate(path,std::ios::in|std::ios::ate);expect(ate.tellp()==std::streampos(4));ate.seekp(0);ate.put('Q');}
    expect(content(path)=="QXcd");
    {std::fstream append_read(path,std::ios::in|std::ios::app);append_read.seekg(0);expect(append_read.get()=='Q');append_read.seekp(0);append_read.put('E');}
    expect(content(path)=="QXcdE");
    {std::ofstream truncate(path);truncate<<"new";}
    expect(content(path)=="new");
    std::filebuf invalid;
    expect(invalid.open(path,std::ios::app|std::ios::trunc)==nullptr&&!invalid.is_open());
    expect(invalid.open(path,std::ios::in|std::ios::trunc)==nullptr&&!invalid.is_open());
    expect(invalid.open(nullptr,std::ios::in)==nullptr&&!invalid.is_open());
    std::ofstream exclusive(path,std::ios::out|std::ios::noreplace);
    expect(exclusive.fail()&&!exclusive.is_open()&&content(path)=="new");
    std::ofstream fresh("cx-fstream-exclusive-new.tmp",std::ios::out|std::ios::noreplace);
    expect(fresh.is_open());fresh<<"exclusive";fresh.close();expect(!fresh.fail());
    std::ofstream second("cx-fstream-exclusive-new.tmp",std::ios::out|std::ios::noreplace);
    expect(second.fail()&&!second.is_open());
    std::ifstream absent("cx-fstream-missing-directory/no-file");expect(absent.fail()&&!absent.is_open());
    std::ofstream double_open("cx-fstream-double-owned.tmp");
    double_open.open("cx-fstream-missing-directory/no-file");expect(double_open.fail()&&double_open.is_open());
    double_open.clear();double_open<<"kept";double_open.close();expect(content("cx-fstream-double-owned.tmp")=="kept");
    double_open.close();expect(double_open.fail());
    double_open.open(path,std::ios::app);expect(double_open.good()&&double_open.is_open());double_open.close();
    return runtime_unit::finish();
}
