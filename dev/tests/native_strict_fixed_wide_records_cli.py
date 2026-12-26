#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual bounded U8 enum/U64 lexical record, physical widths and rejection."""
import argparse,json,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;fixture=dev/'tests/fixtures/native_fixed_wide_records/main.cpp'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'-O0'];seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90);seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start};save();(d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr);assert r.returncode==rc,(name,r.returncode,r.stderr);return r.stdout.decode(errors='replace')
def strict(name,src,rc=0):
    obj=d/(name+'.obj');proof=d/(name+'.safety.jsonl');dep=d/(name+'.dependencies.json');flags=['--dependency-facts='+str(dep)] if rc==0 else []
    run(name,[*base,*flags,'--strict','--safety-report='+str(proof),'-c',src,'-o',obj],rc);rows=[json.loads(x) for x in proof.read_text().splitlines()];seen[name]['report']=rows;save();return obj,next(x for x in rows if x['kind']=='summary'),rows,dep
obj,s,rows,dep=strict('fixed-records',fixture);q=json.loads(dep.read_text());assert q['accepted'] and q['complete'] and fixture.resolve() in {Path(x['path']).resolve(strict=True) for x in q['inputs']}
assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
expected={'wideRecordLayoutChecks':2,'wideRecordLifetimeChecks':2,'wideRecordEnumFields':1,'wideRecordU64Fields':5,'wideRecordEnumRegions':1,'wideRecordU64Regions':5,'wideRecordReads':12,'wideRecordWrites':6,'objectMemoryRegions':6,'objectFieldReads':12,'objectFieldWrites':12,'functions':1,'sourceFunctionsChecked':1,'machineFunctions':1,'abiFunctions':1,'enumComparisonChecks':2,'enumLowirComparisons':2,'wideComparisonChecks':10,'wideLowirComparisons':10,'integerRuleChecks':12,'integerRuleProved':12}
for k,v in expected.items():assert s[k]==v,(k,s)
physical=run('physical-elf',['readelf','-Ws',obj]);assert re.search(r'\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+main\s*$',physical,re.M),physical
asm=run('physical-widths',['objdump','-dr','-Mintel',obj]);assert 'QWORD PTR' in asm and 'BYTE PTR' in asm,asm
exe=d/'records.app';link=d/'link.json';run('internal-link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',exe]);proof=json.loads(link.read_text())['proof'];assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'];seen['internal-link']['proof']=proof;save();run('target',[exe],42)
pre='enum class Tag : unsigned char {first,second}; struct Pair {Tag kind;unsigned long index;}; struct Quad {unsigned long a,b,c,d;}; '
for name,source in [
 ('wrong-shape','struct Bad {unsigned long a,b;}; int main(){return 42;}'),
 ('uninitialized',pre+'int main(){Pair p;return 42;}'),
 ('partial',pre+'int main(){Pair p{Tag::first};return 42;}'),
 ('enum-out-of-domain',pre+'int main(){Pair p{static_cast<Tag>(99),1ul};return 42;}'),
 ('field-arithmetic',pre+'int main(){Pair p{Tag::first,1ul};if(p.index-1ul==0ul)return 42;return 1;}'),
 ('field-copy',pre+'int main(){Pair p{Tag::first,1ul};Pair q=p;return 42;}'),
 ('field-copy-rhs',pre+'int main(){Pair p{Tag::first,1ul};Quad q{1ul,2ul,3ul,4ul};p.index=q.a;return 42;}'),
 ('by-value',pre+'unsigned long fetch(Pair p){return p.index;} int main(){return 42;}')]:
    src=d/(name+'.cpp');src.write_text(source+'\n');refused,s,rows,_=strict(name,src,1);assert not s['accepted'] and not refused.exists() and any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows),(name,rows)
print('S40 actual fixed wide records:',len(seen),'observations PASS')
