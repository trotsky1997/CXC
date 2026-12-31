#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual first ordinary caller projection refusal; no link/target/replay of provider."""
import argparse,json,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return/consumer.cpp'
obj=d/'consumer.o';typed=d/'consumer.typed.json';facts=d/'consumer.compile-facts.json'
argv=list(map(str,[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
    '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions',
    '-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime','--stats','--typed-facts='+str(typed),
    '--emit-compile-facts='+str(facts),'-c',fixture,'-o',obj]))
t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
(d/'consumer.stdout').write_bytes(v.stdout);(d/'consumer.stderr').write_bytes(v.stderr)
seen={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
save();assert v.returncode==0,v.stderr
counts={k:int(n) for k,n in re.findall(r'\b(expected_projection_\w+)=(\d+)',v.stderr.decode())}
seen['counters']=counts;seen['objectBytes']=obj.stat().st_size;save()
assert counts['expected_projection_plans']==counts['expected_projection_reads']==0,counts
assert counts['expected_projection_attempts']==1,counts
reasons=('None','NoConstraints','WalkIncomplete','Truncated','RowCount','RowIdentity',
         'DestinationIdentity','OwnerLayout','StorageField','TagField','UnionLayout','ActiveField',
         'GuardShape','UnexpectedValueLeaves','ErrorLayout','NestedField','ReadIdentity','DuplicateRead','TotalCount','LayoutPrerequisite','LayoutRequest')
reason=counts['expected_projection_reason'];assert 0<reason<len(reasons),counts
seen['firstRejection']=reasons[reason]
assert counts['expected_projection_layout_present'] in (0,1) and counts['expected_projection_layout_complete'] in (0,1),counts
assert counts['expected_projection_layout_known'] in (0,1) and counts['expected_projection_field_known'] in (0,1),counts
if not counts['expected_projection_layout_known']:
    assert not counts['expected_projection_size'] and not counts['expected_projection_align'],counts
if not counts['expected_projection_field_known']:
    assert not counts['expected_projection_field_ordinal'] and not counts['expected_projection_field_offset_bits'],counts
q=json.loads(typed.read_text());assert q['accepted'] and q['safety']=='ordinary-native' and not q['expectedReturnObservationsTruncated'],q
rows=q['expectedCallerSites'];assert len(rows)==4 and all(x['verified'] for x in rows) and sum(x['readCount'] for x in rows)==6,rows
seen['actualTypedRows']=rows;lf=json.loads(facts.read_text());assert lf['ok']
main=next(x for x in lf['functions'] if x['name']=='main')
seen['actualLocalMemoryRanges']=main['localMemoryRanges'];seen['actualNativeStrictLifetime']=main['nativeStrictLifetime']
seen['wholeComplete']=lf['complete'];save()
print('Actual ordinary caller first plan rejection observed: '+reasons[reason]+'; no projection or Strict admission.')
