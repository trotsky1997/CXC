#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Only the retained actual CP152 local-helper and selected ABI variant differences."""
import argparse
import json
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode=True

def need(ok,detail):
    if not ok:raise AssertionError(detail)

def load(p):return json.loads(p.read_bytes())

class Elf:
    def __init__(self,raw):
        self.raw=raw;need(raw[:6]==bytes((127,69,76,70,2,1)),len(raw))
        h=struct.unpack_from('<16sHHIQQQIHHHHHH',raw)
        need((h[1],h[2])==(1,62) and h[11]==64 and h[6]+64*h[12]<=len(raw),h)
        self.sec=[struct.unpack_from('<IIQQQQIIQQ',raw,h[6]+64*i) for i in range(h[12])]
        self.names=[self.z(self.content(h[13]),s[0]) for s in self.sec]
        tables=[i for i,s in enumerate(self.sec) if s[1]==2];need(len(tables)==1,tables)
        si=tables[0];t=self.sec[si];strings=self.content(t[6]);self.syms=[]
        need(t[9]==24 and t[5]%24==0,t)
        for off in range(0,t[5],24):
            n,info,other,ndx,v,size=struct.unpack_from('<IBBHQQ',self.content(si),off)
            self.syms.append({'symbol':self.z(strings,n),'binding':info>>4,'type':info&15,
                              'visibility':other&3,'sectionIndex':ndx,'value':v,'size':size})
        self.rels={}
        for i,s in enumerate(self.sec):
            if s[1] not in (4,9):continue
            need(s[1]==4 and s[6]==si and s[9]==24 and s[5]%24==0,s)
            for off in range(0,s[5],24):
                pos,ri,add=struct.unpack_from('<QQq',self.content(i),off)
                target=self.syms[ri>>32];self.rels.setdefault(s[7],[]).append((pos,ri&0xffffffff,add,target))
    def content(self,i):
        x=self.sec[i];need(x[1]!=8 and x[4]+x[5]<=len(self.raw),i)
        return self.raw[x[4]:x[4]+x[5]]
    @staticmethod
    def z(st,i):
        end=st.find(bytes((0,)),i);need(0<=i<=end,i);return st[i:end].decode()
    def function(self,name,binding):
        found=[r for r in self.syms if r['symbol']==name and r['binding']==binding and r['sectionIndex']]
        need(len(found)==1,(name,found));r=dict(found[0])
        i=r['sectionIndex'];s=self.sec[i];v=r['value'];size=r['size']
        need(r['type']==2 and r['visibility']==0 and s[1:3]==(1,6) and size>0 and v+size<=s[5],r)
        r.update(section=self.names[i],sectionType=s[1],flags=s[2],body=self.content(i)[v:v+size].hex(),
                 relocations=sorted([{'offset':pos-v,'type':kind,'addend':add,'target':t['symbol'],
                                      'targetBinding':t['binding'],'targetType':t['type']}
                                     for pos,kind,add,t in self.rels.get(i,[]) if v<=pos<v+size],key=lambda x:x['offset']))
        return r

