#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual installed Native Linux float.h/cfloat typed representation and refusal gate."""
import argparse
import json
import os
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode=True

def need(ok,detail):
    if not ok:raise AssertionError(detail)

def load(p):return json.loads(p.read_bytes())

def physical(path):
    raw=path.read_bytes();need(raw[:6]==bytes((127,69,76,70,2,1)),path)
    h=struct.unpack_from('<16sHHIQQQIHHHHHH',raw)
    need((h[1],h[2])==(1,62) and h[11]==64 and 0<h[12]<=512 and h[6]+64*h[12]<=len(raw),h)
    sec=[struct.unpack_from('<IIQQQQIIQQ',raw,h[6]+64*i) for i in range(h[12])]
    tables=[i for i,x in enumerate(sec) if x[1]==2];need(len(tables)==1,tables)
    t=sec[tables[0]];need(t[9]==24 and t[5]%24==0 and t[4]+t[5]<=len(raw),t)
    st=sec[t[6]];need(st[1]==3 and st[4]+st[5]<=len(raw),st);strings=raw[st[4]:st[4]+st[5]]
    expected={
      'cxc_f32_min':(4,0x00800000),'cxc_f32_max':(4,0x7f7fffff),
      'cxc_f32_epsilon':(4,0x34000000),'cxc_f32_true_min':(4,1),
      'cxc_f64_min':(8,0x0010000000000000),'cxc_f64_max':(8,0x7fefffffffffffff),
      'cxc_f64_epsilon':(8,0x3cb0000000000000),'cxc_f64_true_min':(8,1),
      'cxc_x87_min':(16,(0x8000000000000000,1)),'cxc_x87_max':(16,(0xffffffffffffffff,0x7ffe)),
      'cxc_x87_epsilon':(16,(0x8000000000000000,0x3fc0)),'cxc_x87_true_min':(16,(1,0))}
    actual={}
    for i in range(t[5]//24):
        n,info,other,idx,v,size=struct.unpack_from('<IBBHQQ',raw,t[4]+24*i)
        need(n<len(strings),n);end=strings.find(bytes((0,)),n);need(end>=n,n)
        name=strings[n:end].decode()
        if name not in expected:continue
        length,bits=expected[name];need(name not in actual and info==0x11 and 0<idx<h[12] and size==length,(name,info,idx,size))
        s=sec[idx];need(s[1]==1 and s[2]&2 and v+size<=s[5] and s[4]+v+size<=len(raw),(name,s))
        data=raw[s[4]+v:s[4]+v+size]
        observed=struct.unpack_from('<QH',data) if size==16 else int.from_bytes(data,'little')
        need(observed==bits,(name,observed,bits))
        actual[name]={'symbolTableIndex':i,'section':idx,'offset':v,'bytes':size,
                      'physicalBits':observed,'paddingBytes':data[10:].hex() if size==16 else None}
    need(set(actual)==set(expected),actual)
    return actual

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('sdk','cxc-source','receipts'):p.add_argument('--'+k,type=Path,required=True)
    p.add_argument('--resume-inspect',type=Path)
    a=p.parse_args();sdk=a.sdk.resolve(strict=True);root=a.cxc_source.resolve(strict=True);cxc=(sdk/'bin/cxc').resolve(strict=True)
    source=Path(__file__).resolve().parent/'fixtures/s40-native-float-limits'
    harness=root/'dev/tests/native_formal_action_receipt.py';sys.path.insert(0,str(harness.parent))
    from native_formal_action_receipt import ActionLedger
    include=sdk/'sysroot/usr/include';headers=[include/'float.h',include/'cfloat']
    for header in headers:
        need(header.is_file() and not header.is_symlink() and
             header.read_bytes()==(root/'sdk/native-minimal/include'/header.name).read_bytes(),header)
    ledger=ActionLedger(a.receipts,resume_from=a.resume_inspect);d=ledger.directory
    os.environ.clear();os.environ.update(HOME=str(d),LC_ALL='C',NO_COLOR='1',PATH=str(cxc.parent))
    tracer=Path('/usr/bin/strace').resolve(strict=True)
    def run(label,argv,inputs,outputs,absent,rc):
        trace=d/(label+'.trace')
        wrapped=[tracer,'--kill-on-exit','-f','-qq','-s','8192','-e','trace=execve,execveat,connect','-o',trace,*argv]
        row=ledger.run(label,wrapped,inputs=[tracer,cxc,*headers,harness,*inputs],
                       outputs=[trace,*outputs],absent=absent,expected_rc=rc,timeout=180)
        raw=trace.read_text();need(raw.count('execve(')==1 and 'execveat(' not in raw and 'connect(' not in raw and str(cxc) in raw,raw)
        return row
    inspect_args=[cxc,'sdk','inspect','--root',sdk,'--target','linux-x64','--json']
    if a.resume_inspect:
        origin=a.resume_inspect.resolve(strict=True)
        previous=ledger.previous
        need(set(previous)=={'inspect','ordinary'} and previous['ordinary']['status']=='failed-process' and
             previous['ordinary']['rc']==1 and 'a freestanding environment is supported only for C input' in
             (origin/'ordinary.stderr').read_text(),previous)
        trace=origin/'inspect.trace'
        wrapped=[tracer,'--kill-on-exit','-f','-qq','-s','8192','-e','trace=execve,execveat,connect','-o',trace,*inspect_args]
        row=ledger.retain('inspect',wrapped,inputs=[tracer,cxc,*headers,harness,sdk/'share/cxc/sdk.json'],
                          outputs=[trace],expected_rc=0)
        raw=trace.read_text();need(raw.count('execve(')==1 and 'execveat(' not in raw and 'connect(' not in raw and str(cxc) in raw,raw)
    else:
        origin=d
        row=run('inspect',inspect_args,[sdk/'share/cxc/sdk.json'],[],[],0)
    meta=load(origin/'inspect.stdout')
    need(meta['accepted'] and meta['root']==str(sdk) and meta['work']['headerFiles']==10 and meta['work']['archiveMembers']==2,meta)
    ledger.observe('inspect','observed','actual matching newly installed base float headers discovery10')
    results={'inspectNs':row['elapsedNs'],'headerFiles':meta['work']['headerFiles']}
    base=[cxc,'--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
          '--sysroot='+str(sdk/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-nostdinc','-nostdinc++','-O0']
    values=source/'values.cpp';obj=d/'values.obj';dep=d/'values.dependencies.json';diag=d/'values.diagnostics.json'
    ordinary_label='ordinary-profile-corrected' if a.resume_inspect else 'ordinary'
    row=run(ordinary_label,[*base,'--dependency-facts='+str(dep),'--diagnostic-facts='+str(diag),'-c',values,'-o',obj],
            [values,sdk/'sysroot'],[obj,dep,diag],[],0)
    try:
        df=load(dep);gf=load(diag)
        need(df['accepted'] and df['complete'] and df['objectBytes']==obj.stat().st_size and
             gf['accepted'] and gf['complete'] and gf['diagnosticCount']==0,(df,gf))
        paths=set()
        for x in df['inputs']:
            q=Path(x['path']).resolve(strict=True);st=q.stat()
            need((st.st_dev,st.st_ino,st.st_size)==(x['device'],x['inode'],x['bytes']),q)
            paths.add(q)
        need(paths=={values.resolve(),*headers},paths)
        constants=physical(obj)
        ledger.observe(ordinary_label,'observed','actual physical typed representation constants; no x87 arithmetic or fenv claim')
    except Exception as ex:
        ledger.observe(ordinary_label,'observer-failed',str(ex));raise
    results.update(ordinaryNs=row['elapsedNs'],objectBytes=obj.stat().st_size,physicalConstants=constants)
    strict_obj=d/'strict.obj';safety=d/'strict.jsonl'
    row=run('strict',[*base,'--strict','--safety-report='+str(safety),'-c',values,'-o',strict_obj],
            [values,sdk/'sysroot'],[safety],[strict_obj],1)
    events=[json.loads(x) for x in safety.read_text().splitlines() if x]
    need(events[-1]['kind']=='summary' and events[-1]['accepted'] is False and events[-1]['objectBytes']==0 and
         any(x['kind']=='diagnostic' and x['code']=='CXN0001' for x in events),events)
    ledger.observe('strict','expected-refusal','actual Native Strict refuses outside checked floating global scope')
    results.update(strictNs=row['elapsedNs'],strictDiagnostics=[x for x in events if x['kind']=='diagnostic'])
    bad=source/'wrong-profile.cpp';bad_obj=d/'wrong-profile.obj'
    row=run('missing-predefine',[*base,'-c',bad,'-o',bad_obj],[bad,sdk/'sysroot'],[],[bad_obj],1)
    err=(d/'missing-predefine.stderr').read_text()
    need('CXC minimal float limits require Native Linux x86-64 floating target predefines' in err,err)
    ledger.observe('missing-predefine','expected-refusal','actual selected header guard prevents unknown representation')
    results.update(guardNs=row['elapsedNs'],actualActions=4,compileActions=3,linkActions=0,targetActions=0,
                   fullStrict=False,dynamicFenv=False,x87ArithmeticProved=False)
    (d/'observations.json').write_text(json.dumps(results,indent=2)+'\n')
    print('ACTUAL_NATIVE_FLOAT_LIMITS_GATE_PASS',flush=True)

if __name__=='__main__':main()
