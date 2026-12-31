// SPDX-License-Identifier: Apache-2.0
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

using std::ios;
static constexpr int block=16384;
static char byte(int index){return char((index*77+211)&255);}
static int value(int index){return static_cast<unsigned char>(byte(index));}
static int roundtrip(){
    const char* path="buffered";
    constexpr int extent=block*3+5;
    char buffer[2*block+1]{};
    {
        std::ofstream out(path,ios::binary);
        for(int i=0;i<extent;++i)out.put(byte(i));
        if(!out.good()||out.tellp()!=std::streampos(extent))return 11;
        out.close();if(out.fail())return 12;
    }
    {
        std::ifstream input(path,ios::binary);
        if(input.peek()!=value(0)||input.tellg()!=std::streampos(0))return 13;
        input.read(buffer,block-1);
        if(input.gcount()!=block-1||input.tellg()!=std::streampos(block-1))return 14;
        for(int i=0;i<block-1;++i)if(buffer[i]!=byte(i))return 15;
        if(input.get()!=value(block-1)||input.peek()!=value(block))return 16;
        input.unget();
        if(!input||input.tellg()!=std::streampos(block-1)||input.get()!=value(block-1))return 17;
        input.read(buffer,block+3);
        if(input.gcount()!=block+3||input.tellg()!=std::streampos(2*block+3))return 18;
        for(int i=0;i<block+3;++i)if(buffer[i]!=byte(i+block))return 19;
        input.seekg(-7,ios::cur);if(input.get()!=value(2*block-4))return 20;
        if(input.rdbuf()->pubsync()!=0||input.tellg()!=std::streampos(2*block-3))return 21;
        input.read(buffer,2*block);
        if(input.gcount()!=block+8||!input.eof()||!input.fail()||input.bad())return 22;
        for(int i=0;i<block+8;++i)if(buffer[i]!=byte(2*block-3+i))return 23;
        input.clear();input.seekg(-1,ios::end);
        if(input.peek()!=value(extent-1))return 24;
        auto next=std::move(input);
        if(input.is_open()||next.get()!=value(extent-1)||next.get()!=-1)return 25;
        input.open(path,ios::binary);
        if(input.get()!=value(0))return 26;
        input.seekg(0);if(input.peek()!=value(0))return 27;
        next=std::move(input);
        if(input.is_open()||next.peek()!=value(0))return 28;
        auto* stream=next.rdbuf();
        if(stream->sbumpc()!=value(0)||stream->sputbackc(byte(1))!=-1||stream->sgetc()!=value(1))return 29;
        if(stream->sputbackc(byte(0))!=value(0)||stream->sgetc()!=value(0))return 30;
    }
    {
        std::fstream f(path,ios::binary|ios::in|ios::out);
        if(f.get()!=value(0)||f.peek()!=value(1))return 31;
        f.put('x');if(!f.good()||f.tellp()!=std::streampos(2))return 32;
        if(f.get()!=value(2))return 33;
        f.put('y');if(f.get()!=value(4))return 34;
        f.seekp(block-1);f.write("ab",2);
        f.seekg(0);
        if(f.get()!=value(0)||f.get()!='x'||f.get()!=value(2)||f.get()!='y'||f.get()!=value(4))return 35;
        f.seekg(block-2);
        if(f.get()!=value(block-2)||f.get()!='a'||f.get()!='b'||f.get()!=value(block+1))return 36;
        f.seekg(block);if(f.peek()!='b')return 37;
        f.seekp(0);f.put('Z');
        f.seekg(block);if(f.peek()!='b')return 38;
        f.close();if(!f.good())return 39;
    }
    {
        std::filebuf reader,writer;
        if(!reader.open(path,ios::in)||!writer.open("other",ios::out))return 41;
        if(reader.sgetc()!='Z'||writer.sputc('c')!='c')return 42;
        reader.swap(writer);
        if(writer.sbumpc()!='Z'||writer.sbumpc()!='x'||reader.sputc('d')!='d')return 43;
        if(!writer.close()||!reader.close())return 44;
        reader.open("other",ios::in);
        if(reader.sbumpc()!='c'||reader.sbumpc()!='d'||reader.sbumpc()!=-1)return 45;
    }
    {
        for(int i=0;i<2*block+1;++i)buffer[i]=byte(i);
        std::ofstream out("bulk",ios::binary);
        out.put('a');out.write(buffer,2*block+1);out.write(buffer,block-2);out.write("eof",3);
        out.close();
        std::ifstream in("bulk",ios::binary);
        if(in.get()!='a')return 51;
        for(int i=0;i<2*block+1;++i)if(in.get()!=value(i))return 52;
        for(int i=0;i<block-2;++i)if(in.get()!=value(i))return 53;
        if(in.get()!='e'||in.get()!='o'||in.get()!='f'||in.get()!=-1||!in.eof()||in.bad())return 54;
    }
    {
        std::ofstream unbuffered;
        unbuffered.rdbuf()->pubsetbuf(nullptr,0);
        unbuffered.open("visible");unbuffered.put('P');
        std::ifstream seen("visible");
        if(seen.get()!='P')return 55;
    }
    {
        std::filebuf unbuffered;
        if(!unbuffered.open("visible",ios::out|ios::trunc))return 61;
        if(!unbuffered.pubsetbuf(nullptr,0)||unbuffered.sputn("ab",2)!=2)return 62;
        std::filebuf seen;
        if(!seen.open("visible",ios::in))return 63;
        seen.pubsetbuf(nullptr,0);
        if(seen.sgetc()!='a'||seen.in_avail()!=1||seen.sbumpc()!='a')return 64;
        if(seen.sputbackc('a')!='a'||seen.sputbackc('x')!=-1||seen.sbumpc()!='a')return 65;
        if(seen.sgetc()!='b'||seen.sputbackc('x')!=-1||seen.sbumpc()!='b')return 66;
    }
    {
        {
            std::ofstream output("pending",ios::binary);
            output<<"abc";
            auto next=std::move(output);
            if(output.is_open()||!next)return 67;
            next<<"xyz";
        }
        std::ifstream seen("pending",ios::binary);
        char text[6];
        seen.read(text,6);
        if(!seen||std::string(text,6)!="abcxyz")return 68;
    }
    {
        std::ofstream failed("/dev/full",ios::binary);if(!failed)return 56;
        failed.put('x');if(!failed.bad())return 57;
        failed.close();
        std::ifstream directory(".",ios::binary);
        if(directory.is_open()&&(directory.get()!=-1||!directory.bad()))return 58;
    }
    return 0;
}

