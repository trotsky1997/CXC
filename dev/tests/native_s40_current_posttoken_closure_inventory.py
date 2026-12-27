#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Read-only same-selected original posttoken object and SDK inventory."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import struct

def need(ok,detail):
    if not ok:raise AssertionError(detail)

def load(p):return json.loads(p.read_bytes())

def elf_symbols(raw):
    need(len(raw)>=64 and raw[:6]==bytes((127,69,76,70,2,1)),len(raw))
    h=struct.unpack_from('<16sHHIQQQIHHHHHH',raw)
    need((h[1],h[2])==(1,62),h)
    shoff,entsize,count=h[6],h[11],h[12]
    need(entsize==64 and 0<count<=4096 and shoff+64*count<=len(raw),h)
    sections=[struct.unpack_from('<IIQQQQIIQQ',raw,shoff+i*64) for i in range(count)]
    tables=[x for x in sections if x[1]==2]
    need(len(tables)==1,len(tables));tab=tables[0]
    need(tab[9]==24 and tab[5]%24==0 and tab[4]+tab[5]<=len(raw) and 0<tab[6]<count,tab)
    ts=sections[tab[6]];need(ts[1]==3 and ts[4]+ts[5]<=len(raw),ts)
    strings=raw[ts[4]:ts[4]+ts[5]];rows=[]
    for i in range(1,tab[5]//24):
        name,info,other,ndx,value,size=struct.unpack_from('<IBBHQQ',raw,tab[4]+i*24)
        if not name or info>>4 not in (1,2):continue
        need(name<len(strings),name);end=strings.find(bytes((0,)),name);need(end>name,name)
        rows.append({'name':strings[name:end].decode('utf-8'),'binding':info>>4,'type':info&15,
                     'visibility':other&3,'section':ndx,'size':size})
    return rows

def members(raw):
    need(raw.startswith(bytes((33,60,97,114,99,104,62,10))),raw[:8]);pos=8;names=b''
    while pos<len(raw):
        need(pos+60<=len(raw) and raw[pos+58:pos+60]==bytes((96,10)),pos)
        field=raw[pos:pos+16].decode('ascii').strip()
        size=int(raw[pos+48:pos+58].decode('ascii').strip())
        start=pos+60;end=start+size;need(end<=len(raw),pos)
        data=raw[start:end];pos=end+(size&1)
        if field=='//':names=data;continue
        if field in ('/','/SYM64/'):continue
        if field.startswith('#1/'):
            n=int(field[3:]);need(0<n<=len(data),field)
            name=data[:n].rstrip(bytes((0,))).decode();data=data[n:]
        elif field.startswith('/'):
            n=int(field[1:]);endname=names.find(bytes((47,10)),n)
            need(0<=n<endname,field);name=names[n:endname].decode()
        else:name=field.rstrip('/')
        yield name,data
    need(pos==len(raw),pos)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--sdk',type=Path,required=True);p.add_argument('--source-root',type=Path,required=True)
    p.add_argument('--compiler-bytes',type=int,required=True)
    p.add_argument('--receipts',type=Path,nargs='+',required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();sdk=a.sdk.resolve(strict=True);root=a.source_root.resolve(strict=True);cxc=sdk/'bin/cxc'
    need(cxc.stat().st_size==a.compiler_bytes,cxc)
    owners={};imports={};defs=defaultdict(list);weak=defaultdict(list)
    folders=[x.resolve(strict=True) for x in a.receipts];need(len(set(folders))==len(folders),folders)
    for folder in folders:
        role=folder.name;need(role not in owners,role)
        ob=load(folder/'observation.json');dep=load(folder/'dependencies.json')
        diag=load(folder/'diagnostics.json');typed=load(folder/'typed.json')
        obj=folder/'actual.obj';raw=obj.read_bytes()
        need(ob['rc']==0 and ob['attempted']==1 and ob['objectBytes']==len(raw) and
             ob['argv'][0]==str(cxc) and '--sysroot='+str(sdk/'sysroot') in ob['argv'] and
             not ob['strictClaim'] and ob['linkActions']==ob['targetActions']==0,ob)
        need(dep['accepted'] and dep['complete'] and dep['objectBytes']==len(raw) and diag['accepted'] and
             diag['complete'] and diag['diagnosticCount']==0 and typed['accepted'] and typed['safety']=='ordinary-native',role)
        observed_inputs=set()
        for x in dep['inputs']:
            path=Path(x['path']).resolve(strict=True);st=path.stat()
            need((st.st_dev,st.st_ino,st.st_size)==(x['device'],x['inode'],x['bytes']),path)
            need(path.is_relative_to(root/'dev') or path.is_relative_to(sdk/'sysroot'),path)
            observed_inputs.add(path)
        source=Path(ob['source']).resolve(strict=True)
        need(source in observed_inputs and source.stat().st_size==ob['sourceBytes'],source)
        rows=elf_symbols(raw)
        imports[role]={r['name'] for r in rows if r['section']==0}
        need(imports[role]==set(ob['namedPhysicalImports']),role)
        for r in rows:
            if r['section'] and r['visibility'] in (0,2,3):
                (defs if r['binding']==1 else weak)[r['name']].append({'owner':role,**r})
        owners[role]={'source':str(source),'object':str(obj),'objectBytes':len(raw),'elapsedNs':ob['elapsedNs'],
                      'imports':sorted(imports[role]),'actualEhTpoff32':ob['actualEhTpoff32'],
                      'typedFacts':str(folder/'typed.json'),'dependencyFacts':str(folder/'dependencies.json')}
    und=set.union(*imports.values());edges=[];unresolved={};duplicates={k:v for k,v in defs.items() if len(v)>1}
    for symbol in sorted(und):
        users=sorted(k for k,v in imports.items() if symbol in v)
        providers=defs.get(symbol,[])
        if len(providers)==1:
            edges.extend({'consumer':u,'symbol':symbol,'provider':providers[0]['owner']} for u in users)
        else:unresolved[symbol]={'consumers':users,'ambiguousStrongCandidates':providers,'weakProjectCandidates':weak.get(symbol,[])}
    # Exact installed archive definitions are merely physical candidates.
    # They are not actual linker selections or transitive closure.
    archives=sorted((sdk/'sysroot/usr/lib').rglob('*.a'));archive_inventory=[];runtime=defaultdict(list)
    for archive in archives:
        raw=archive.read_bytes();st=archive.stat();names=[]
        for member,data in members(raw):
            names.append(member)
            for row in elf_symbols(data):
                if row['name'] in unresolved and row['section'] and row['visibility'] in (0,2,3):
                    runtime[row['name']].append({'archive':str(archive),'member':member,**row})
        archive_inventory.append({'path':str(archive),'device':st.st_dev,'inode':st.st_ino,'bytes':len(raw),'members':names})
    need(bool(archives),archive_inventory)
    for sym,row in unresolved.items():row['sameSdkArchiveCandidates']=runtime.get(sym,[])
    out={'scope':'ordinary-native-current-posttoken-physical-inventory','selectedSdk':str(sdk),'compilerBytes':cxc.stat().st_size,
         'actualObjects':owners,'objectCount':len(owners),'objectBytes':sum(x['objectBytes'] for x in owners.values()),
         'uniqueImports':len(und),'strongProjectSymbols':len({r['symbol'] for r in edges}),'projectEdges':edges,
         'duplicateStrongDefinitions':duplicates,'duplicateWeakNames':sum(len(v)>1 for v in weak.values()),'weakEquivalenceProved':False,
         'remainingAfterStrongProject':unresolved,'archiveInventory':archive_inventory,
         'sameSdkCandidateSymbols':len(runtime),'noArchiveCandidateSymbols':sorted(set(unresolved)-runtime.keys()),
         'historicalObjectsUsed':False,'actualLinkActions':0,'actualCompileActions':0,'actualTargetActions':0,
         'strictClaim':False,'wholeToolVerified':False}
    dest=a.output.resolve();need(not dest.exists(),dest);dest.parent.mkdir(parents=True,exist_ok=True)
    with dest.open('x') as f:json.dump(out,f,indent=2);f.write('\n')
    print('ACTUAL_CURRENT_POSTTOKEN_PHYSICAL_INVENTORY',len(owners),len(und),len(edges),len(unresolved),len(runtime),flush=True)

if __name__=='__main__':main()
