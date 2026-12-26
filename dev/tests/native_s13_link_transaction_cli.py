#!/usr/bin/env python3
"""Native ELF proof and a two-output publication transaction; never run rejects."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile

parser=argparse.ArgumentParser()
parser.add_argument("--compiler",required=True,type=Path)
args=parser.parse_args()
cxc=str(args.compiler.resolve())
flags=[cxc,"--backend=native","--compile-device=cpu"]
with tempfile.TemporaryDirectory(prefix="cxc-s13-transaction-") as directory:
    root=Path(directory)
    def run(command,expected=0):
        p=subprocess.run(command,cwd=root,capture_output=True,text=True,timeout=60)
        assert p.returncode==expected,(command,p.returncode,p.stdout,p.stderr)
        return p
    def compile(name,source):
        (root/(name+".cpp")).write_text(source)
        run(flags+["-nostdinc","-nostdinc++","-c",name+".cpp","-o",name+".o"])
    compile("main","int answer(); int main(){return answer();}\n")
    compile("answer","int answer(){return 42;}\n")
    compile("duplicate","int answer(){return 17;}\n")
    compile("badentry",'extern "C" { int _start=1; }\n')
    output=root/"app"; receipt=root/"link.json"
    link=flags+["--linker=cxclinker"]
    good=link+["main.o","answer.o","--link-facts",str(receipt),"-o",str(output)]
    run(good)
    data=output.read_bytes();facts=receipt.read_bytes()
    proof=json.loads(facts)["proof"]
    assert proof["scope"]=="native-link-scope-v1" and proof["accepted"]
    assert proof["validatedInputs"] and proof["validatedImage"] and proof["linker"]=="cxclinker"
    assert proof["executableBytes"]==len(data) and proof["entryAddress"]==struct.unpack_from("<Q",data,24)[0]
    assert proof["objects"]>=2 and proof["relocations"]>0 and proof["inputRelocationsChecked"]>=proof["relocations"]
    run([str(output)],42)
    def preserved(p):
        assert output.read_bytes()==data and receipt.read_bytes()==facts,p
        assert not list(root.glob(".cxc-link-*")),p
    p=run(link+["main.o","--link-facts",str(receipt),"-o",str(output)],1)
    assert "undefined" in p.stderr and "answer" in p.stderr,p.stderr
    preserved(p)
    p=run(link+["main.o","answer.o","duplicate.o","--link-facts",str(receipt),"-o",str(output)],1)
    assert "duplicate symbol" in p.stderr and "answer" in p.stderr,p.stderr
    preserved(p)
    p=run(link+["-nostdlib","badentry.o","--link-facts",str(receipt),"-o",str(output)],1)
    assert "process entry is not a text definition" in p.stderr,p.stderr
    preserved(p)
    (root/"as-directory").mkdir()
    p=run(link+["main.o","answer.o","--link-facts","as-directory","-o",str(output)],1)
    assert "not a regular file" in p.stderr,p.stderr
    preserved(p)
    p=run(link+["main.o","answer.o","--link-facts","answer.o","-o",str(output)],1)
    assert "same as" in p.stderr,p.stderr
    preserved(p)
    fresh=root/"fresh"
    run(link+["main.o","--link-facts","fresh.json","-o",str(fresh)],1)
    assert not fresh.exists() and not (root/"fresh.json").exists()
    run(good);run([str(output)],42)
    print("S13_NATIVE_LINK_TRANSACTION_PASS",proof)
