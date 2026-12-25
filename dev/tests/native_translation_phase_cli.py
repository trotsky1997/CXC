# SPDX-License-Identifier: Apache-2.0
"""Actual compiler and PA1–4 tools: edition-sensitive phase 1/2 translation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ("compiler","pptoken","posttoken","ppexpr","preproc"):
        p.add_argument("--"+arg, required=True,type=Path)
    p.add_argument("--directory",type=Path); a=p.parse_args()
    with TemporaryDirectory() as tmp:
        d=a.directory.resolve() if a.directory else Path(tmp);d.mkdir(parents=True,exist_ok=True)
        def invoke(name,argv,stdin=None,good=True):
            r=subprocess.run(list(map(str,argv)),input=stdin,capture_output=True,timeout=60)
            (d/(name+".out")).write_bytes(r.stdout);(d/(name+".err")).write_bytes(r.stderr)
            assert (r.returncode==0)==good,(name,r.returncode,r.stdout,r.stderr)
            return r
        native=[a.compiler.resolve(),"--backend=native","--compile-device=cpu"]
        # PA1 default remains the historical C++11 course rules.
        tri=b"??=name\n"
        old=invoke("course-trigraph",[a.pptoken.resolve()],tri)
        new=invoke("modern-trigraph",[a.pptoken.resolve(),"-std=c++17"],tri)
        assert b"preprocessing-op-or-punc 1 #" in old.stdout and b"preprocessing-op-or-punc 1 ?" in new.stdout
        crlf=b"first\\\r\nsecond\n"
        default_crlf=invoke("course-physical-crlf",[a.pptoken.resolve()],crlf)
        explicit_crlf=invoke("explicit-cxx11-crlf",[a.pptoken.resolve(),"-std=c++11"],crlf)
        assert b"non-whitespace-character 1 \\" in default_crlf.stdout
        assert b"identifier 11 firstsecond" in explicit_crlf.stdout
        text=b"join\\ \t\r\ned\n"
        pp=invoke("modern-splice",[a.pptoken.resolve(),"-std=c++23"],text)
        assert b"identifier 6 joined" in pp.stdout,pp.stdout
        unspliced=invoke("old-spaced-splice",[a.pptoken.resolve(),"-std=c++20"],text)
        assert b"identifier 6 joined" not in unspliced.stdout
        post=invoke("posttoken-splice",[a.posttoken.resolve(),"-std=c++23"],text)
        assert b"identifier joined" in post.stdout
        expr=invoke("ppexpr-splice",[a.ppexpr.resolve(),"-std=c++23"],b"1\\ \r\n2\n")
        assert b"12" in expr.stdout,expr.stdout
        source=d/"phase.cpp"
        source.write_bytes(b"??=define TRI 7\nTRI\n")
        old=invoke("native-old",native+["-std=c++14","-E",source])
        new=invoke("native-modern",native+["-std=c++23","-E",source])
        explicit=invoke("native-explicit",native+["-std=c++23","-trigraphs","-E",source])
        assert b"7" in old.stdout and b"TRI" not in old.stdout
        assert b"TRI" in new.stdout and b"TRI" not in explicit.stdout
        source.write_bytes(b"#define X 1\\ \t\r\n2\nX\n")
        current=invoke("native-splice",native+["-std=c++23","-E",source])
        assert b"12" in current.stdout and b"backslash and newline" not in current.stderr
        out=d/"preproc.txt"
        invoke("preproc-splice",[a.preproc.resolve(),"-std=c++23","-o",out,source])
        assert b"12" in out.read_bytes()
        raw=b'R"(abc\\ \nxy)"\n'
        result=invoke("raw-unspliced",[a.pptoken.resolve(),"-std=c++23"],raw)
        assert b"abc\\ \nxy" in result.stdout
        good='int π = 1; // λ\n'.encode()
        assert b"\xcf\x80" in invoke("valid-utf8",[a.pptoken.resolve(),"-std=c++23"],good).stdout
        for name,contents in [
            ("stray",b"int x = 0; \x80\n"),
            ("block",b"/* malformed \x80 */\n"),
            ("line",b"// malformed \x80\n"),
            ("literal",b'const char* x="\x80";\n'),
            ("raw",b'const char* x=R"(\x80)";\n'),
            ("overlong",b"\xc0\xaf\n"),
        ]:
            path=d/(name+".cpp");path.write_bytes(contents)
            for kind,cmd,stdin in (
                ("pptoken",[a.pptoken.resolve(),"-std=c++23"],contents),
                ("native",native+["-std=c++23","-E",path],None),
            ):
                r=invoke(kind+"-"+name,cmd,stdin,False)
                assert b"UTF-8" in r.stderr,(kind,name,r.stderr)
        print("PA1–4 translation phases: tool modes, native trigraph/splices and raw preservation, invalid UTF-8 rejection PASS")
if __name__=="__main__":main()
