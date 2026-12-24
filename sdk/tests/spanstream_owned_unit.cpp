// SPDX-License-Identifier: Apache-2.0
#include <spanstream>
#include <span>
#include <cassert>
#include <utility>

int main() {
    {
        char storage[4]={'?','?','?','!'};
        std::ospanstream out(std::span<char>(storage,3));
        assert(out.span().empty());
        out.write("abc",3);
        assert(out.good());
        assert(out.tellp()==std::streampos(3));
        assert(out.span().data()==storage && out.span().size()==3);
        out.put('x');
        assert(out.fail());
        assert(storage[0]=='a' && storage[1]=='b' && storage[2]=='c' && storage[3]=='!');
        out.clear();
        out.seekp(1,std::ios_base::beg);
        assert(out.good());
        out.put('Z');
        assert(storage[1]=='Z' && out.tellp()==std::streampos(2));
        out.seekp(4,std::ios_base::beg);
        assert(out.fail());
        out.clear();
        assert(out.tellp()==std::streampos(2));
        out.seekp(-1,std::ios_base::end);
        assert(out.good() && out.tellp()==std::streampos(2));
        char replacement[2]={'-','-'};
        out.span(std::span<char>(replacement));
        assert(out.span().empty() && out.tellp()==std::streampos(0));
        out.write("123",3);
        assert(out.fail());
        assert(replacement[0]=='1' && replacement[1]=='2');
        assert(out.span().size()==2);
    }
    {
        const char source[]={'a','b','c'};
        std::ispanstream in(std::span<const char>(source,3));
        static_assert(std::is_same_v<decltype(in.span()),std::span<const char>>);
        assert(in.span().data()==source && in.span().size()==3);
        assert(in.peek()=='a');
        assert(in.get()=='a');
        assert(in.tellg()==std::streampos(1));
        in.seekg(-1,std::ios_base::end);
        assert(in.good() && in.get()=='c');
        assert(in.get()==std::char_traits<char>::eof());
        assert(in.eof() && in.fail());
        in.clear();
        in.seekg(-4,std::ios_base::beg);
        assert(in.fail());
        in.clear();
        assert(in.tellg()==std::streampos(3));
        const char replacement[]={'x','y'};
        in.span(std::span<const char>(replacement,2));
        assert(in.tellg()==std::streampos(0));
        char result[3]={'-','-','!'};
        in.read(result,3);
        assert(in.fail() && in.eof() && in.gcount()==2);
        assert(result[0]=='x' && result[1]=='y' && result[2]=='!');
    }
    {
        char storage[5]={'a','b','c','d','e'};
        std::spanstream io(std::span<char>(storage),std::ios_base::in|std::ios_base::out|std::ios_base::ate);
        assert(io.tellg()==std::streampos(0));
        assert(io.tellp()==std::streampos(5));
        assert(io.get()=='a');
        io.seekp(1,std::ios_base::beg);
        io.write("XY",2);
        assert(io.good() && io.tellp()==std::streampos(3));
        io.seekg(1,std::ios_base::beg);
        char result[3]={};
        io.read(result,3);
        assert(io.good() && result[0]=='X' && result[1]=='Y' && result[2]=='d');
        assert(storage[4]=='e');
    }
    {
        char storage[3]={'a','b','c'};
        std::spanbuf input(std::span<char>(storage),std::ios_base::in);
        assert(input.sputc('z')==std::char_traits<char>::eof());
        assert(input.sbumpc()=='a');
        assert(input.sungetc()=='a');
        assert(input.pubseekoff(0,std::ios_base::cur,std::ios_base::out)==std::streampos(std::streamoff(-1)));
        std::spanbuf output(std::span<char>(storage),std::ios_base::out);
        assert(output.sgetc()==std::char_traits<char>::eof());
        assert(output.sputn(storage,3)==3);
        assert(output.sputn("!",1)==0);
    }
    {
        std::ospanstream empty(std::span<char>{});
        assert(empty.span().empty());
        empty.put('x');
        assert(empty.fail());
        std::ispanstream input(std::span<const char>{});
        assert(input.get()==std::char_traits<char>::eof());
        assert(input.fail());
        std::ispanstream default_input;
        std::ospanstream default_output;
        assert(default_input.span().empty() && default_output.span().empty());
    }
    {
        char first[3]={'-','-','-'},second[2]={'-','-'};
        std::ospanstream a{std::span<char>(first)};
        std::ospanstream b{std::span<char>(second)};
        a.put('a');
        b.put('b');
        a.swap(b);
        a.put('B');
        b.put('A');
        assert(second[0]=='b' && second[1]=='B');
        assert(first[0]=='a' && first[1]=='A');
        std::ospanstream moved(std::move(b));
        moved.put('!');
        assert(moved.good() && first[2]=='!');
    }
    {
        const char readonly[]={'x','y'};
        std::ispanstream input(std::span<const char>(readonly,2),std::ios_base::out);
        assert(input.rdbuf()->sputc('!')==std::char_traits<char>::eof());
        assert(input.get()=='x' && readonly[0]=='x');
        wchar_t storage[8]{};
        std::wspanstream wide{std::span<wchar_t>(storage)};
        wide.write(L"wide",4);
        wide.seekg(0);
        wchar_t text[4]{};
        wide.read(text,4);
        assert(wide.good() && text[0]==L'w' && text[3]==L'e');
    }
}
