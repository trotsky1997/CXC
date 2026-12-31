#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Read-only representative comparisons of actual current shared weak ELF bodies."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import struct

def need(ok,detail):
    if not ok:raise AssertionError(detail)

def load(p):return json.loads(p.read_bytes())

def elf(path):
    raw=path.read_bytes();need(raw[:6]==bytes((127,69,76,70,2,1)),path)
    h=struct.unpack_from('<16sHHIQQQIHHHHHH',raw)
    need((h[1],h[2])==(1,62) and h[11]==64 and 0<h[12]<=4096 and h[6]+64*h[12]<=len(raw),path)
    sec=[struct.unpack_from('<IIQQQQIIQQ',raw,h[6]+64*i) for i in range(h[12])]
    cached={}
    def content(i):
        if i not in cached:
            x=sec[i]
            if x[1]==8:cached[i]=bytes(x[5])
            else:
                need(x[4]+x[5]<=len(raw),(path,i))
                cached[i]=raw[x[4]:x[4]+x[5]]
        return cached[i]
    def z(st,i):
        need(i<len(st),(path,i));end=st.find(bytes((0,)),i);need(end>=i,(path,i))
        return st[i:end].decode('utf-8')
    names=[z(content(h[13]),x[0]) for x in sec];tables=[i for i,x in enumerate(sec) if x[1]==2]
    need(len(tables)==1,path);si=tables[0];strings=content(sec[si][6]);syms=[]
    need(sec[si][9]==24 and sec[si][5]%24==0,path)
    for off in range(0,len(content(si)),24):
        n,info,other,ndx,value,size=struct.unpack_from('<IBBHQQ',content(si),off)
        syms.append((z(strings,n),info,other&3,ndx,value,size))
    rel=defaultdict(list)
    for i,s in enumerate(sec):
        if s[1] not in (4,9):continue
        need(s[1]==4 and s[6]==si and s[9]==24 and s[5]%24==0,(path,i))
        for pos in range(0,len(content(i)),24):
            off,ri,add=struct.unpack_from('<QQq',content(i),pos);need(ri>>32<len(syms),path)
            rel[s[7]].append((off,ri&0xffffffff,syms[ri>>32],add))
    result={}
    for name,info,vis,ndx,v,size in syms:
        if info>>4!=2 or not name or not ndx:continue
        need(name not in result and 0<ndx<len(sec),(path,name,ndx))
        need(v+size<=len(content(ndx)),(path,name))
        body=content(ndx)[v:v+size];rels=[]
        for off,kind,target,add in rel[ndx]:
            if not v<=off<v+size:continue
            t,ti,tv,tn,tval,tsize=target;binding=ti>>4;typ=ti&15
            if binding in (1,2):
                # Same global symbol/link identity; binding/type/section of
                # declaration may differ from its definition.
                need(bool(t),(path,name,target))
                item={'kind':'named','symbol':t}
            else:
                need(0<tn<len(sec),(path,name,target))
                section=sec[tn];item={'kind':'local','symbol':t,'type':typ,'visibility':tv,
                                      'section':names[tn],'sectionType':section[1],'flags':section[2],
                                      'value':tval,'size':tsize}
                if tn==ndx and v<=tval<v+size:
                    item={'kind':'within-body','type':typ,'relative':tval-v}
                elif (binding==0 and typ==1 and tv==0 and names[tn]=='.rodata' and section[1:3]==(1,2)
                    and tsize>0 and tval+tsize<=len(content(tn)) and kind==2 and add==-4
                    and not any(tval<=ro<tval+tsize for ro,_,_,_ in rel[tn])):
                    # Exact immutable literal bytes and identity, candidate
                    # alias only if labels differ, never an automatic waiver.
                    item.update(kind='literal',bytes=content(tn)[tval:tval+tsize].hex(),internalRelocations=0)
            rels.append({'offset':off-v,'type':kind,'addend':add,'target':item})
        rels.sort(key=lambda r:(r['offset'],r['type'],r['addend']))
        result[name]={'type':info&15,'visibility':vis,'sectionType':sec[ndx][1],'flags':sec[ndx][2],
                      'size':size,'body':body,'relocations':rels}
    return result

