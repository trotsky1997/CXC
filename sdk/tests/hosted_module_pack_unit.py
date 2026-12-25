#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
spec=importlib.util.spec_from_file_location("impl",Path(__file__).resolve().parents[1]/"hosted_module_pack.py")
api=importlib.util.module_from_spec(spec);spec.loader.exec_module(api)
class Pack(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.root=Path(tmp.name)
        self.coords=dict(compiler="fixture",target="test",dialect="c++23",abi="test")
        for f in ("x.o","x.gcm"):(self.root/f).write_bytes(b"unit input")
        self.rule={"primary-output":"x.o","provides":[{"logical-name":"demo","compiled-module-path":"x.gcm"}]}
        self.unit={"id":"src/x.cpp","object":"x.o","cmi":"x.gcm","p1689":"x.ddi"}
    def install(self,units=None):
        (self.root/"x.ddi").write_text(json.dumps({"version":0,"revision":0,"rules":[self.rule]}))
        (self.root/"build.json").write_text(json.dumps({"identity":self.coords,"units":units or [self.unit]}))
        return api.install(self.root/"build.json",self.root/"pack")
    def test_logical_identity_and_relocation(self):
        actual=self.install();self.assertEqual(actual["units"][0]["id"],"src/x.cpp")
        new=self.root/"new";(self.root/"pack").rename(new)
        cfg=api.consumer(new,self.coords,self.root/"mapping")
        self.assertEqual(cfg["linkObjects"],[str(new/"objects/0.o")])
        self.assertIn(str(new/"cmi/0.gcm"),(self.root/"mapping").read_text())
    def test_incompatible_without_overwriting(self):
        self.install();m=self.root/"map";m.write_text("preserve")
        for key in self.coords:
            with self.assertRaises(ValueError):api.consumer(self.root/"pack",dict(self.coords,**{key:"different"}),m)
            self.assertEqual(m.read_text(),"preserve")
        with self.assertRaises(FileExistsError):api.consumer(self.root/"pack",self.coords,m)
    def test_duplicate_provider_rejected_atomically(self):
        with self.assertRaisesRegex(ValueError,"duplicate module"):self.install([self.unit,dict(self.unit,id="y.cpp")])
        self.assertFalse((self.root/"pack").exists())
    def test_report_cannot_borrow_object(self):
        self.rule["primary-output"]="other.o"
        with self.assertRaisesRegex(ValueError,"primary-output"):self.install()
    def test_unknown_import_not_installed(self):
        self.rule["requires"]=[{"logical-name":"absent"}]
        with self.assertRaisesRegex(ValueError,"closure"):self.install()
    def test_missing_implementation_artifact(self):
        (self.root/"x.o").unlink()
        with self.assertRaises(FileNotFoundError):self.install()
if __name__=="__main__":unittest.main()