def exact_body(a,b):
    return all(a[k]==b[k] for k in ('type','visibility','sectionType','flags','size','body','relocations'))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--weak',type=Path,required=True);p.add_argument('--source-root',type=Path,required=True)
    p.add_argument('--out',type=Path,required=True)
    a=p.parse_args();prior=load(a.weak);inv=load(Path(prior['sourceInventory']))
    need(prior['objectCount']==inv['objectCount']==32 and prior['repeatedWeakNames']==492 and
         (prior['representativeComparisons'],prior['exactMatches'],prior['localLiteralCandidateComparisons'],prior['unresolvedComparisons'])==(1929,1903,6,20),prior['scope'])
    need(prior['selectedSdk']==inv['selectedSdk'] and not prior['allWeakEquivalenceProved'],prior['scope'])
    root=a.source_root.resolve(strict=True);sys.path.insert(0,str(root/'dev/tests'))
    from native_s40_current_posttoken_closure_inventory import members
    elfs={};local={}
    def local_function(role,name):
        key=(role,name)
        if key not in local:
            rec=inv['actualObjects'][role];path=Path(rec['object'])
            if role not in elfs:
                raw=path.read_bytes();need(len(raw)==rec['objectBytes'],path);elfs[role]=Elf(raw)
            local[key]=elfs[role].function(name,0)
        return local[key]
    local_rows=[];variant_rows=[];allowed={'@target_model__DataLayout__DataLayout__aggregate':43,
      '@cx__rt__inline_slot_detail__placement_address__placement_address__aggregate':9,
      '@SourceChar__SourceChar__aggregate':14}
    for row in prior['unresolved']:
        d=row['differences'];need(set(d)=={'relocations'} and not row['literalCandidates'],row)
        if row['symbol']=='_ZNSt13runtime_errorC2ERKSs':
            need(row['representative']=='identifier_table' and row['other'] in ('posttoken','pp_lexer','translation_reader','pp_lexer_literals'),row)
            pairs=[('_ZNSt13runtime_errorC1EPKcm','_ZNSt13runtime_errorC2EPKcm'),('_ZNSt13runtime_errorD1Ev','_ZNSt13runtime_errorD2Ev')]
            need(len(d['relocations'])==2,row)
            for off,(l,r),delta in zip((48,148),pairs,d['relocations']):
                x,y=delta['representative'],delta['other']
                need(all(x[k]==y[k] for k in ('offset','type','addend')) and (x['offset'],x['type'],x['addend'])==(off,4,-4) and
                     x['target']=={'kind':'named','symbol':l} and y['target']=={'kind':'named','symbol':r},delta)
            variant_rows.append(row);continue
        observations=[]
        for delta in d['relocations']:
            x,y=delta['representative'],delta['other'];l,r=x['target'],y['target']
            need(all(x[k]==y[k] for k in ('offset','type','addend')) and (x['type'],x['addend'])==(4,-4),delta)
            need(l['kind']==r['kind']=='local' and l['symbol']==r['symbol'] and l['symbol'] in allowed and
                 l['size']==r['size']==allowed[l['symbol']],delta)
            left=local_function(row['representative'],l['symbol']);right=local_function(row['other'],r['symbol'])
            for a0,b0 in ((left,l),(right,r)):
                need(all(a0[k]==b0[k] for k in ('symbol','type','visibility','section','sectionType','flags','value','size')),delta)
            observations.append({'offset':x['offset'],'type':x['type'],'addend':x['addend'],'localSymbol':l['symbol'],
                                 'representativeValue':left['value'],'otherValue':right['value'],
                                 'bodyAndRelocationsExact':exact_body(left,right),
                                 'noRelocations':not left['relocations'] and not right['relocations']})
        local_rows.append({'symbol':row['symbol'],'representative':row['representative'],'other':row['other'],
                           'calls':observations,'proved':all(x['bodyAndRelocationsExact'] and x['noRelocations'] for x in observations)})
    need(len(local_rows)==16 and len(variant_rows)==4,(len(local_rows),len(variant_rows)))
    # Actual selected installed archive member named by the prior physical inventory.
    sdk=Path(inv['selectedSdk']);archive=sdk/'sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a'
    st=archive.stat();rows=[r for r in inv['archiveInventory'] if Path(r['path'])==archive]
    need(len(rows)==1 and (st.st_dev,st.st_ino,st.st_size)==(rows[0]['device'],rows[0]['inode'],rows[0]['bytes']),archive)
    matched=[data for name,data in members(archive.read_bytes()) if name=='stdexcept.obj'];need(len(matched)==1,archive)
    lib=Elf(matched[0]);defs={}
    for sym in ('_ZNSt13runtime_errorC1EPKcm','_ZNSt13runtime_errorC2EPKcm',
                '_ZNSt13runtime_errorD1Ev','_ZNSt13runtime_errorD2Ev'):
        defs[sym]=lib.function(sym,1)
    abi_pairs=[]
    for l,r in (('_ZNSt13runtime_errorC1EPKcm','_ZNSt13runtime_errorC2EPKcm'),
                ('_ZNSt13runtime_errorD1Ev','_ZNSt13runtime_errorD2Ev')):
        left,right=defs[l],defs[r]
        abi_pairs.append({'representative':l,'other':r,'sameAddress':(left['sectionIndex'],left['value'],left['size'])==
                          (right['sectionIndex'],right['value'],right['size']),
                          'bodyAndRelocationsExact':exact_body(left,right),'left':left,'right':right})
    literals=prior['localLiteralCandidates'];need(len(literals)==6,literals)
    for row in literals:
        for v in row['literalCandidates']:
            left,right=v['representative'],v['other']
            need(v['type']==2 and v['addend']==-4 and
                 all(x['kind']=='literal' and x['size']==42 and x['flags']==2 and x['internalRelocations']==0 and
                     bytes.fromhex(x['bytes'])==b'selected vector capacity exceeds max_size'+bytes((0,)) for x in (left,right)),v)
    result={'scope':'ordinary-native-current-posttoken-exact-local-and-abi-variant-observation',
            'sourceWeakInventory':str(a.weak.resolve(strict=True)),'selectedSdk':str(sdk),'localComparisons':local_rows,
            'uniqueLocalDefinitions':[dict(role=k[0],**v) for k,v in sorted(local.items())],
            'actualSelectedArchive':str(archive),'actualMember':'stdexcept.obj','abiPairs':abi_pairs,
            'variantComparisonRoles':variant_rows,'literalRoleCandidates':literals,
            'localProved':sum(x['proved'] for x in local_rows),
            'abiPairsExact':sum(x['bodyAndRelocationsExact'] for x in abi_pairs),
            'literalAliasesApproved':False,'actualCompileActions':0,'actualLinkActions':0,'actualTargetActions':0,'strictClaim':False}
    out=a.out.resolve();need(not out.exists(),out);out.parent.mkdir(parents=True,exist_ok=True)
    with out.open('x') as f:json.dump(result,f,indent=2);f.write('\n')
    print('ACTUAL_CURRENT_POSTTOKEN_EXACT_ROLE_OBSERVATION',result['localProved'],len(local_rows),result['abiPairsExact'],len(abi_pairs),len(literals),flush=True)

if __name__=='__main__':main()