def relation(a,b):
    fields=('type','visibility','sectionType','flags','size')
    different={k:[a[k],b[k]] for k in fields if a[k]!=b[k]}
    if a['body']!=b['body']:
        lim=min(len(a['body']),len(b['body']))
        off=next((i for i in range(lim) if a['body'][i]!=b['body'][i]),lim)
        different['body']={'firstOffset':off,'representative':a['body'][off:off+16].hex(),
                           'other':b['body'][off:off+16].hex()}
    ra=a['relocations'];rb=b['relocations'];aliases=[];deltas=[]
    if len(ra)!=len(rb):different['relocationCount']=[len(ra),len(rb)]
    for left,right in zip(ra,rb):
        l=left['target'];r=right['target']
        if all(left[k]==right[k] for k in ('offset','type','addend')):
            if l==r and l['kind']!='local':continue
            # For exact same-named private literals, actual target content
            # and immutable section role matter, not object-local address.
            if l['kind']==r['kind']=='literal' and l['bytes']==r['bytes'] and l['size']==r['size']:
                if l['symbol']!=r['symbol']:
                    aliases.append({'offset':left['offset'],'type':left['type'],'addend':left['addend'],
                                    'representative':l,'other':r})
                continue
        deltas.append({'representative':left,'other':right})
    if deltas:different['relocations']=deltas
    return different,aliases

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--inventory',type=Path,required=True);p.add_argument('--out',type=Path,required=True)
    a=p.parse_args();o=load(a.inventory)
    need(o['scope']=='ordinary-native-current-posttoken-physical-inventory' and
         not o['historicalObjectsUsed'] and not o['actualCompileActions'] and not o['actualLinkActions'] and
         not o['actualTargetActions'] and not o['strictClaim'],o['scope'])
    groups=defaultdict(list)
    for role,v in o['actualObjects'].items():
        obj=Path(v['object']).resolve(strict=True);need(obj.stat().st_size==v['objectBytes'],obj)
        for name,value in elf(obj).items():groups[name].append((role,value))
    shared={k:v for k,v in groups.items() if len(v)>1}
    need(len(shared)==o['duplicateWeakNames'],len(shared))
    comparisons=0;exact=0;alias_rows=[];unresolved=[];group_rows=[]
    for name,entries in sorted(shared.items()):
        role,body=entries[0];group_rows.append({'symbol':name,'representative':role,'owners':[x[0] for x in entries]})
        for other,row in entries[1:]:
            comparisons+=1;deltas,aliases=relation(body,row)
            if deltas:unresolved.append({'symbol':name,'representative':role,'other':other,'differences':deltas,'literalCandidates':aliases})
            elif aliases:alias_rows.append({'symbol':name,'representative':role,'other':other,'literalCandidates':aliases})
            else:exact+=1
    result={'scope':'ordinary-native-current-posttoken-repeated-weak-physical-observation',
            'sourceInventory':str(a.inventory.resolve(strict=True)),'selectedSdk':o['selectedSdk'],
            'objectCount':len(o['actualObjects']),'repeatedWeakNames':len(shared),'representativeComparisons':comparisons,
            'exactMatches':exact,'localLiteralCandidateComparisons':len(alias_rows),'localLiteralCandidates':alias_rows,
            'unresolvedComparisons':len(unresolved),'unresolved':unresolved,'groups':group_rows,
            'allWeakEquivalenceProved':False,'literalAliasesApproved':False,'actualCompileActions':0,
            'actualLinkActions':0,'actualTargetActions':0,'strictClaim':False}
    need(exact+len(alias_rows)+len(unresolved)==comparisons,result)
    dest=a.out.resolve();need(not dest.exists(),dest);dest.parent.mkdir(parents=True,exist_ok=True)
    with dest.open('x') as f:json.dump(result,f,indent=2);f.write('\n')
    print('ACTUAL_CURRENT_POSTTOKEN_WEAK_INVENTORY',len(shared),comparisons,exact,len(alias_rows),len(unresolved),flush=True)

if __name__=='__main__':main()
