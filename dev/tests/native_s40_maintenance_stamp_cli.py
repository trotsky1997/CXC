#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real stamp recipes only; no compiler object build or Native claim."""
import argparse,json,os,shutil,subprocess,sys,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--directory',type=Path,required=True)
p.add_argument('--work',type=Path,required=True)
p.add_argument('--resume-helpers',type=Path)
a=p.parse_args()
d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
w=a.work.resolve();w.mkdir(parents=True,exist_ok=False)
root=Path(__file__).resolve().parents[1]
script=root/'replace_stamp.py'; actual=[]
def run(name,cmd,cwd,expected=0):
    t=time.monotonic_ns();r=subprocess.run(cmd,cwd=cwd,capture_output=True);elapsed=time.monotonic_ns()-t
    row={'name':name,'argv':list(map(str,cmd)),'cwd':str(cwd),'rc':r.returncode,'elapsedNs':elapsed};actual.append(row)
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    (d/'partial-observation.json').write_text(json.dumps(actual,indent=2)+'\n')
    assert (r.returncode==0)==(expected==0),(name,r.returncode,r.stderr)
    return r
if a.resume_helpers:
    prior=a.resume_helpers.resolve(strict=True)
    rows=json.loads((prior/'partial-observation.json').read_text())
    names=['publish-missing','publish-identical','publish-changed','missing-input','non-file-destination']
    assert [x['name'] for x in rows]==names
    assert [x['rc']==0 for x in rows]==[True,True,True,False,False]
    oldwork=Path(rows[0]['cwd']).resolve(strict=True)
    assert (oldwork/'stamp').read_bytes()==b'changed\n'
    assert (oldwork/'tmp').read_bytes()==b'safe\n' and (oldwork/'bad-dest').is_dir()
    for name in names:
        for ext in ('.stdout','.stderr'):
            shutil.copy2(prior/(name+ext),d/(name+ext))
    actual.extend(rows)
    (d/'retained-helper-observations.json').write_text(json.dumps(rows,indent=2)+'\n')
else:
    tmp=w/'tmp';dest=w/'stamp';tmp.write_bytes(b'config\0initial\n')
    run('publish-missing',[sys.executable,script,tmp,dest],w)
    assert dest.read_bytes()==b'config\0initial\n' and not tmp.exists()
    os.utime(dest,ns=(1_000_000_000,1_000_000_000));old=dest.stat()
    tmp.write_bytes(dest.read_bytes())
    run('publish-identical',[sys.executable,script,tmp,dest],w)
    assert not tmp.exists() and dest.stat().st_mtime_ns==old.st_mtime_ns and dest.stat().st_ino==old.st_ino
    tmp.write_bytes(b'changed\n')
    run('publish-changed',[sys.executable,script,tmp,dest],w)
    assert dest.read_bytes()==b'changed\n' and not tmp.exists() and dest.stat().st_mtime_ns!=old.st_mtime_ns
    before=dest.stat();run('missing-input',[sys.executable,script,tmp,dest],w,1)
    assert dest.read_bytes()==b'changed\n' and dest.stat().st_mtime_ns==before.st_mtime_ns
    bad=w/'bad-dest';bad.mkdir();tmp.write_bytes(b'safe\n')
    run('non-file-destination',[sys.executable,script,tmp,bad],w,1)
    assert bad.is_dir() and tmp.read_bytes()==b'safe\n'
# Copy exact dev Makefile/includes; only the three stamp targets run.
dev=w/'dev';shutil.copytree(root,dev,symlinks=True,ignore=shutil.ignore_patterns('__pycache__'))
obj=w/'obj';c=obj/'dev/.compile_config';host=obj/'generated/cppgm_builtin_host_config.h';tool=dev/'.toolchain'
flags='-std=gnu++23 -Wall -O0 -fno-strict-aliasing'
def make(name,cc):
    args=['make','-C',dev,'-j1','CXX=/usr/bin/g++','CPPGM_HOST_CXX=/usr/bin/g++','OBJ='+str(obj),'CC_FLAGS='+cc,str(c),str(host),'.toolchain']
    r=run(name,args,w)
    assert b'  CXX ' not in r.stdout and b'  LINK ' not in r.stdout
def identity(path):
    st=path.stat();return st.st_ino,st.st_mtime_ns,path.read_bytes()
make('three-real-stamps-first',flags)
orig={str(x):identity(x) for x in (c,host,tool)}
make('three-real-stamps-unchanged',flags)
assert all(identity(x)==orig[str(x)] for x in (c,host,tool))
make('one-real-stamp-changed',flags+' -g')
assert identity(c)!=orig[str(c)] and b' -g' in c.read_bytes()
assert identity(host)==orig[str(host)] and identity(tool)==orig[str(tool)]
assert not list(obj.rglob('*.o'))
o={'scope':'actual-maintenance-stamp-publication','actions':actual,'sameBytesPreservesInodeAndMtime':True,'changedOnlyCompileConfig':True,'retainedHelperActions':5 if a.resume_helpers else 0,'actualStampRecipes':9,'actualCompilerObjects':0,'actualLinks':0,'errorsSurfaced':2}
(d/'observation.json').write_text(json.dumps(o,indent=2)+'\n')
print(json.dumps(o))
