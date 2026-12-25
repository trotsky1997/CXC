#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""CXC native front end -> structural AST -> native ELF -> real object-only link/run."""
import argparse,json,re,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('--compiler',required=True,type=Path)
p.add_argument('--linker-driver',default='cc',help='System link driver: receives an ELF object only, no source')
a=p.parse_args()
cx=a.compiler.resolve(strict=True)
fixture=Path(__file__).resolve().parent/'fixtures/s02_native_namespace'
src=fixture/'positive.cpp'
bad=fixture/'uninitialized.cpp'
target_line=next(i for i,l in enumerate(bad.read_text().splitlines(),1) if 'expected local initialization diagnostic' in l)
answer_line=next(i for i,l in enumerate(src.read_text().splitlines(),1) if 'int answer()' in l)
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    flags=['--backend=native','--compile-device=cpu','-std=c++23']
    def run(exe,*args,ok=True):
        argv=[str(exe),*map(str,args)]
        r=subprocess.run(argv,cwd=root,text=True,capture_output=True,timeout=60)
        if ok: assert r.returncode==0,(argv,r.stdout,r.stderr)
        else: assert r.returncode!=0,(argv,r.stdout,r.stderr)
        return r
    ast=root/'user.ast'
    run(cx,'emit','ast',*flags,src,'-o',ast)
    s=ast.read_text()
    for wanted in ('namespace-definition api','namespace-definition v2','inline','Owner','identifier record','namespace-alias-definition stable','identifier answer'):
        assert wanted in s,(wanted,s)
    object_path=root/'user.o';facts_path=root/'user.json'
    run(cx,*flags,'-c','--compile-facts',facts_path,src,'-o',object_path)
    assert object_path.read_bytes()[:4]==b'\x7fELF'
    facts=json.loads(facts_path.read_text())
    assert facts['factsSchema']=='cxc.lowir-facts.v1' and facts['loweringDevice']=='cpu'
    assert Path(facts['input']).name==src.name and facts['ok'] is True,facts
    entries={r['name']:r for r in facts['functions']}
    answer=next(r for r in entries.values() if r['name'].endswith('answer'))
    main=entries['main']
    for f in (answer,main):
        assert f['cfg']['status']=='computed' and f['cfg']['blockIds'],f
        assert Path(f['location']['file']).name==src.name,f
        assert f['nativeStrictLifetime']['scope']=='local-stack-epoch',f
    assert answer['location']['line']==answer_line,answer['location']
    assert any(e['caller']==main['symbol'] and e['callee']==answer['symbol'] for e in facts['callGraph']['edges']),facts['callGraph']
    # Only an actual native ELF object is passed to the system linker driver.
    run(a.linker_driver,object_path,'-o',root/'program')
    assert (root/'program').read_bytes()[:4]==b'\x7fELF'
    exe=subprocess.run([root/'program'],cwd=root,capture_output=True,timeout=10)
    assert exe.returncode==42,(exe.returncode,exe.stderr)
    # Genuine Native LowIR advisory observation; never compile or run undefined code.
    badfacts=root/'uninitialized.json'
    run(cx,*flags,'-fsyntax-only','--compile-facts',badfacts,bad)
    negative=json.loads(badfacts.read_text())
    missing=next(r for r in negative['functions'] if r['name'].endswith('missing'))
    init=missing['localInitialization']
    assert init['status']=='computed' and init['advisory'] is True,init
    assert any(d.get('slotName')=='value' and d.get('line')==target_line and Path(d.get('source','')).name==bad.name and d.get('column',0)>0 for d in init['diagnostics']),init
    for name,text in [('bad_namespace.cpp','namespace api:: { int x; }\n'),('unsupported_module.cpp','export module usermod;\nexport int x();\n')]:
        path=root/name;path.write_text(text);badobj=root/(name+'.o')
        failure=run(cx,*flags,'-c',path,'-o',badobj,ok=False)
        assert not badobj.exists() and failure.stderr,(name,failure.stderr)
    assert not list(root.glob('*uninitialized*.o'))
    print(json.dumps({'native_object':'ELF','linked_exit':exe.returncode,'native_cfg':[answer['cfg']['status'],main['cfg']['status']],
                      'answer_source':answer['location'],'actual_init_diagnostic':init['diagnostics'],
                      'lifetime_scope_status':{f['name']:f['nativeStrictLifetime']['status'] for f in (answer,main)}},ensure_ascii=False))
    print('Native independent C++ structural AST, typed facts, ELF object-only link/run and negative compile/facts controls PASS')
