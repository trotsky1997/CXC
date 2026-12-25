# SPDX-License-Identifier: Apache-2.0
"""Actual P1.5/P1.7 bounded interpreter argv plan, no sidecar required."""
import argparse
import json
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    a=p.parse_args()
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        (d/'bad.c').write_text('int bad( {\n')
        before={f.name for f in d.iterdir()}
        def run(*flags):
            r=subprocess.run([str(a.compiler.resolve()),*flags],cwd=d,capture_output=True,text=True,timeout=30)
            assert {f.name for f in d.iterdir()}==before,flags[:10]
            return r,json.loads(r.stdout)
        r,caps=run('interpret','--version','--json')
        assert r.returncode==0 and caps['format']=='cxc.interpret.capabilities/1',caps
        assert caps['programArgumentsMax']==256 and caps['machineCode'] is False,caps
        literals=['--json','','--','x y','é','line\nbreak','--program-arg','--entry']
        literals.extend('arg-'+str(i) for i in range(248))
        assert len(literals)==256
        name='--json'
        # Canonical exact limit with option-looking and non-ASCII literals.
        r,current=run('interpret','--print-plan','--json','-std=c23','bad.c',
                      '--program-name',name,'--argv','--',*literals)
        assert r.returncode==0 and current['format']=='cxc.interpret.plan.v1',current
        assert current['sourceCount']==1 and current['language']=='c' and current['machineCode'] is False
        assert 'bad.c' in current['frontendArgv'] and '--program-arg' not in current['frontendArgv']
        expected=['--program-name',name,'--argv']
        for v in literals:
            expected.extend(['--program-arg',v])
        assert current['interpreterArgv'][1:-2]==expected,current['interpreterArgv']
        assert current['interpreterArgv'][-2:] == ['--json','<temporary>/program-0.lowir']
        # The old argv spelling must preserve exactly the same plan.
        r,legacy=run('--interpret','--print-plan','--json','-std=c23','bad.c',
                     '--interpret-program-name',name,'--interpret-argv',
                     *['--interpret-program-arg='+v for v in literals])
        assert r.returncode==0 and current==legacy,(r.returncode,legacy)
        # The next argument is rejected by the driver, not by a missing engine.
        r,overflow=run('interpret','--print-plan','--json','-std=c23','bad.c',
                       '--',*literals,'extra')
        assert r.returncode!=0 and overflow['format']=='cxc.interpret.v1' and not overflow['ok'],overflow
        assert 'program argument count exceeds 256' in overflow['error']['message'],overflow
        print('NATIVE_INTERPRETER_ARGV_LIMIT_PLAN_PASS componentPresent='+str(caps['componentPresent']))
if __name__=='__main__':
    main()
