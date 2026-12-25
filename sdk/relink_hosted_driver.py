#!/usr/bin/env python3
"""Link the current driver and engine to matching, configured GNU SDK driver inputs."""
import argparse,json,os,subprocess
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--sdk",type=Path,required=True)
p.add_argument("--obj",type=Path,required=True)
p.add_argument("--cxx",default="g++")
p.add_argument("--jobs",default="2")
p.add_argument("--flags",default="-std=gnu++23 -Wall -O0 -fno-strict-aliasing")
args=p.parse_args()
src=Path(__file__).resolve().parents[1]
sdk=args.sdk.resolve();build=args.obj.resolve()
inputs=sdk/"lib/cxc-bootstrap"
snapshot=json.loads((src/"sdk/gcc.lock.json").read_text())["snapshot"]
observed=json.loads((sdk/"share/cxc/gcc-source.json").read_text())["snapshot"]
record=json.loads((inputs/"inputs.json").read_text())
if record["target"]!="linux" or observed!=snapshot:raise SystemExit("configured GNU inputs do not match current target or snapshot")
entry=[];objects=[];archives=[]
for name in record["link"]:
    if not isinstance(name,str) or Path(name).name!=name:raise SystemExit("invalid GNU link input")
    path=inputs/name
    if not path.is_file():raise SystemExit("missing configured GNU link input "+name)
    if name=="gnu_main.o":entry.append(str(path))
    elif name.endswith(".o"):objects.append(str(path))
    elif name.endswith(".a"):archives.append(str(path))
    else:raise SystemExit("unsupported configured GNU link input: "+name)
if len(entry)!=1 or not objects or not archives:raise SystemExit("incomplete GNU driver input set")
for obj in ["entry/cxc_gnu.o","entry/cxc_native.o"]:entry.insert(0,str(build/"dev"/obj))
cmd=["make","-C",str(src/"dev"),"-j"+args.jobs,"cxc-sdk","CXX="+args.cxx,"CPPGM_HOST_CXX="+args.cxx,
     "CC_FLAGS="+args.flags,"OBJ="+str(build),"CXC_GNU_ENTRY="+" ".join(entry),
     "CXC_GNU_OBJS="+" ".join(objects),"CXC_GNU_LIBS="+" ".join(archives),
     "CXC_HOSTED_OUTPUT="+str(sdk/"bin/cxc")]
raise SystemExit(subprocess.call(cmd))
