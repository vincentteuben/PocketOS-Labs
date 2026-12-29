import io
import json
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"tools/fastlane"))
from registry import APPS, affected, matrix, preview_slug
from plan import select
from package import (seal, verify, overlay, inventory, load_state, write_state,
                     allowed_changes, unpack_baseline)
from publish import current, permitted_run, needs_apply, REPO, OWNER_ID
import baseline

SHA="a"*40
NEXT="b"*40

class Paths(unittest.TestCase):
    def test_isolated(self):
        for app,path in (("gravitom","src/apps/gravitom/physics.cpp"),
                         ("hekta","tests/hekta/browser.cjs"),
                         ("wolf","web/wolf/app.js"),("riddim","web/riddim/prototype.js"),
                         ("rizzista","src/apps/koper/editor.cpp"),
                         ("casibari","web/casibari/index.html"),("yuana","src/apps/yuana/game.cpp"),
                         ("hellyard","src/apps/hellyard/hellyard.cpp"),("hellyard","web/hellyard/app.js")):
            self.assertEqual(affected([path]),[app,"allinone"] if path.startswith("src/apps/") else [app])
    def test_shared(self):
        self.assertIn("gravitom",affected(["src/apps/casibari/sound.h"]))
        self.assertEqual(affected(["tests/arcade_web_test.cjs"]),["casibari","yuana"])
        self.assertEqual(affected(["doc/FAST-LANE.md","AGENTS.md","tools/fastlane/package.py"]),[])
        self.assertEqual(affected(["web/allinone/app.js"]),["allinone"])
        self.assertEqual(affected(["src/allinone/host.cpp"]),["allinone"])
        self.assertEqual(affected(["src/apps/hekta/hekta.cpp"]),["hekta","allinone"])
        self.assertEqual(affected(["web/hekta/app.js"]),["hekta"])
        for path in ("tools/build_hellyard.py","web/hellyard/link.js","web/hellyard/meet.js","web/hellyard/yard4.webp"):
            self.assertEqual(affected([path]),["hellyard","allinone"])
        self.assertIn("stk-race",affected(["tools/supertuxkart/driver/CFenixDriver.cpp"]))
    def test_slug(self):
        self.assertEqual(preview_slug("sprint/gravitom"),"gravitom")
        for bad in ("main","sprint/../doom","sprint/one/two","sprint/GRAVITOM","sprint/","sprint/a?x"):
            self.assertIsNone(preview_slug(bad))
    def test_select(self):
        with patch("plan.changed",return_value=["web/gravitom/index.html"]) as diff:
            self.assertEqual(select({"ref":"refs/heads/main","before":SHA},"push",NEXT),["gravitom"])
            diff.assert_called_with(SHA,NEXT)
            self.assertEqual(select({"ref":"refs/heads/sprint/game","before":SHA},"push",NEXT),["gravitom"])
            self.assertEqual(select({"pull_request":{"base":{"sha":SHA}}},"pull_request",NEXT),["gravitom"])
        self.assertEqual(select({},"workflow_dispatch",NEXT,"wolf"),["wolf"])
        self.assertEqual(matrix(["gravitom"])["include"],[{"app":"gravitom","emsdk":"3.1.74"}])
        with self.assertRaises(ValueError):select({},"workflow_dispatch",NEXT,"unknown")

