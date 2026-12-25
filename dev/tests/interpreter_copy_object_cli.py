# SPDX-License-Identifier: Apache-2.0
"""Check real source-first LowIR copyobj and the SDK packet application."""
import argparse
import json
import shutil
import subprocess
import tempfile
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[2]

POSITIVE = """global @source : u8 = 40
function @main() -> i32 {
  slot $destination : u8
  block ^entry:
    %dst = addr $destination
    copyobj 1x1 @source, %dst
    %before = load u8 $destination
    store u8 2, $destination
    %original = load u8 @source
    %changed = load u8 $destination
    %a = convert zext i32 u8 %before
    %b = convert zext i32 u8 %original
    %c = convert zext i32 u8 %changed
    %sum = binary add i32 %a, %b
    %result = binary add i32 %sum, %c
    return i32 %result
}
"""
NEGATIVE = """global @destination : u8 = 42
function @main() -> i32 {
  slot $source : u8
  block ^entry:
    %src = addr $source
    copyobj 1x1 %src, @destination
    return i32 1
}
"""


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--interpreter",required=True,type=Path)
    p.add_argument("--repository",type=Path,default=REPOSITORY)
    args=p.parse_args()
    repo=args.repository.resolve()
    with tempfile.TemporaryDirectory(prefix="cxc-copyobj-") as tmp:
        root=Path(tmp)
        compiler=root/"cxc"
        interpreter=root/"cxc-interpreter"
        shutil.copy2(args.compiler.resolve(),compiler)
        shutil.copy2(args.interpreter.resolve(),interpreter)

        def record(command, success):
            result=subprocess.run([str(x) for x in command],cwd=root,capture_output=True,text=True,timeout=40)
            assert (result.returncode==0) is success,result.stderr or result.stdout
            doc=json.loads(result.stdout)
            assert doc["format"]=="cxc.interpret.v1" and doc["ok"] is success,doc
            return doc

        good=root/"source-first.lowir"; good.write_text(POSITIVE)
        bad=root/"uninitialized-source.lowir"; bad.write_text(NEGATIVE)
        accepted=record([interpreter,"--json",good],True)
        assert accepted["type"]=="i32" and accepted["value"]==82,accepted
        rejected=record([interpreter,"--json",bad],False)
        assert rejected["error"]["code"]=="uninitialized",rejected

        example=repo/"sdk/examples/interpreter-packet"
        request=[compiler,"interpret","--json","-I",repo/"sdk/runtime/include",
                 "-I",example,example/"main.c",example/"packet.c"]
        packet=record(request,True)
        assert packet["type"]=="i32" and packet["value"]==42,packet
        assert packet["stdout"]=="packet sum = 42\n",packet
        denied=record([*request,"--entry","read_packet"],False)
        assert denied["error"]["code"]=="unsupported",denied
        assert not (root/"a.out").exists()
    print("PASS LowIR source-first copyobj and original SDK packet application")


if __name__=="__main__":
    main()
