#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Strict tests for copied PMR allocator resource identity and storage lifetime."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--compiler',required=True,type=Path)
p.add_argument('--json',required=True,type=Path)
a=p.parse_args(); a.json=a.json.resolve();a.json.parent.mkdir(parents=True,exist_ok=True)
base='#include <memory_resource>\n#include <vector>\n#include <span>\n#include <cstddef>\nusing A=std::pmr::polymorphic_allocator<std::byte>;using V=std::pmr::vector<std::byte>;\n'
cases=(
 ('static_handle','', 'A f(){return A(std::pmr::new_delete_resource());}'),
 ('static_owner','', 'struct B { V v; B():v(std::pmr::new_delete_resource()){} }; int f(){ B b;return b.v.empty();}'),
 ('local_in_scope','', 'int f(){std::pmr::monotonic_buffer_resource r;V v{A(&r)};return v.empty();}'),
 ('borrowed_parameter','', 'V f(std::pmr::memory_resource& r){return V(A(&r));}'),
 ('dead_local_resource','CX2004', 'V f(){std::pmr::monotonic_buffer_resource r;return V(A(&r));}'),
 ('dead_local_allocator_resource','CX2004','A f(){std::pmr::monotonic_buffer_resource r;return A(&r);}'),
 ('dead_local_owned_elements','CX2004','std::span<const std::byte> f(){V v{A(std::pmr::new_delete_resource())};return std::span<const std::byte>(v);}'),
 ('opaque_default_resource','CX2011','V f(){return V{};}'),
 ('raw_dereference','CX1003','int f(int* p){return *p;}'),
)
rows=[]
with tempfile.TemporaryDirectory(dir=a.json.parent) as wd:
 root=Path(wd)
 for name,code,body in cases:
  src=root/(name+'.cpp');src.write_text(base+body+'\n')
  report=root/(name+'.jsonl')
  command=[a.compiler.resolve(),'--backend=gcc','-std=c++29','--strict','-fsyntax-only','--safety-report='+str(report),src]
  result=subprocess.run(command,cwd=root,capture_output=True,text=True,timeout=90)
  events=[json.loads(x) for x in report.read_text().splitlines()] if report.is_file() else []
  policy=next((x for x in events if x.get('kind')=='policy'),{})
  summary=next((x for x in reversed(events) if x.get('kind')=='summary'),{})
  good=policy.get('mode')==1 and summary.get('unsafe')==0
  if not code:good=good and result.returncode==0 and summary.get('errors')==0 and summary.get('functions',0)>0
  else:good=good and result.returncode!=0 and code in result.stderr and summary.get('errors',0)>0
  rows.append(dict(name=name,expected=code or 'accept',exit=result.returncode,passed=good,stderr=result.stderr,events=events))
a.json.write_text(json.dumps(rows,indent=2)+'\n')
for row in rows:
 print(row['name'],row['passed'],row['exit'],row['stderr'][:160])
print('S02-r2 Strict PMR resource provenance:',sum(x['passed'] for x in rows),'/',len(rows))
raise SystemExit(0 if all(x['passed'] for x in rows) else 1)
