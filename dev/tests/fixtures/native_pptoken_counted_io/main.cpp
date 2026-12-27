#include "preprocess/tokens/DebugPPTokenStream.h"
#include "support/pptoken_io.h"

int main(int argc,char** argv) {
    if(argc!=2)return 1;
    const char mode=argv[1][0];
    if(mode=='b')return cxc::pptoken_io::unsupported_batch(stdin)?42:2;
    if(mode=='e')return cxc::pptoken_io::unsupported_batch(stdin)?3:42;
    if(mode=='s') {
        const char raw[]={'X','\0',static_cast<char>(0xff)};
        if(!cxc::pptoken_io::diagnostic("ERROR: <stdin>:",std::string(raw,3)))return 4;
        if(!cxc::pptoken_io::diagnostic("internal compiler error: ","message"))return 5;
        return 42;
    }
    DebugPPTokenStream out;
    const char raw[]={'A','\0',static_cast<char>(0xff)};
    const std::string text(raw,3);
    out.emit_whitespace_sequence();
    out.emit_new_line();
    out.emit_header_name(text);
    out.emit_identifier(text);
    out.emit_pp_number(std::string("1234567890123"));
    out.emit_character_literal(text);
    out.emit_user_defined_character_literal(text);
    out.emit_string_literal(text);
    out.emit_user_defined_string_literal(text);
    out.emit_preprocessing_op_or_punc(text);
    out.emit_non_whitespace_char(std::string());
    out.emit_eof();
    const bool ok=out.finish();
    return mode=='f' ? (ok?6:42) : (ok?42:7);
}
