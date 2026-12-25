# SPDX-License-Identifier: Apache-2.0
"""P0 stage telemetry presence/ownership, not a timing benchmark."""
import argparse
import math
from pathlib import Path
import subprocess
import tempfile

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu']
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp)
        (d/'a.cpp').write_text('template<class T> T twice(T x) { return x+x; }\nint alpha(int n) { if(n<0) return 0; return twice(n); }\n')
        (d/'b.cpp').write_text('constexpr int plus(int n) { return n+1; }\nconstexpr int c=plus(4);\nint beta() { return c; }\n')
        def run(kind,inputs,output):
            r=subprocess.run([profile[0],'emit',kind,*profile[1:],'--stats',*inputs,'-o',output],
                             cwd=d,capture_output=True,text=True,timeout=40)
            assert r.returncode==0,(kind,r.stderr)
            assert (d/output).stat().st_size>0,(kind,output)
            return r.stderr
        def fields(line):
            result=dict(field.split('=',1) for field in line.split(': ',1)[1].split())
            return result
        def numeric(row, positive, phases):
            for key in positive:
                assert int(row[key])>0,(key,row)
            for key in phases:
                value=float(row[key])
                assert math.isfinite(value) and value>=0,(key,row)
        def per_tu(stream,prefix):
            lines=[line for line in stream.splitlines() if line.startswith(prefix)]
            assert len(lines)==2 and lines[0].startswith(prefix+'a.cpp:') and lines[1].startswith(prefix+'b.cpp:'),stream
            return [fields(l) for l in lines]
        # Real parser/PP counters and parse/print phases per TU.
        ast=run('ast',['a.cpp','b.cpp'],'ast.txt')
        for row in per_tu(ast,'cppgm stats '):
            numeric(row,('source_bytes','pp_tokens','tokens','syntax_arena_bytes','peak_rss_kb'),('parse_ms','print_ms'))
        # Actual semantic graph counters and phase timings.
        types=run('types',['a.cpp','b.cpp'],'types.txt')
        for row in per_tu(types,'cppgm stats '):
            numeric(row,('tokens','scopes','entities','types','semantic_arena_bytes','peak_rss_kb'),
                    ('parse_ms','analyze_ms','print_ms'))
        semantics=run('semantics',['a.cpp','b.cpp'],'semantics.txt')
        for row in per_tu(semantics,'cppgm stats '):
            numeric(row,('tokens','peak_rss_kb'),('parse_ms','analyze_ms','print_ms'))
        sem=per_tu(semantics,'cppgm semantics ')
        assert int(sem[0]['instantiated_functions'])>0 and int(sem[0]['resolutions'])>0,sem
        assert int(sem[1]['expressions'])>0,sem
        lowir=run('lowir',['a.cpp','b.cpp'],'program.lowir')
        lines=[line for line in lowir.splitlines() if line.startswith('cppgm lowir stats: ')]
        assert len(lines)==1,lowir
        row=fields(lines[0])
        assert int(row['units'])==2,row
        numeric(row,('functions','instructions','blocks','symbols','lowir_arena_bytes','peak_rss_kb'),
                ('front_ms','lower_ms','write_ms'))
        assert {x.name for x in d.iterdir()}=={'a.cpp','b.cpp','ast.txt','types.txt','semantics.txt','program.lowir'}
        print('NATIVE_EMITTER_TELEMETRY_PASS')
if __name__=='__main__':
    main()
