import pathlib,subprocess,time,json,sys,re
c,n,d=map(pathlib.Path,sys.argv[1:]);d.mkdir(parents=True,exist_ok=False)
driver=n/'bin/cxc';fix=c/'dev/tests/fixtures'
base=[str(driver),'--backend=native','--target=linux','--compile-device=cpu','-std=c++23',f'--sysroot={n/"sysroot"}']
o=d/'provider.o';bmi=d/'provider.bmi';facts=d/'provider.json';safety=d/'provider.safety.jsonl';io=d/'importer.o';imp=d/'importer.json';exe=d/'program';link=d/'link.json';action=[]
def run(label,argv,expected=0):
 argv=list(map(str,argv));t=time.monotonic_ns();tr=d/(label+'.trace')
 q=subprocess.run(['/usr/bin/strace','-f','-s','16384','-e','trace=execve,connect','-o',str(tr),*argv],cwd=d,capture_output=True,timeout=60)
 rr={'label':label,'argv':argv,'rc':q.returncode,'elapsedNs':time.monotonic_ns()-t};action.append(rr)
 (d/(label+'.stdout')).write_bytes(q.stdout);(d/(label+'.stderr')).write_bytes(q.stderr);(d/(label+'.exit')).write_text(str(q.returncode)+'\n')
 (d/'partial-observations.json').write_text(json.dumps(action,indent=2)+'\n')
 assert q.returncode==expected,(label,q.returncode,q.stderr)
 trace=tr.read_text(errors='replace');actual=re.findall(r'execve\("([^"]+)"',trace)
 assert actual==[argv[0]] and 'connect(' not in trace,(label,actual)
 return q
run('provider',[*base,'--strict','-c',fix/'native_module_provider/valid.cppm','--module-provider=lane.editor',f'--module-bmi={bmi}',f'--module-facts={facts}',f'--safety-report={safety}','-o',o])
p=json.loads(facts.read_text());assert p['scope']=='native-module-provider-v1' and p['accepted'] and p['validatedObject'] and p['validatedBmi']
assert (p['module'],p['typedDeclarations'],p['privateFunctions'],p['exportedFunctions'])==('lane.editor',6,2,4)
assert p['objectBytes']==o.stat().st_size and p['bmiBytes']==bmi.stat().st_size and len(p['exportRecords'])==4
assert p['bmiReadRecords']==p['bmiWriteRecords']==4 and o.read_bytes()[:6]==b'\x7fELF\x02\x01'
q=next(x for x in map(json.loads,safety.read_text().splitlines()) if x['kind']=='summary')
assert q['accepted'] and q['validatedABI'] and q['validatedObject'] and q['errors']==0
inspect=run('inspect',[driver,'module','inspect','--bmi',bmi,'--json'])
v=json.loads(inspect.stdout);assert v['validatedBmi'] and v['exportRecords']==p['exportRecords'] and v['bmiBytes']==p['bmiBytes']
run('importer',[*base,'-c',fix/'native_module_import/valid.cpp',f'--module-import=lane.editor={bmi}',f'--module-import-facts={imp}','-o',io])
i=json.loads(imp.read_text());assert i['accepted'] and i['validatedBmis'] and i['validatedObject'] and i['typedBindings']==4 and i['importedCalls']==4 and i['bodySafety']=='unproved' and i['safety']=='ordinary-native'
assert i['objectBytes']==io.stat().st_size and io.read_bytes()[:6]==b'\x7fELF\x02\x01'
run('link',[*base,'--linker=cxclinker','--link-facts',link,io,o,'-o',exe]);assert exe.read_bytes()[:6]==b'\x7fELF\x02\x01'
run('target',[exe],42)
r={'scope':'actual-affected-bmi-writer-production-positive','actions':action,'provider':p,'strictSummary':q,'inspect':v,'importer':i,'link':json.loads(link.read_text()),'objectBytes':[o.stat().st_size,io.stat().st_size],'bmiBytes':bmi.stat().st_size,'imageBytes':exe.stat().st_size}
(d/'observation.json').write_text(json.dumps(r,indent=2)+'\n')
print('S40 BMI production PASS5',r['objectBytes'],r['bmiBytes'],r['imageBytes'])
