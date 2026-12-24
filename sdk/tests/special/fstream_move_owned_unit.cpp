// SPDX-License-Identifier: Apache-2.0
#include <fstream>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
static_assert(!std::is_copy_constructible_v<std::filebuf>);
static_assert(!std::is_copy_constructible_v<std::ifstream>);
static_assert(!std::is_copy_constructible_v<std::ofstream>);
int main(){
    {
        std::ofstream original("cx-fstream-move-a.tmp");original<<"ab";
        auto moved=std::move(original);expect(!original.is_open()&&moved.is_open());
        moved<<"c";
        std::ofstream assigned("cx-fstream-move-old.tmp");assigned<<"old";
        assigned=std::move(moved);expect(!moved.is_open()&&assigned.is_open());assigned<<"d";assigned.close();
    }
    {
        std::ifstream old("cx-fstream-move-old.tmp");std::string value;old>>value;expect(value=="old");
        std::ifstream original("cx-fstream-move-a.tmp");expect(original.peek()=='a');
        auto moved=std::move(original);expect(!original.is_open()&&moved.tellg()==std::streampos(0));
        char text[5]{};moved.read(text,4);expect(moved.gcount()==4&&std::string(text,4)=="abcd");
        moved.clear();moved.seekg(0);moved.read(text,1);
        auto assigned=std::move(moved);expect(!moved.is_open()&&assigned.gcount()==1&&assigned.tellg()==std::streampos(1));
    }
    {
        std::filebuf original;expect(original.open("cx-fstream-buffer-a.tmp",std::ios::out)!=nullptr);
        original.sputn("a",1);std::filebuf moved(std::move(original));expect(!original.is_open()&&moved.is_open());
        std::filebuf other;other.open("cx-fstream-buffer-b.tmp",std::ios::out);other.sputn("b",1);
        moved.swap(other);moved.sputc('2');other.sputc('1');
        expect(moved.close()!=nullptr&&other.close()!=nullptr);
        std::ifstream a("cx-fstream-buffer-a.tmp"),b("cx-fstream-buffer-b.tmp");std::string va,vb;a>>va;b>>vb;
        expect(va=="a1"&&vb=="b2");
    }
    std::ifstream directory(".");
    if(directory.is_open()){directory.get();expect(directory.bad());}
    else expect(directory.fail());
    std::filebuf closed;std::istream missing(&closed);missing.get();expect(missing.bad());
    return runtime_unit::finish();
}
