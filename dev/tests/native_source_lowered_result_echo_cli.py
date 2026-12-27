#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual scoped CXC source-lowered result echo and independent SysV assembly consumer."""
import argparse,json,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('root','cx-root','directory','group-object','group-report','elf-host-linker'):
    p.add_argument('--'+key,type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True)
d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
group=a.group_object.resolve(strict=True);report=a.group_report.resolve(strict=True)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(label,args,rc=0):
    argv=list(map(str,args));t=time.monotonic_ns()
    v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[label]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(label+'.stdout')).write_bytes(v.stdout);(d/(label+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(label,v.returncode,v.stderr,v.stdout)
    return v.stdout.decode(errors='replace')
def elf64(path):
    data=path.read_bytes()
    assert data[:6]==b'\x7fELF\x02\x01' and struct.unpack_from('<H',data,18)[0]==62
    return data
def function_symbol(table,sym):
    assert re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*',sym),sym
    rows=[x for x in map(str.split,table.splitlines()) if len(x)==8 and x[0].endswith(':') and x[-1]==sym]
    assert len(rows)==1 and rows[0][3]=='FUNC' and rows[0][4]=='GLOBAL' and rows[0][6].isdigit(),rows
    return sym
elf64(group);actual=json.loads(report.read_text());assert actual['schema']=='cxc.lowir-program-facts.v1'
machine=actual['normalProviderMachine'];entry=actual['normalProgramEntryAbi'];layout=actual['normalProviderLayoutElf']
assert machine['observed'] and machine['destinationEchoes']==3 and entry['observed'] and entry['hiddenResultEchoObserved']==3
assert entry['hiddenResultEchoUnproved']==0 and layout['observed'] and layout['imageReused']
assert actual['formalProof']['finalAdmission'] is False and actual['formalProof']['obligations'][8]['state']=='pending'
functions={x['name']:x for x in actual['functions']};table=run('group-elf',['readelf','-Ws',group])
names=['s40_return_invalid','s40_return_callback','s40_return_value']
symbols=[function_symbol(table,functions[name]['objectName']) for name in names]
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
branch=d/'branch.o';typed=d/'branch.typed.json'
run('branch-compile',[*base,'--typed-facts='+str(typed),'-c',fixture/'provider-echo-branch.cpp','-o',branch])
elf64(branch);t=json.loads(typed.read_text());assert t['accepted'] and t['safety']=='ordinary-native'
row=[x for x in t['indirectResults'] if x['name']=='s40_echo_branch']
assert len(row)==1 and row[0]['definition'] and row[0]['hasBody'] and row[0]['voidResult'] and row[0]['exclusiveResult']
assert row[0]['pointerBytes']==8 and row[0]['objectBytes']==24 and row[0]['parameterCount']==2,row
symbols.append(function_symbol(run('branch-elf',['readelf','-Wrs',branch]),row[0]['objectName']))
code=run('branch-machine',['objdump','-dr','-Mintel',branch]);assert re.search(r'R_X86_64_\w+\s+s40_echo_clobber\b',code),code
# The independent assembly caller obeys the physical SysV MEMORY
# boundary (RDI storage, RSI value). Distinct aligned 24-byte slots,
# checks same pointer in RAX and only actual active field bytes.
# A genuine clobbering callee writes caller-saved RDI/RSI; the branch
# provider executes two different normal exits. No invalid call.
probe=['.text','.globl _start','.type _start,@function','_start:',
       'mov (%rsp),%r12','sub $144,%rsp']
cases=[(symbols[0],0,17,0,0),(symbols[1],24,38,0,1),(symbols[2],48,61,1,None),
       (symbols[3],72,0,0,1),(symbols[3],96,99,1,None)]
for sym,off,value,tag,kind in cases:
    probe += [f'lea {off}(%rsp),%rdi','mov $'+str(value)+',%rsi',f'call {sym}',
              f'lea {off}(%rsp),%rdx','cmp %rdx,%rax','jne .Lbad_pointer',
              'cmpb $'+str(tag)+f',{off+16}(%rsp)','jne .Lbad_payload']
    if kind is not None:probe += ['cmpb $'+str(kind)+f',{off}(%rsp)','jne .Lbad_payload']
    probe += ['cmpq $'+str(value)+f',{off+(8 if kind is not None else 0)}(%rsp)','jne .Lbad_payload']
# Intentional wrong contract only after all valid calls. Never pass a
# wrong object or inspect an inactive variant; the extra argv requests
# a comparison against a distinct address and expects refusal 2.
probe += ['cmp $1,%r12','je .Lgood','lea 104(%rsp),%rdx','cmp %rdx,%rax','jne .Lwrong_contract',
          'jmp .Lbad_pointer','.Lgood:','mov $42,%edi','jmp .Lexit',
          '.Lbad_pointer:','mov $3,%edi','jmp .Lexit','.Lbad_payload:','mov $4,%edi','jmp .Lexit',
          '.Lwrong_contract:','mov $2,%edi','.Lexit:','mov $60,%eax','syscall',
          '.size _start,.-_start','.globl s40_echo_clobber','.type s40_echo_clobber,@function',
          's40_echo_clobber:','mov %rdi,%rax','xor %edi,%edi','xor %esi,%esi','ret',
          '.size s40_echo_clobber,.-s40_echo_clobber','.section .note.GNU-stack,"",@progbits']
asm=d/'probe.S';asm.write_text('\n'.join(probe)+'\n')
exe=d/'probe';run('independent-link',[a.elf_host_linker.resolve(strict=True),'-nostdlib','-no-pie',
    '-Wl,-e,_start','-Wl,--build-id=none',asm,group,branch,'-o',exe])
elf64(exe);seen['independent-link']['imageBytes']=exe.stat().st_size;save()
run('independent-target',[exe],42);run('wrong-contract',[exe,'wrong-contract'],2)
seen['verifiedCases']=len(cases);seen['branchBodies']=row;seen['symbols']=symbols;save()
print('Actual CXC source-lowered destination echo, five independent SysV calls including two branch/call exits, target42; no general ABI/Strict admission.')
