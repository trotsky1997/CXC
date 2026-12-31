#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real Native Strict lexical source-language selector, not general enum support."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=True)
dev=Path(__file__).resolve().parent.parent
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'-O0']
seen={}
def run(name,args,rc=0):
    start=time.monotonic_ns();r=subprocess.run(list(map(str,args)),cwd=d,capture_output=True,timeout=30)
    seen[name]={'argv':list(map(str,args)),'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start}
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr)
def compile(name,src,rc=0):
    obj=d/(name+'.obj');proof=d/(name+'.safety.jsonl')
    run(name,[*base,'-I',dev/'src','--strict','--safety-report='+str(proof),'-c',src,'-o',obj],rc)
    rows=[json.loads(x) for x in proof.read_text().splitlines()];seen[name]['report']=rows
    return obj,next(x for x in rows if x['kind']=='summary'),rows
try:
    obj,s,rows=compile('production-source-language',dev/'tests/fixtures/native_source_language_enum/main.cpp')
    assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
    for k,n in {'enumDeclarationChecks':2,'enumEnumeratorChecks':8,'enumParameterChecks':1,'enumAbiParameterChecks':1,'enumArgumentChecks':2,'enumComparisonChecks':1,'enumLowirComparisons':1}.items():assert s[k]==n,(k,s)
    exe=d/'production-source-language';facts=d/'link.json'
    run('link',[*base,'--linker=cxclinker','--link-facts',facts,obj,'-o',exe]);proof=json.loads(facts.read_text())['proof'];seen['link']['proof']=proof
    assert proof['accepted'] and proof['validatedImage'];run('target',[exe],42)
    for name,source,message in [
        ('unscoped','enum Plain : unsigned char { A }; int main(){return 42;}','enumeration outside checked'),
        ('wide','enum class Wide : int { A }; int main(){return 42;}','enumeration outside checked'),
        ('opaque','enum class Forward : unsigned char; int main(){return 42;}','enumeration outside checked'),
        ('explicit-value','enum class Arbitrary : unsigned char { A=42 }; int main(){return 42;}','enumeration outside checked'),
        ('cast','#include "support/source_language_is_c.h"\nint main(){return cxc::support::source_is_c(static_cast<SourceLanguage>(42))?42:1;}','enum argument requires'),
        ('local','#include "support/source_language_is_c.h"\nint main(){SourceLanguage local=SourceLanguage::C;return cxc::support::source_is_c(local)?42:1;}','enum argument requires'),
        ('ordering','#include "lex/source_language.h"\nbool f(SourceLanguage language){return language<SourceLanguage::C;}\nint main(){return f(SourceLanguage::Cxx)?42:1;}','enum comparison requires')]:
        src=d/(name+'.cpp');src.write_text(source+'\n')
        rejected,s,rows=compile(name,src,1);assert not s['accepted'] and not rejected.exists()
        assert any(r.get('code')=='CXN0001' and r.get('unsupported') and message in r.get('message','') for r in rows),(name,rows)
finally:
    (d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
print('Native actual source-language enum Strict compile/link/run and seven scope refusals PASS')