class Packaging(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root=Path(self.tmp.name)
        self.site=self.root/"site"
        self.site.mkdir()
        self.put(self.site,"index.html",'<html><body><a href="wolf/">Wolf</a><a href="neverball/">Neverball</a></body></html>')
        self.put(self.site,"engine.js","stable DOOM")
        for path in ("wolf/index.html","neverball/index.html","neverball/neverball.wasm",
                     "supertuxkart-fenix-race/index.html","riddim/index.html","gravitom/index.html"):
            self.put(self.site,path,"stable "+path)
        self.state=load_state(self.site)
    def put(self,root,path,text):
        p=root/path
        p.parent.mkdir(parents=True,exist_ok=True)
        p.write_text(text)
    def candidate(self,app,sha=SHA):
        c=self.root/("candidate-"+app+sha[0])
        payload=c/"payload"
        payload.mkdir(parents=True)
        for path in APPS[app].outputs:
            if not any(r==path or r.startswith(path+"/") for r in APPS[app].required):
                self.put(payload,path,"fixture")
        for path in APPS[app].required:
            self.put(payload,path,'<!doctype html><head></head><body>new</body>' if path.endswith(".html") else "new "+path+sha)
        seal(c,app,sha)
        return c
    def test_stable_overlay(self):
        before=inventory(self.site)
        c=self.candidate("gravitom")
        self.assertEqual(overlay(self.site,c,"gravitom",SHA,"main",1,self.state),"gravitom/")
        write_state(self.site,self.state)
        after=inventory(self.site)
        allowed_changes(before,after,[("gravitom","main")])
        self.assertEqual(before["wolf/index.html"],after["wolf/index.html"])
        self.assertEqual(before["supertuxkart-fenix-race/index.html"],after["supertuxkart-fenix-race/index.html"])
        self.assertEqual(self.state["stable"]["gravitom"]["sha"],SHA)
    def test_allinone_preserves_independent_apps(self):
        before=inventory(self.site)
        c=self.candidate("allinone")
        self.assertEqual(overlay(self.site,c,"allinone",SHA,"main",1,self.state),"allinone/")
        write_state(self.site,self.state)
        after=inventory(self.site)
        allowed_changes(before,after,[("allinone","main")])
        self.assertTrue(all(before[path]==after[path] for path in before if path!="index.html"))
        self.assertIn('href="allinone/"',(self.site/"index.html").read_text())
    def test_two_independent_previews(self):
        before=inventory(self.site)
        for app,branch in (("gravitom","sprint/physics"),("hekta","sprint/design")):
            c=self.candidate(app)
            self.assertTrue(overlay(self.site,c,app,SHA,branch,1,self.state).startswith("preview/"))
        write_state(self.site,self.state)
        allowed_changes(before,inventory(self.site),[("gravitom","sprint/physics"),("hekta","sprint/design")])
        self.assertEqual(before,{k:v for k,v in inventory(self.site).items() if k in before})
        self.assertIn("pocketos.preview.physics.",(self.site/"preview/physics/gravitom/index.html").read_text())
    def test_root_carries_links(self):
        c=self.candidate("doom")
        overlay(self.site,c,"doom",SHA,"main",2,self.state)
        page=(self.site/"index.html").read_text()
        self.assertIn('href="wolf/"',page)
        self.assertIn('href="neverball/"',page)
    def test_tamper(self):
        c=self.candidate("gravitom")
        with self.assertRaises(ValueError):verify(c,"gravitom",NEXT)
        self.put(c/"payload","wolf/index.html","injection")
        with self.assertRaises(ValueError):verify(c,"gravitom",SHA)
    def test_unrelated_changes_rejected(self):
        before=inventory(self.site)
        self.put(self.site,"wolf/index.html","bad")
        with self.assertRaises(ValueError):allowed_changes(before,inventory(self.site),[("gravitom","main")])
    def test_unsafe_tar(self):
        archive=self.root/"archive.tar"
        with tarfile.open(archive,mode="w") as tar:
            f=tarfile.TarInfo("../outside");f.size=1
            tar.addfile(f,io.BytesIO(b"x"))
        with self.assertRaises(ValueError):unpack_baseline(archive,self.root/"unpacked")
    def test_baseline_roundtrip(self):
        archive=self.root/"good.tar"
        with tarfile.open(archive,mode="w") as tar:tar.add(self.site,arcname=".")
        self.assertEqual(unpack_baseline(archive,self.root/"unpacked"),inventory(self.site))
    def test_stale(self):
        c={"app":"gravitom","branch":"sprint/physics","sha":SHA,"run":3}
        self.assertTrue(current(c,SHA));self.assertFalse(current(c,NEXT))
        self.assertFalse(needs_apply({"stable":{},"previews":{"physics":{"gravitom":{"sha":NEXT,"run":4}}}},c))
        self.assertTrue(needs_apply(self.state,c))

class Baseline(unittest.TestCase):
    def test_skip_noop_but_preserve_last_deploy(self):
        actual={"id":7,"sha":SHA,"created_at":"2026-12-28T20:00:00Z"}
        noop={"id":8,"sha":NEXT,"created_at":"2026-12-28T20:03:00Z"}
        def api(path):
            if path.endswith("per_page=100"):return [noop,actual]
            if path.endswith("/8/statuses"):return [{"state":"success","log_url":"https://github.com/x/y/actions/runs/8"}]
            if path.endswith("/7/statuses"):return [{"state":"inactive"},{"state":"success","log_url":"https://github.com/x/y/actions/runs/7"}]
            raise AssertionError(path)
        with patch("baseline.gh",side_effect=api),patch("baseline.inspect",side_effect=lambda n:None if n==8 else {"run":7,"available":True}):
            self.assertEqual(baseline.resolve()["run"],7)
        with patch("baseline.gh",side_effect=api),patch("baseline.inspect",side_effect=lambda n:None if n==8 else {"run":7,"available":False}):
            with self.assertRaises(RuntimeError):baseline.resolve()

class Trust(unittest.TestCase):
    def test_owner_preview_only(self):
        run={"name":"Labs FAST LANE","event":"push","head_repository":{"full_name":REPO},
             "head_branch":"sprint/foo","actor":{"id":OWNER_ID},"conclusion":"success"}
        self.assertTrue(permitted_run(run))
        self.assertFalse(permitted_run({**run,"actor":{"id":0}}))
        self.assertFalse(permitted_run({**run,"event":"pull_request"}))
        self.assertFalse(permitted_run({**run,"head_repository":{"full_name":"another/repo"}}))
        self.assertFalse(permitted_run({**run,"conclusion":"failure"}))

if __name__=="__main__":unittest.main()
