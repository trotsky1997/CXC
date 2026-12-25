#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual native typed initialization/lifetime prerequisite, not Strict acceptance."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path);a=p.parse_args()
source=Path(__file__).resolve().parent/'fixtures/s02_native_namespace/scalar_strict.cpp'
with tempfile.TemporaryDirectory() as t:
    root=Path(t);report=root/'scalar.json'
    argv=[a.compiler.resolve(),'--backend=native','--compile-device=cpu','-std=c++23','-fsyntax-only','--compile-facts',report,source]
    r=subprocess.run(argv,cwd=root,capture_output=True,text=True,timeout=60)
    assert r.returncode==0,(r.stdout,r.stderr)
    facts=json.loads(report.read_text())
    functions=facts['functions']; assert facts['factsSchema']=='cxc.lowir-facts.v1' and facts['loweringDevice']=='cpu'
    answer=next(f for f in functions if f['name'].endswith('answer'))
    assert answer['localInitialization']['status']=='computed' and answer['localInitialization']['slots'],answer
    assert not answer['localInitialization']['diagnostics']
    for f in functions:
        assert f['nativeStrictLifetime']['status']=='covered-no-findings' and not f['nativeStrictLifetime']['findings'],f
        assert f['cfg']['status']=='computed'
    print(json.dumps({'function':answer['name'],'actual_initialized_slots':answer['localInitialization']['slots'],'lifetime':{f['name']:f['nativeStrictLifetime']['status'] for f in functions}}))
    print('native scalar initialization typed facts prerequisite PASS (not a Strict result)')
