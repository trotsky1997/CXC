#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual installed Native runtime ABI is independent of object suffix."""
import argparse,json,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
src=Path(__file__).resolve().parent/'fixtures/native_selected_runtime_abi/main.cpp'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-nostdinc','-nostdinc++','-O0']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(name,v.returncode,v.stderr)
    return v.stdout.decode(errors='replace')
tls=('__cppgm_eh_top','__cppgm_eh_payload','__cppgm_eh_selector','_ZL6marker')
physical=[]
for name,suffix,flags in (
    ('ordinary','.o',[]),
    ('report','.obj',['--diagnostic-facts='+str(d/'report.diagnostic.json')]),
    ('lto','.o',['-flto=full'])):
    obj=d/(name+suffix);app=d/(name+'.app');proof=d/(name+'.link.json')
    run(name+'-compile',[*base,*flags,'-c',src,'-o',obj],0)
    elf=run(name+'-elf',['readelf','-WSrs',obj],0)
    observed={}
    for symbol in tls:
        sym=[l.split() for l in elf.splitlines() if l.strip().endswith(symbol)]
        sym=[t for t in sym if len(t)==8 and t[0].endswith(':')]
        assert len(sym)==1 and sym[0][3]=='TLS', (symbol,sym,elf)
        if symbol=='_ZL6marker':assert sym[0][2]=='4' and sym[0][4]=='LOCAL' and sym[0][6]!='UND',sym
        else:assert sym[0][2]=='0' and sym[0][4]=='GLOBAL' and sym[0][6]=='UND',sym
        rel=[l for l in elf.splitlines() if re.search(r'R_X86_64_\w+',l) and re.search(r'\b'+re.escape(symbol)+r'\s+[+]\s+0\s*$',l)]
        assert rel and all('R_X86_64_TPOFF32' in l for l in rel),(symbol,rel,elf)
        observed[symbol]={'symbol':sym[0],'relocations':rel}
    assert '.tdata' in elf and '__cppgm_eh_catch' in elf and '__cppgm_eh_dispatch' in elf,elf
    assert '__gxx_personality_v0' not in elf and '.gcc_except_table' not in elf,elf
    seen[name+'-elf']['tls']=observed;seen[name+'-elf']['objectBytes']=obj.stat().st_size;save()
    physical.append({k:len(v['relocations']) for k,v in observed.items()})
    run(name+'-link',[*base,'--linker=cxclinker','--link-facts',proof,obj,'-o',app],0)
    facts=json.loads(proof.read_text())['proof']
    assert facts['accepted'] and facts['validatedInputs'] and facts['validatedImage'],facts
    assert Path(facts['sdkRoot']).resolve(strict=True)==root and facts['executableBytes']==app.stat().st_size,facts
    seen[name+'-link']['proof']=facts;save()
    run(name+'-target',[app],42)
# Same actual selected source and target; differing output suffix or report
# transaction must not select a different EH ABI.
assert physical[0]==physical[1],physical
foreign=d/'foreign.obj'
bad=[str(x) if x!='--target=linux' else '--target=wasm32-wasip1' for x in base]
run('foreign-selected-target',[*bad,'-c',src,'-o',foreign],1)
assert not foreign.exists()
assert 'Native SDK component selection requires explicit installed Linux --sysroot' in (d/'foreign-selected-target.stderr').read_text(),seen['foreign-selected-target']
print('Actual selected Linux runtime .o/.obj physical Course EH/TLS and internal targets, foreign selected target refused.')
