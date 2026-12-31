#include "gpu_compile/native_lexical_hints.hpp"

using namespace cxc::gpu_compile;

static bool match(const std::vector<PhysicalLexRun>& rows,std::size_t i,
                  std::uint32_t begin,std::uint32_t end) {
    return i<rows.size() && rows[i].first==begin && rows[i].second==end;
}
static bool no_comment_hint(const char* bytes,std::size_t n) {
    const std::string source(bytes,n);
    const auto classes=classify(source,Device::cpu);
    const auto hints=native_lexical_hints(source,classes.value,Device::cpu,true);
    return classes && classes.used==Device::cpu && hints && hints.used==Device::cpu &&
           hints.value.comments.empty();
}
int main() {
    {
        // Real CPU classifier supplies the actual hint input. These are
        // physical hints only, not the lexer token sequence.
        std::string source("alpha 12\t\"!\" /* */\n//.\n");
        const auto classes=classify(source,Device::cpu);
        if (!classes || classes.used!=Device::cpu || classes.value.size()!=source.size() || source.size()!=23) return 1;
        const auto hints=native_lexical_hints(source,classes.value,Device::cpu,true);
        if (!hints || hints.used!=Device::cpu) return 2;
        const auto& h=hints.value;
        if (h.identifiers.size()!=1 || !match(h.identifiers,0,0,5)) return 3;
        if (h.decimal_digits.size()!=1 || !match(h.decimal_digits,0,6,8)) return 4;
        if (h.simple_quoted.size()!=1 || !match(h.simple_quoted,0,9,12)) return 5;
        if (h.horizontal_whitespace.size()!=4 || !match(h.horizontal_whitespace,0,5,6) ||
            !match(h.horizontal_whitespace,1,8,9) || !match(h.horizontal_whitespace,2,12,13) ||
            !match(h.horizontal_whitespace,3,15,16)) return 6;
        if (h.comments.size()!=2 || !match(h.comments,0,13,18) || !match(h.comments,1,19,22)) return 7;
        const auto block_only=native_lexical_hints(source,classes.value,Device::cpu,false);
        if (!block_only || block_only.value.comments.size()!=1 || !match(block_only.value.comments,0,13,18)) return 8;
        source.clear();
        if (!match(h.identifiers,0,0,5) || !match(h.comments,1,19,22) ||
            !match(h.decimal_digits,0,6,8) || !match(h.simple_quoted,0,9,12)) return 9;
    }
    {
        const std::string source("ab\\\ncd");
        const auto classes=classify(source,Device::cpu);
        const auto hints=native_lexical_hints(source,classes.value,Device::cpu,true);
        if (!classes || !hints || !hints.value.identifiers.empty()) return 10;
        const std::string raw("\"!\" R\"(x)\" /* */");
        const auto rawclasses=classify(raw,Device::cpu);
        const auto rawhints=native_lexical_hints(raw,rawclasses.value,Device::cpu,true);
        if (!rawclasses || !rawhints || rawhints.value.comments.size()!=0 ||
            rawhints.value.simple_quoted.size()!=1 || !match(rawhints.value.simple_quoted,0,0,3)) return 11;
        const char high[]={'/','/',char(0x80),'\n'};
        const char splice[]={'/','/','x','\\','\n','x','\n'};
        if (!no_comment_hint("//?\n",4) || !no_comment_hint(high,sizeof(high)) ||
            !no_comment_hint(splice,sizeof(splice))) return 12;
        const std::string eof("//.");
        const auto eofclasses=classify(eof,Device::cpu);
        const auto eofhints=native_lexical_hints(eof,eofclasses.value,Device::cpu,true);
        if (!eofclasses || !eofhints || eofhints.value.comments.size()!=1 ||
            !match(eofhints.value.comments,0,0,3)) return 13;
    }
    {
        const std::string empty;
        const auto classes=classify(empty,Device::cpu);
        const auto hints=native_lexical_hints(empty,classes.value,Device::cpu,true);
        if (!classes || !hints || !hints.value.identifiers.empty() || !hints.value.comments.empty() ||
            !hints.value.horizontal_whitespace.empty() || !hints.value.decimal_digits.empty() ||
            !hints.value.simple_quoted.empty()) return 14;
        const auto mismatch=native_lexical_hints(std::string("x"),classes.value,Device::cpu,true);
        if (mismatch || mismatch.error!="invalid physical lexical hint image") return 15;
    }
    {
        const char block[]={'a','b',' ','1','\t','"','!','"',' ','/','*',' ','*','/','\n'};
        std::string source(64*sizeof(block),' ');
        for (std::size_t i=0;i<64;++i)
            for (std::size_t j=0;j<sizeof(block);++j) source[i*sizeof(block)+j]=block[j];
        const auto classes=classify(source,Device::cpu);
        const auto hints=native_lexical_hints(source,classes.value,Device::cpu,true);
        if (!classes || !hints || hints.used!=Device::cpu) return 16;
        const auto& h=hints.value;
        if (h.identifiers.size()!=64 || h.decimal_digits.size()!=64 || h.simple_quoted.size()!=64 ||
            h.comments.size()!=64 || h.horizontal_whitespace.size()!=256) return 17;
        for (std::uint32_t i=0;i<64;++i) {
            const std::uint32_t base=15*i;
            if (!match(h.identifiers,i,base,base+2) || !match(h.decimal_digits,i,base+3,base+4) ||
                !match(h.simple_quoted,i,base+5,base+8) || !match(h.comments,i,base+9,base+14)) return 18;
            if (!match(h.horizontal_whitespace,4*i,base+2,base+3) ||
                !match(h.horizontal_whitespace,4*i+1,base+4,base+5) ||
                !match(h.horizontal_whitespace,4*i+2,base+8,base+9) ||
                !match(h.horizontal_whitespace,4*i+3,base+11,base+12)) return 19;
        }
    }
    return 42;
}