static int transfer(int argc, char** argv) {
    constexpr int count = 250003;
    if (argc != 2) return 10;
    std::ifstream input("report.bin", std::ios::binary);
    if (!input) return 11;
    std::ostringstream bytes;
    bytes << input.rdbuf();
    if (!bytes || input.bad()) return 12;
    auto text = bytes.str();
    if (text.size() != count) return 13;
    std::ofstream out(argv[1], std::ios::binary);
    for (int i = 0; i < count; ++i) {
        char value = char((i * 31 + 127) & 255);
        if (text[i] != value) return 14;
        if (i & 1) out << value;
        else out.put(value);
    }
    out.close();
    return out ? 0 : 15;
}

static int handshake(){
    std::ifstream input("incoming",std::ios::binary);
    std::ofstream output("outgoing",std::ios::binary);
    if(!input||!output)return 1;
    // The peer withholds the second byte until it receives the first reply.
    if(input.get()!='a')return 2;
    output.put('b');
    if(input.get()!='c')return 3;
    output.put('d');
    return output?0:4;
}

static int short_write(){
    std::ofstream output("limited",std::ios::binary);
    if(!output)return 1;
    for(int i=0;i<1200;++i)output.put(char(i));
    output.flush();
    if(!output.bad())return 2;
    output.clear();
    output.close();
    return output.fail()&&!output.is_open()?0:3;
}

static int read_error(int argc,char** argv){
    if(argc!=3)return 1;
    std::ifstream input("partial",std::ios::binary);
    if(!input)return 2;
    char received[16384];
    if(argv[1][0]=='g'){
        if(input.get()!='a'||input.get()!='b'||input.get()!='c'||input.get()!=-1)return 3;
    }else{
        input.read(received,argv[1][0]=='d'?16384:8);
        if(input.gcount()!=3||received[0]!='a'||received[1]!='b'||received[2]!='c')return 4;
    }
    bool fault=argv[2][0]=='e';
    if(input.bad()!=fault||input.eof()==fault||!input.fail())return 5;
    input.clear();
    input.seekg(0);
    if(input.get()!='a'||!input.good())return 6;
    return 0;
}

static int position_error(int argc,char** argv){
    if(argc!=2)return 1;
    const char operation=argv[1][0];
    // An injected EIO affects precisely the next system call on this file.
    // 'w' and 'f' must retain the dirty bytes until the retry succeeds.
    // 'c' must close the descriptor even when it cannot commit them.
    std::fstream stream("interrupted",std::ios::in|std::ios::out|std::ios::binary);
    if(!stream)return 2;
    if(operation=='w'||operation=='f'||operation=='c'){
        stream.write("PREFIX",6);
        if(!stream.good())return 3;
        if(operation=='f')stream.flush();
        if(operation=='w')stream.seekp(1);
        if(operation=='c')stream.close();
        if(!stream.fail())return 4;
        if(operation=='c')return stream.is_open()?5:0;
        if(operation=='f'&&!stream.bad())return 6;
        stream.clear();
        stream.put('!');
        stream.flush();
        if(!stream||stream.tellp()!=std::streampos(7))return 7;
        stream.close();
        return stream.fail()?8:0;
    }
    if(stream.get()!='a'||stream.peek()!='b')return 9;
    if(operation=='m')stream.put('Q');
    if(operation=='s')stream.seekg(4,std::ios::beg);
    if(operation=='r')stream.sync();
    if(!stream.fail())return 10;
    stream.clear();
    if(stream.get()!='b'||stream.tellg()!=std::streampos(2))return 11;
    stream.close();
    return stream.fail()?12:0;
}

int main(int argc,char** argv){
    if(argc==1)return roundtrip();
    const std::string job=argv[1];
    if(job=="transfer")return transfer(argc-1,argv+1);
    if(job=="fifo")return handshake();
    if(job=="short-write")return short_write();
    if(job=="read")return read_error(argc-1,argv+1);
    if(job=="position")return position_error(argc-1,argv+1);
    return 125;
}
