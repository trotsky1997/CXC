#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected arithmetic predicates; no vendor rewrite or generic trait waiver."""
import argparse,json,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--compiler',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
    p.add_argument('--installed',action='store_true')
    a=p.parse_args();driver=a.compiler.resolve(strict=True);root=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];fixture=Path(__file__).resolve().parent/'fixtures/native_selected_arithmetic'
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    installed=root/'sysroot/usr/lib/cxc/freestanding-headers/include'
    source_header=repo/'sdk/native-minimal/freestanding-headers/include/type_traits'
    base=[driver,'--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
          '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-O0',
          '-nostdinc','-nostdinc++']
    core=installed/'cx/type_traits_core.hpp'
    assert core.is_file()
    if a.installed:
        header=installed/'type_traits';assert header.read_bytes()==source_header.read_bytes()
    else:
        overlay=out/'overlay';overlay.mkdir();header=source_header
        (overlay/'type_traits').symlink_to(header);base+=['-I',overlay]
    observations={}
    def save():(out/'observations.json').write_text(json.dumps(observations,indent=2)+'\n')
    def step(label,argv,expected):
        argv=list(map(str,argv));t=time.monotonic_ns()
        r=subprocess.run(argv,cwd=out,capture_output=True,timeout=90)
        observations[label]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-t}
        (out/(label+'.stdout')).write_bytes(r.stdout);(out/(label+'.stderr')).write_bytes(r.stderr);save()
        assert r.returncode==expected,(label,r.returncode,r.stderr.decode(errors='replace'))
        return r.stdout
    obj=out/'arithmetic.obj';dep=out/'arithmetic.dependencies.json';typed=out/'arithmetic.typed.json'
    step('compile',[*base,'--dependency-facts='+str(dep),'--typed-facts='+str(typed),'-c',fixture/'main.cpp','-o',obj],0)
    d=json.loads(dep.read_text());t=json.loads(typed.read_text())
    assert d['accepted'] and d['complete'] and d['objectBytes']==obj.stat().st_size and obj.read_bytes()[:4]==b'\x7fELF'
    assert t['accepted'] and t['safety']=='ordinary-native'
    paths={Path(x['path']).resolve() for x in d['inputs']}
    assert {header.resolve(),core.resolve()}<=paths
    observations['compile'].update(objectBytes=obj.stat().st_size,inputs=len(d['inputs']),
        staticAssertions=(fixture/'main.cpp').read_text().count('static_assert('),headerBytes=header.stat().st_size,installed=a.installed);save()
    exe=out/'arithmetic';link=out/'arithmetic.link.json'
    step('link',[*base,obj,'--linker=cxclinker','--link-facts',link,'-o',exe],0)
    proof=json.loads(link.read_text())['proof']
    assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'] and proof['executableBytes']==exe.stat().st_size
    observations['link']['proof']=proof;save()
    assert step('target',[exe],42)==b''
    observations['target'].update(verifiedArithmeticCalls=2,verifiedFloatingCalls=2,verifiedTraitSideEffects=0);save()
    if not a.installed:
        obj=out/'false.obj';diag=out/'false.diagnostic.json'
        step('false-refusal',[*base,'--diagnostic-facts='+str(diag),'-c',fixture/'false.cpp','-o',obj],1)
        assert not obj.exists()
        report=json.loads(diag.read_text());assert not report['accepted'] and report['complete']
        assert any(row['stage']=='semantic' for row in report['diagnostics'])
        obj=out/'wrong-overload.obj';diag=out/'wrong-overload.diagnostic.json'
        step('wrong-overload-refusal',[*base,'--diagnostic-facts='+str(diag),'-c',fixture/'wrong-overload.cpp','-o',obj],1)
        assert not obj.exists()
        report=json.loads(diag.read_text());assert not report['accepted'] and report['complete']
        assert any(row['stage']=='semantic' for row in report['diagnostics'])
        obj=out/'strict.obj';safety=out/'strict.safety.jsonl';diag=out/'strict.diagnostic.json'
        step('strict-refusal',[*base,'--strict','--safety-report='+str(safety),'--diagnostic-facts='+str(diag),
                              '-c',fixture/'main.cpp','-o',obj],1)
        assert not obj.exists()
        if safety.exists():assert not json.loads(safety.read_text().splitlines()[-1])['accepted']
        if diag.exists():assert not json.loads(diag.read_text())['accepted']
    print('Selected actual Native arithmetic predicates PASS, installed='+str(a.installed))
if __name__=='__main__':main()
