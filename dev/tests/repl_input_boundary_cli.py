# SPDX-License-Identifier: Apache-2.0
"""Actual driver-to-REPL routing, structured input errors and cell continuity."""
import argparse
import json
import shutil
import subprocess
import tempfile
from pathlib import Path


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--repl",type=Path,required=True)
    args=p.parse_args()
    with tempfile.TemporaryDirectory(prefix="cxc-repl-input-") as tmp:
        work=Path(tmp)
        compiler=work/"cxc"
        companion=work/"cxc-repl"
        shutil.copy2(args.compiler.resolve(),compiler)
        shutil.copy2(args.repl.resolve(),companion)

        def run(*arguments, stdin=None):
            return subprocess.run([str(compiler),"repl",*arguments],cwd=work,
                                  input=stdin,capture_output=True,text=True,timeout=30)
        def records(result):
            rows=[json.loads(line) for line in result.stdout.splitlines()]
            assert rows and all(row["format"]=="cxc.repl.v1" and row["mode"]=="interpret" for row in rows), rows
            return rows
        caps=run("--capabilities")
        assert caps.returncode==0 and caps.stdout, caps.stderr or caps.stdout
        report=json.loads(caps.stdout)
        assert caps.returncode==0 and report["format"]=="cxc.repl.capabilities/1", report
        assert report["scriptArguments"] and not report["machineCode"] and not report["fullCppSemantics"],report

        script=(
            "argc;\nargv[0];\nargv[1];\nargv[2];\nargv[3];\nargv[4];\n"
            'string text = "kept";\n'
            "text[99];\ntext;\nargc;\n"
        )
        result=run("--jsonl","--script","-","--","--jsonl","","--","x y",stdin=script)
        assert result.returncode!=0 and not result.stderr,result.stderr or result.stdout
        rows=records(result)
        replies=[row["result"]["value"] for row in rows if row["ok"] and "result" in row]
        assert replies[:6]==[5,"-","--jsonl","","--","x y"],replies
        errors=[row for row in rows if not row["ok"]]
        assert len(errors)==1 and errors[0]["error"]["code"]=="bounds",errors
        assert errors[0]["cellStartLine"]==8,errors
        assert replies[-2:]==["kept",5],replies

        def malformed(result, fragment):
            assert result.returncode!=0,result.stdout
            rows=records(result)
            assert len(rows)==1 and not rows[0]["ok"],rows
            err=rows[0]["error"]
            assert err["code"]=="malformed" and fragment in err["message"].lower(),err
        malformed(run("--jsonl","--eval","6 * 7","--script","-"),"separate input modes")
        malformed(run("--jsonl","--script","absent.repl"),"cannot open")
        malformed(run("--jsonl","--","x"),"require --script")
        # A consumed option-shaped script filename is not a protocol switch or
        # the end-of-options delimiter. Only independently owned flags count.
        (work/"--").write_text("6 * 7;\n")
        (work/"--jsonl").write_text("6 * 7;\n")
        after_value=run("--script","--","--jsonl")
        assert after_value.returncode==0, after_value.stderr or after_value.stdout
        assert records(after_value)[-1]["result"]["value"]==42
        as_value=run("--script","--jsonl")
        assert as_value.returncode==0 and as_value.stdout.strip()=="42",as_value.stdout+as_value.stderr
        assert {p.name for p in work.iterdir()}=={"cxc","cxc-repl","--","--jsonl"}
    print("PASS actual driver and REPL script argument/error continuity")


if __name__=="__main__":
    main()
